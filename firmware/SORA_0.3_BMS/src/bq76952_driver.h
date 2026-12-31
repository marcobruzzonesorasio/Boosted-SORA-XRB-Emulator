#pragma once
/*
 * BOOSTED SORA 0.3 (rev 0.3.5) — Portable TI BQ76952 Driver
 * Implements exact TI SLUUBY2B Direct Commands, Subcommand RAM + Checksum,
 * CFGUPDATE transaction safety, 13S (0x8FFF) sensing, 200 uOhm shunt calibration,
 * auto-PDSG (150 ms), latch-off SCD/OCD (LD auto-recovery disabled), and Ship Mode.
 */

#include "bq76952_regs.h"
#include "sora_hal.h"

namespace sora {

struct BqConfig {
    uint32_t shuntUohm          = 200;    // R45 WSLP5931L2000FEA = 200 uOhm
    uint16_t covLimitMv         = 4250;   // Hardware cell OV backstop
    uint16_t covHystMv          = 100;
    uint16_t cuvLimitMv         = 2800;   // Hardware cell UV cutoff
    uint16_t cuvHystMv          = 250;
    uint16_t ocd1LimitA         = 50;     // 10 mV across 200 uOhm
    uint16_t ocd1DelayMs        = 100;
    uint16_t ocd2LimitA         = 60;     // 12 mV across 200 uOhm
    uint16_t ocd2DelayMs        = 20;
    uint16_t occLimitA          = 30;     // 6 mV (> 23 A max regen!)
    uint16_t occDelayMs         = 50;
    uint16_t scdLimitA          = 100;    // 20 mV (index 1) across 200 uOhm
    uint16_t scdDelayUs         = 45;
    int8_t   otcDegC            = 45;
    int8_t   otdDegC            = 60;
    int8_t   otfDegC            = 85;     // MOSFET NTC RT1 (DCHG pin)
    int8_t   otintDegC          = 85;
    int8_t   utcDegC            = 0;
    int8_t   utdDegC            = -15;
    uint16_t pdsgTimeoutMs      = 150;    // Protects R63 (30R PWR163) against shorted ESC
    uint16_t pdsgStopDeltaMv    = 500;
    uint8_t  maxBalancedCells   = 3;      // Keeps BQ76952 & 20R row cool
    int8_t   balMaxChipTempC    = 75;
    uint16_t balMinCellMv       = 3850;
    uint8_t  balStartDeltaMv    = 20;
    uint8_t  balStopDeltaMv     = 12;
};

struct BqTelemetry {
    uint16_t cellMv[13]         = {};
    uint16_t minCellMv          = 0;
    uint16_t maxCellMv          = 0;
    uint16_t cellDeltaMv        = 0;
    uint32_t stackVoltageMv     = 0;
    uint32_t packVoltageMv      = 0;
    uint32_t ldVoltageMv        = 0;      // /CHG_IN+ sense on SORA 0.3
    int32_t  currentMa          = 0;      // positive = charging, negative = discharging
    int16_t  cellTempCentiC[3]  = {};     // TS1, TS3, CFETOFF (0.01 C)
    int16_t  cellTempMinCentiC  = 2500;
    int16_t  cellTempMaxCentiC  = 2500;
    int16_t  fetTempCentiC      = 2500;   // RT1 on DCHG
    int16_t  shuntTempCentiC    = 2500;   // RT2 on DFETOFF
    int16_t  dieTempCentiC      = 2500;   // Internal BQ76952 die temp
    uint8_t  safetyStatusA      = 0;
    uint8_t  safetyStatusB      = 0;
    uint8_t  safetyStatusC      = 0;
    uint8_t  fetStatus          = 0;
    uint16_t balActiveMask      = 0;
    uint16_t batteryStatus      = 0;
    bool     valid              = false;
    uint32_t i2cErrors          = 0;

    bool hasAnyFault() const {
        return (safetyStatusA != 0) || (safetyStatusB != 0) || (safetyStatusC != 0);
    }
    bool hasLatchedFault() const {
        return (safetyStatusC & (bq::SAF_C_SCDL | bq::SAF_C_OCDL | bq::SAF_C_COVL)) != 0;
    }
    bool isDsgOn()  const { return (fetStatus & bq::FET_STAT_DSG)  != 0; }
    bool isChgOn()  const { return (fetStatus & bq::FET_STAT_CHG)  != 0; }
    bool isPdsgOn() const { return (fetStatus & bq::FET_STAT_PDSG) != 0; }
};

class Bq76952Driver {
public:
    explicit Bq76952Driver(IHal& hal) : hal_(hal) {}

    bool initialize(const BqConfig& cfg);
    bool pollTelemetry(BqTelemetry& out);

    // Atomic FET control (handles inverted FET_CONTROL bits + auto-PDSG safety!)
    bool setFets(bool allowChg, bool allowDsg);
    bool allFetsOff();

    // Clear latched SCD/OCD faults (after user/host confirms fault cleared)
    bool recoverLatchedFaults();

    // Enter true ultra-low-power Ship Mode (<1 uA, drops REG18 -> shuts off LMR38020)
    // Per TI SLUUBY2B: SHUTDOWN (0x0010) must be sent TWICE within 4 seconds!
    bool enterShutdownShipMode();

    // Low-level protocol helpers (with automatic retry against transient I2C glitches)
    bool directReadU1(uint8_t reg, uint8_t& val);
    bool directReadU2(uint8_t reg, uint16_t& val);
    bool directReadI2(uint8_t reg, int16_t& val);
    bool subcmdCmdOnly(uint16_t subcmd);
    bool subcmdRead(uint16_t subcmd, uint8_t* buf, size_t len);
    bool subcmdWrite(uint16_t subcmd, const uint8_t* data, size_t len);
    bool dmWriteU1(uint16_t addr, uint8_t v);
    bool dmWriteI1(uint16_t addr, int8_t v);
    bool dmWriteU2(uint16_t addr, uint16_t v);
    bool dmWriteI2(uint16_t addr, int16_t v);
    bool dmWriteF4(uint16_t addr, float v);

    uint32_t i2cErrorCount() const { return i2cErrs_; }

private:
    static constexpr int MAX_I2C_RETRIES = 3;

    bool i2cWriteRetry(uint8_t reg, const uint8_t* data, size_t len);
    bool i2cReadRetry(uint8_t reg, uint8_t* data, size_t len);
    bool setCfgUpdateMode(bool enable);

    IHal&    hal_;
    bool     autoPdsg_ = true;
    uint32_t i2cErrs_  = 0;
};

} // namespace sora
