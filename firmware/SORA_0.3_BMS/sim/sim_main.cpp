/*
 * BOOSTED SORA 0.3 (rev 0.3.5) — LEVEL 3 Software-in-the-Loop (SIL) Virtual Bench
 * Runs 9 full end-to-end scenarios against the REAL portable SORA 0.3 C++ firmware,
 * register-accurate Virtual TI BQ76952 + 13S2P pack, and Virtual Boosted Mini X ESC v2.3.3.
 */

#include "sim_hal.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>

using namespace sora;
using namespace sora::sim;

static int gPassed = 0;
static int gFailed = 0;

#define CHECK(cond, msg, ...)                                                     \
    do {                                                                          \
        if (cond) {                                                               \
            ++gPassed;                                                            \
        } else {                                                                  \
            ++gFailed;                                                            \
            std::printf("  [FAIL] Line %d: " msg "\n", __LINE__, ##__VA_ARGS__);  \
        }                                                                         \
    } while (0)

static void printBanner(int idx, const char* title) {
    std::printf("\n================================================================================\n");
    std::printf("SCENARIO %d: %s\n", idx, title);
    std::printf("================================================================================\n");
}

int main() {
    SimBench bench;
    bench.verbose = true;

    // =========================================================================
    // SCENARIO 1: COLD BOOT FROM SHIP MODE -> 13S INIT -> PDSG -> ESC HANDSHAKE
    // =========================================================================
    printBanner(1, "Cold Boot from Ship Mode (S1 -> REG18 -> BQ76952 13S -> PDSG -> ESC)");
    bench.resetAll(72.0, 25.0);
    CHECK(bench.bq.isInShipMode(), "Pack starts in Ship Mode (<1 uA)");
    CHECK(!bench.isMcuPowered(), "ESP32-S3 starts unpowered (REG18=0V)");

    // Press S1 for 250 ms to wake BQ76952 via TS2
    bench.bq.setButtonS1(true);
    bench.runMs(250);
    bench.bq.setButtonS1(false);
    bench.runMs(500);

    CHECK(bench.isMcuPowered(), "ESP32-S3 booted via REG18 -> LMR38020");
    CHECK(bench.bq.readDmU2(bq::DM_VCELL_MODE) == 0x8FFF, "Vcell Mode programmed = 0x8FFF (13S)");
    CHECK(std::fabs(bench.bq.readDmF4(bq::DM_CC_GAIN) - 37.842f) < 0.05f, "CC_GAIN calibrated for 200 uOhm shunt");
    CHECK(bench.bq.readDmU1(bq::DM_CONF_TS2) == 0x00, "TS2 kept wake-only (0x00)");
    CHECK(bench.bq.readDmU1(bq::DM_CONF_DCHG) == 0x0F, "DCHG configured for RT1 MOSFET OTF (0x0F)");
    CHECK(bench.bq.readDmU1(bq::DM_SCDL_RECOV_TIME) == 0, "LD auto-recovery disabled on SCDL");
    CHECK((bench.bq.fetStatus() & bq::FET_STAT_DSG) != 0, "Auto-PDSG completed & main DSG FETs CLOSED");
    CHECK(bench.bq.packBusVoltageV() > 48.0, "PACK+ pre-discharged cleanly to %.2f V", bench.bq.packBusVoltageV());
    CHECK(bench.esc.isXrbRegistered(), "Virtual Mini X ESC v2.3.3 accepted XRB v2.5.1 (25415->05415->15415)");
    CHECK(bench.app()->state() == BmsState::RIDE_ACTIVE, "BMS transitioned to RIDE_ACTIVE");
    CHECK(bench.lastRgb == RgbColor({0, 255, 0}), "LED1 RGB solid GREEN in RIDE_ACTIVE");
    CHECK(bench.lastSocMask == 0x0F, "Pink SoC LEDs = 4 bars for 72%% SoC (mask=0x%02X)", bench.lastSocMask);

    // =========================================================================
    // SCENARIO 2: HILL-CLIMB 35A DISCHARGE + 20A REGEN + HIGH-SOC REGEN DERATING
    // =========================================================================
    printBanner(2, "Hill-Climb 35A Discharge + 20A Regen + High-SoC (98%) Regen Derating");
    bench.verbose = false;
    bench.esc.setThrottleRequestA(35.0);
    bench.runMs(3000);
    CHECK(bench.esc.isThrottleAllowed(), "ESC throttle stayed locked ON during 35A hill climb");
    CHECK(bench.esc.throttleCutouts() == 0, "Zero ESC throttle dropouts (20ms CAN watchdog satisfied)");
    CHECK(bench.bq.packCurrentA() < -34.0 && bench.bq.packCurrentA() > -36.0, "Shunt CC2 carrying ~35A (%.2fA)", bench.bq.packCurrentA());
    CHECK(!bench.app()->telemetry().hasAnyFault(), "No false OCD/SCD trip at 35A continuous");

    // Hard regenerative braking (20A regen)
    bench.esc.setThrottleRequestA(-20.0);
    bench.runMs(1500);
    CHECK(bench.bq.packCurrentA() > 19.0, "20A regen flowing cleanly without false OCC trip (%.2fA)", bench.bq.packCurrentA());
    CHECK(!bench.app()->telemetry().hasAnyFault(), "OCC = 30A safely permits 20A regen");
    bench.esc.setThrottleRequestA(0.0);
    bench.runMs(200);

    // Test high-SoC (99%) regen derating to 7.5 A
    bench.resetAll(99.0, 25.0);
    bench.bq.setButtonS1(true); bench.runMs(250); bench.bq.setButtonS1(false);
    bench.runMs(600);
    CHECK(bench.esc.isXrbRegistered(), "High-SoC pack registered with ESC");
    CHECK(bench.esc.maxRegMaRx() == 7500u, "CAN 0x33448 regen limit derated to 7500 mA at SoC=%u%% (got %u)",
          bench.app()->socPercent(), bench.esc.maxRegMaRx());
    std::printf("  [OK] 35A climb, 20A regen, and 99%% SoC -> 7.5A regen derating verified (0 dropouts)\n");

    // =========================================================================
    // SCENARIO 3: 5-CLICK REMOTE PAIRING (S1 -> 0x3B41A 00 0D 04 -> ESC 0x15)
    // =========================================================================
    printBanner(3, "5-Click S1 Remote Pairing (0x3B41A 00 0D 04 -> ESC 0x3B31A 00 15 04)");
    bench.verbose = true;
    for (int i = 0; i < 5; ++i) {
        bench.bq.setButtonS1(true);  bench.runMs(60);
        bench.bq.setButtonS1(false); bench.runMs(80);
    }
    bench.runMs(700);
    CHECK(bench.app()->pairingTriggers() == 1, "5-click gesture decoded cleanly");
    CHECK(bench.esc.isPairingMode(), "Virtual ESC entered Remote Pairing Mode (0x3B31A 00 15 04)");
    CHECK(bench.lastRgb.b >= 40 && bench.lastRgb.r == 0 && bench.lastRgb.g == 0, "LED1 RGB pulsing BLUE during pairing");

    // =========================================================================
    // SCENARIO 4: REMOTE POWER-OFF FROM BOOSTED REMOTE (ESC 0x3434B D0=0x02)
    // =========================================================================
    printBanner(4, "Remote Power-Off from Boosted ESC (0x3434B D0=0x02 -> Ship Mode)");
    bench.esc.commandRemoteShutdown();
    bench.runMs(400);
    CHECK(bench.bq.isInShipMode(), "Double BQ76952 SHUTDOWN (0x0010) entered true Ship Mode (REG18=0V)");
    CHECK(!bench.isMcuPowered(), "ESP32-S3 cleanly powered off after remote shutdown");
    CHECK(!bench.esc.isPowered(), "PACK+ dropped cleanly -> ESC powered off");

    // =========================================================================
    // SCENARIO 5: OEM 60s AUTO-SHUTDOWN (MDI_SHUTDOWN_EXPIRED) WITHOUT ESC
    // =========================================================================
    printBanner(5, "OEM 60s Idle Auto-Shutdown (MDI_SHUTDOWN_EXPIRED) Without ESC/Charger");
    bench.resetAll(60.0, 25.0);
    bench.esc.setEnabled(false);
    bench.bq.setButtonS1(true); bench.runMs(250); bench.bq.setButtonS1(false);
    bench.runMs(500);
    CHECK(bench.app()->state() == BmsState::STANDBY, "Standalone wake enters STANDBY");
    CHECK(bench.lastSocMask == 0x07, "Shows 3 pink SoC LEDs for 60%% SoC");
    bench.verbose = false;
    bench.runMs(58500, 25); // Still awake at 59.0 s
    CHECK(bench.isMcuPowered(), "Still awake just before 60 s timeout");
    bench.verbose = true;
    bench.runMs(2500, 10);  // Crosses 60.0 s -> Ship Mode!
    CHECK(bench.bq.isInShipMode() && !bench.isMcuPowered(), "Auto-shutdown entered Ship Mode at 60 s!");

    // =========================================================================
    // SCENARIO 6: CHARGER WAKE FROM SHIP MODE + CELL BALANCING + 51.6V STOP
    // =========================================================================
    printBanner(6, "Charger Plug-In Wake from Ship Mode + Cell #7 Balancing + 51.6V XR Stop");
    bench.resetAll(88.0, 25.0);
    bench.bq.setCellSocOffset(6, +5.5); // Cell #7 starts ~+36 mV higher than other 12 cells!
    double deltaInitMv = (bench.bq.cellVoltageV(6) - bench.bq.cellVoltageV(0)) * 1000.0;
    std::printf("  [INFO] Initial Cell #7 imbalance = +%.1f mV (Ship Mode)\n", deltaInitMv);

    // Plug in 54.4 V / 2.2 A Boosted charger while in Ship Mode!
    bench.bq.setCharger(true, 54.4, 2.2);
    bench.runMs(1500);
    CHECK(bench.isMcuPowered(), "Charger woke BQ76952 via LD -> ESP32-S3 booted!");
    CHECK(bench.app()->state() == BmsState::CHARGING, "BMS entered CHARGING state");
    CHECK(bench.app()->isChargerConnected(), "/CHG_DETECT detected 54.4V charger (ADC=%u mV)", bench.bq.chgDetectAdcMv());
    CHECK((bench.bq.fetStatus() & bq::FET_STAT_CHG) != 0, "CHG FETs CLOSED for charging");
    CHECK((bench.bq.fetStatus() & bq::FET_STAT_DSG) == 0, "DSG FETs ISOLATED while charging");
    CHECK(bench.bq.packCurrentA() > 1.8, "Charging current flowing: %.2f A", bench.bq.packCurrentA());
    CHECK(bench.bq.balancingMask() != 0, "BQ76952 autonomous balancing active on Cell #7 (mask=0x%04X)", bench.bq.balancingMask());

    // Fast-forward charging & balancing until 51.6 V XR ceiling termination!
    bench.verbose = false;
    bool sawTermination = false;
    for (int sec = 0; sec < 1500; ++sec) {
        bench.runMs(1000, 50);
        if (bench.app()->isChargingComplete()) {
            sawTermination = true;
            break;
        }
    }
    bench.verbose = true;
    double deltaEndMv = (bench.bq.cellVoltageV(6) - bench.bq.cellVoltageV(0)) * 1000.0;
    std::printf("  [INFO] Charge terminated at Stack=%.2f V, MaxCell=%.3f V, Cell #7 delta=%.1f mV (was +%.1f mV)\n",
                bench.bq.stackVoltageV(), bench.bq.cellVoltageV(6), deltaEndMv, deltaInitMv);
    CHECK(sawTermination, "Charge terminated cleanly at 51.6 V / 3.97 V/cell XR ceiling!");
    CHECK((bench.bq.fetStatus() & bq::FET_STAT_CHG) == 0, "CHG FETs opened cleanly at charge complete");
    CHECK(deltaEndMv < deltaInitMv, "Autonomous balancing reduced Cell #7 imbalance (%.1f -> %.1f mV)", deltaInitMv, deltaEndMv);

    // =========================================================================
    // SCENARIO 7: 120A SHORT-CIRCUIT (SCD) -> LATCH-OFF (NO LD AUTO-RECOVERY!)
    // =========================================================================
    printBanner(7, "120A Short-Circuit Fault (SCD) -> Hardware Latch-Off -> S1 Long-Hold Recovery");
    bench.resetAll(75.0, 25.0);
    bench.bq.setButtonS1(true); bench.runMs(250); bench.bq.setButtonS1(false);
    bench.runMs(500);
    CHECK(bench.app()->state() == BmsState::RIDE_ACTIVE, "Pack riding normally before SCD injection");

    // Inject 120 A short circuit on PACK+!
    bench.bq.injectShortCircuit(120.0);
    bench.runMs(100);
    CHECK((bench.bq.fetStatus() & bq::FET_STAT_DSG) == 0, "Hardware SCD snapped DSG FETs OFF immediately!");
    CHECK(bench.app()->state() == BmsState::FAULT_LATCHED, "BMS locked into FAULT_LATCHED");
    CHECK(bench.busTxMaxDisMa == 0u, "CAN 0x33448 TX discharge limit dropped to 0 mA on fault (got %u)", bench.busTxMaxDisMa);
    CHECK(!bench.esc.isPowered(), "PACK+ cut to 0 V -> ESC de-energized immediately on SCD");

    // Remove physical short and wait 3 s — MUST REMAIN LATCHED OFF (no LD auto-recovery!)
    bench.bq.clearShortCircuit();
    bench.runMs(3000, 25);
    CHECK(bench.app()->state() == BmsState::FAULT_LATCHED && (bench.bq.fetStatus() & bq::FET_STAT_DSG) == 0,
          "SCDL stayed safely LATCHED OFF after short cleared (no false LD recovery!)");

    // User long-holds S1 (2.1 s) to explicitly clear fault & re-arm via PDSG!
    bench.bq.setButtonS1(true);  bench.runMs(2100);
    bench.bq.setButtonS1(false); bench.runMs(500);
    CHECK(bench.app()->state() == BmsState::RIDE_ACTIVE && (bench.bq.fetStatus() & bq::FET_STAT_DSG) != 0,
          "Explicit S1 long-hold recovered SCDL and re-armed safely via PDSG!");

    // =========================================================================
    // SCENARIO 8: THERMAL (OTF 88C) & CELL UNDERVOLTAGE (CUV 2.72V) FAULTS
    // =========================================================================
    printBanner(8, "Hardware Thermal Fault (RT1 OTF 88C) & Cell Undervoltage (CUV 2.72V)");
    bench.bq.injectFetTempOverride(88.0);
    bench.runMs(200);
    CHECK((bench.app()->telemetry().safetyStatusB & bq::SAF_B_OTF) != 0, "BQ76952 tripped OTF at 88C MOSFET temp");
    CHECK((bench.bq.fetStatus() & (bq::FET_STAT_DSG | bq::FET_STAT_CHG)) == 0, "Both DSG & CHG FETs opened on OTF");
    bench.bq.injectFetTempOverride(70.0); // Cool below 75C recovery
    bench.runMs(300);
    CHECK((bench.app()->telemetry().safetyStatusB & bq::SAF_B_OTF) == 0, "OTF cleared cleanly after cooling to 70C");
    bench.bq.injectFetTempOverride(-999.0);

    // Weak Cell #3 drops to 2.72 V (< 2.80 V CUV)
    bench.bq.injectCellVoltageOverride(2, 2.72);
    bench.runMs(250);
    CHECK((bench.app()->telemetry().safetyStatusA & bq::SAF_A_CUV) != 0, "BQ76952 tripped CUV on Cell #3 = 2.72V");
    CHECK((bench.bq.fetStatus() & bq::FET_STAT_DSG) == 0, "DSG FETs opened on CUV");
    CHECK((bench.bq.fetStatus() & bq::FET_STAT_CHG) != 0, "CHG FETs remained ENABLED on CUV so pack can recharge!");
    bench.bq.injectCellVoltageOverride(2, -1.0);
    bench.runMs(250);

    // =========================================================================
    // SCENARIO 9: I2C BUS GLITCH RESILIENCE + MANUAL 2000ms S1 SHUTDOWN
    // =========================================================================
    printBanner(9, "Transient I2C Glitch Retry + Manual 2000ms S1 Long-Hold Shutdown");
    bench.bq.injectI2cGlitches(2); // Inject 2 consecutive I2C NACKs!
    bench.runMs(200);
    CHECK(bench.app()->telemetry().i2cErrors >= 2 && bench.app()->telemetry().valid,
          "Recovered cleanly from 2 transient I2C NACK glitches (retries=%u)", bench.app()->telemetry().i2cErrors);
    CHECK(bench.esc.throttleCutouts() == 0, "Zero CAN ESC cutouts during I2C glitch recovery");

    // Manual 2.1 s hold on S1 -> Ship Mode
    bench.bq.setButtonS1(true);  bench.runMs(2150);
    bench.bq.setButtonS1(false); bench.runMs(250);
    CHECK(bench.bq.isInShipMode() && !bench.isMcuPowered(), "Manual 2000ms S1 hold entered Ship Mode!");

    std::printf("\n================================================================================\n");
    std::printf("LEVEL 3 SIL VERIFICATION SUMMARY: %d PASSED, %d FAILED\n", gPassed, gFailed);
    std::printf("================================================================================\n");
    return (gFailed == 0) ? 0 : 1;
}
