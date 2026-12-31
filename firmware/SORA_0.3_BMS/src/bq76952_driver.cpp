#include "bq76952_driver.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace sora {

static inline int16_t deciKelvinToCentiC(int16_t dk) {
    // 0.1 K -> 0.01 C: (dk - 2731.5) * 10
    int32_t cc = ((int32_t)dk * 10) - 27315;
    if (cc < -4000) cc = -4000;
    if (cc > 15000) cc = 15000;
    return (int16_t)cc;
}

bool Bq76952Driver::i2cWriteRetry(uint8_t reg, const uint8_t* data, size_t len) {
    for (int attempt = 0; attempt < MAX_I2C_RETRIES; ++attempt) {
        if (hal_.i2cWrite(bq::I2C_ADDR_7BIT, reg, data, len)) {
            return true;
        }
        ++i2cErrs_;
        hal_.delayUs(200);
    }
    return false;
}

bool Bq76952Driver::i2cReadRetry(uint8_t reg, uint8_t* data, size_t len) {
    for (int attempt = 0; attempt < MAX_I2C_RETRIES; ++attempt) {
        if (hal_.i2cRead(bq::I2C_ADDR_7BIT, reg, data, len)) {
            return true;
        }
        ++i2cErrs_;
        hal_.delayUs(200);
    }
    return false;
}

bool Bq76952Driver::directReadU1(uint8_t reg, uint8_t& val) {
    return i2cReadRetry(reg, &val, 1);
}

bool Bq76952Driver::directReadU2(uint8_t reg, uint16_t& val) {
    uint8_t b[2] = {};
    if (!i2cReadRetry(reg, b, 2)) return false;
    val = (uint16_t)(b[0] | ((uint16_t)b[1] << 8));
    return true;
}

bool Bq76952Driver::directReadI2(uint8_t reg, int16_t& val) {
    uint16_t u = 0;
    if (!directReadU2(reg, u)) return false;
    val = (int16_t)u;
    return true;
}

bool Bq76952Driver::subcmdCmdOnly(uint16_t subcmd) {
    uint8_t b[2] = { (uint8_t)(subcmd & 0xFF), (uint8_t)(subcmd >> 8) };
    if (!i2cWriteRetry(bq::CMD_SUBCMD_LOWER, b, 2)) return false;
    hal_.delayUs(250);
    return true;
}

bool Bq76952Driver::subcmdWrite(uint16_t addr, const uint8_t* data, size_t len) {
    if (len == 0 || len > 32) return false;
    uint8_t ab[2] = { (uint8_t)(addr & 0xFF), (uint8_t)(addr >> 8) };
    if (!i2cWriteRetry(bq::CMD_SUBCMD_LOWER, ab, 2)) return false;
    if (!i2cWriteRetry(bq::CMD_SUBCMD_DATA_START, data, len)) return false;

    uint8_t sum = (uint8_t)(ab[0] + ab[1]);
    for (size_t i = 0; i < len; ++i) sum = (uint8_t)(sum + data[i]);
    uint8_t chk_len[2] = { (uint8_t)(~sum), (uint8_t)(len + 4) };
    if (!i2cWriteRetry(bq::CMD_SUBCMD_CHECKSUM, chk_len, 2)) return false;
    hal_.delayUs(250);
    return true;
}

bool Bq76952Driver::subcmdRead(uint16_t subcmd, uint8_t* buf, size_t len) {
    if (len == 0 || len > 32) return false;
    uint8_t ab[2] = { (uint8_t)(subcmd & 0xFF), (uint8_t)(subcmd >> 8) };
    if (!i2cWriteRetry(bq::CMD_SUBCMD_LOWER, ab, 2)) return false;

    hal_.delayUs(60);
    uint8_t echo[2] = {};
    bool ready = false;
    for (int i = 0; i < 40; ++i) {
        if (i2cReadRetry(bq::CMD_SUBCMD_LOWER, echo, 2) && echo[0] == ab[0] && echo[1] == ab[1]) {
            ready = true;
            break;
        }
        hal_.delayUs(100);
    }
    if (!ready) return false;

    uint8_t rawLen = 0;
    if (!i2cReadRetry(bq::CMD_SUBCMD_LENGTH, &rawLen, 1) || rawLen < 4 || rawLen > 36) return false;
    uint8_t dataLen = (uint8_t)(rawLen - 4);

    uint8_t tmp[32] = {};
    if (!i2cReadRetry(bq::CMD_SUBCMD_DATA_START, tmp, dataLen)) return false;

    uint8_t sum = (uint8_t)(ab[0] + ab[1]);
    for (uint8_t i = 0; i < dataLen; ++i) {
        sum = (uint8_t)(sum + tmp[i]);
        if (i < len) buf[i] = tmp[i];
    }
    uint8_t expectedChk = (uint8_t)(~sum);
    uint8_t rxChk = 0;
    if (!i2cReadRetry(bq::CMD_SUBCMD_CHECKSUM, &rxChk, 1)) return false;
    return (rxChk == expectedChk);
}

bool Bq76952Driver::dmWriteU1(uint16_t addr, uint8_t v)  { return subcmdWrite(addr, &v, 1); }
bool Bq76952Driver::dmWriteI1(uint16_t addr, int8_t v)   { uint8_t u = (uint8_t)v; return subcmdWrite(addr, &u, 1); }
bool Bq76952Driver::dmWriteU2(uint16_t addr, uint16_t v) {
    uint8_t b[2] = { (uint8_t)(v & 0xFF), (uint8_t)(v >> 8) };
    return subcmdWrite(addr, b, 2);
}
bool Bq76952Driver::dmWriteI2(uint16_t addr, int16_t v)  { return dmWriteU2(addr, (uint16_t)v); }
bool Bq76952Driver::dmWriteF4(uint16_t addr, float v) {
    uint8_t b[4] = {};
    std::memcpy(b, &v, 4); // IEEE-754 little-endian
    return subcmdWrite(addr, b, 4);
}

bool Bq76952Driver::setCfgUpdateMode(bool enable) {
    if (!subcmdCmdOnly(enable ? bq::SUBCMD_SET_CFGUPDATE : bq::SUBCMD_EXIT_CFGUPDATE)) return false;
    for (int i = 0; i < 20; ++i) {
        uint16_t bs = 0;
        if (directReadU2(bq::CMD_BATTERY_STATUS, bs)) {
            bool inCfg = (bs & bq::BAT_STAT_CFGUPDATE) != 0;
            if (inCfg == enable) return true;
        }
        hal_.delayMs(1);
    }
    return false;
}

bool Bq76952Driver::initialize(const BqConfig& cfg) {
    hal_.delayMs(5); // TI datasheet max start-up time = 4.3 ms

    uint8_t devBuf[2] = {};
    if (!subcmdRead(bq::SUBCMD_DEVICE_NUMBER, devBuf, 2)) {
        hal_.log("[BQ76952] ERROR: I2C DEVICE_NUMBER read failed!\n");
        return false;
    }
    uint16_t devNum = (uint16_t)(devBuf[0] | ((uint16_t)devBuf[1] << 8));
    if (devNum != bq::EXPECTED_DEVICE_NUMBER) {
        hal_.log("[BQ76952] ERROR: Unexpected device ID 0x%04X (expected 0x%04X)\n", devNum, bq::EXPECTED_DEVICE_NUMBER);
        return false;
    }

    if (!setCfgUpdateMode(true)) {
        hal_.log("[BQ76952] ERROR: Could not enter CFGUPDATE!\n");
        return false;
    }

    bool ok = true;

    // 1. Shunt calibration (R45 = 200 uOhm -> CC_GAIN = 37.842) & DA_CONFIG (10 mA / 10 mV units)
    float ccGain  = 7568.4f / (float)cfg.shuntUohm;
    float capGain = ccGain * 298261.6178f;
    ok &= dmWriteF4(bq::DM_CC_GAIN, ccGain);
    ok &= dmWriteF4(bq::DM_CAPACITY_GAIN, capGain);
    ok &= dmWriteU1(bq::DM_DA_CONFIG, 0x06);

    // 2. External buck mode on SORA 0.3 (REGIN/BREG=GND, REG0/1/2 OFF, SLEEP disabled)
    ok &= dmWriteU1(bq::DM_REG0_CONFIG, 0x00);
    ok &= dmWriteU1(bq::DM_REG12_CONFIG, 0x00);
    ok &= dmWriteU2(bq::DM_POWER_CONFIG, 0x2882);

    // 3. Exact 13S cell channel map (VC1..VC12 + VC16, VC13..15 tied to C12+)
    ok &= dmWriteU2(bq::DM_VCELL_MODE, bq::SORA_VCELL_MODE_13S);

    // 4. Pin configuration (18k pull-ups for all 5 10k NTCs; TS2=0x00 wake-only; ALERT=0x2A open-drain)
    ok &= dmWriteU1(bq::DM_CONF_CFETOFF, 0x07); // /TEMP3 (Pack NTC #3 -> cell protection)
    ok &= dmWriteU1(bq::DM_CONF_DFETOFF, 0x03); // /TEMP_SHUNT (RT2 -> reported temp)
    ok &= dmWriteU1(bq::DM_CONF_ALERT,   0x2A); // Active-low open-drain ALERT (R26=1M pull-up)
    ok &= dmWriteU1(bq::DM_CONF_TS1,     0x07); // /TEMP1 (Pack NTC #1 -> cell protection)
    ok &= dmWriteU1(bq::DM_CONF_TS2,     0x00); // /WAKE (S1 shutdown wake ONLY)
    ok &= dmWriteU1(bq::DM_CONF_TS3,     0x07); // /TEMP2 (Pack NTC #2 -> cell protection)
    ok &= dmWriteU1(bq::DM_CONF_HDQ,     0x00); // Unused
    ok &= dmWriteU1(bq::DM_CONF_DCHG,    0x0F); // /TEMP_FETS (RT1 MOSFET NTC -> OTF protection!)
    ok &= dmWriteU1(bq::DM_CONF_DDSG,    0x00); // Unused

    // 5. FET Options: Auto Pre-Discharge (PDSG) enabled + Host FET Control + Series FETs (0x1D)
    autoPdsg_ = true;
    ok &= dmWriteU1(bq::DM_FET_OPTIONS, 0x1D);
    ok &= dmWriteU1(bq::DM_FET_PDSG_TIMEOUT, (uint8_t)std::min<uint16_t>(255, cfg.pdsgTimeoutMs / 10));
    ok &= dmWriteU1(bq::DM_FET_PDSG_STOP_DV, (uint8_t)std::min<uint16_t>(255, cfg.pdsgStopDeltaMv / 10));
    ok &= dmWriteI2(bq::DM_PROT_BODY_DIODE_TH, 500); // 500 mA body diode threshold

    // 6. CRITICAL SORA 0.3 RULE: Disable LD Load-Detect Auto-Recovery (LD monitors /CHG_IN+!)
    ok &= dmWriteU2(bq::DM_PROT_CONF, 0x0002); // Bit 1 = PACK_FUSE/default, LD auto-recovery bits = 0!
    ok &= dmWriteU1(bq::DM_SCDL_LATCH_LIMIT, 1);  // Latch immediately on SCD
    ok &= dmWriteU1(bq::DM_SCDL_RECOV_TIME,  0);  // Never auto-recover SCD via LD — host recovery only!
    ok &= dmWriteU1(bq::DM_OCDL_LATCH_LIMIT, 1);  // Latch on sustained OCD
    ok &= dmWriteU1(bq::DM_OCDL_RECOV_TIME,  0);  // Host recovery only!

    // 7. Voltage protections (COV / CUV)
    auto clampU8 = [](int v, int lo, int hi) -> uint8_t {
        return (uint8_t)(v < lo ? lo : (v > hi ? hi : v));
    };
    ok &= dmWriteU1(bq::DM_COV_THRESHOLD,  clampU8((int)std::lround(cfg.covLimitMv / 50.6f), 20, 110));
    ok &= dmWriteU1(bq::DM_COV_RECOV_HYST, clampU8((int)std::lround(cfg.covHystMv / 50.6f), 2, 20));
    ok &= dmWriteU2(bq::DM_COV_DELAY,      150); // ~500 ms
    ok &= dmWriteU1(bq::DM_CUV_THRESHOLD,  clampU8((int)std::lround(cfg.cuvLimitMv / 50.6f), 20, 90));
    ok &= dmWriteU1(bq::DM_CUV_RECOV_HYST, clampU8((int)std::lround(cfg.cuvHystMv / 50.6f), 2, 20));
    ok &= dmWriteU2(bq::DM_CUV_DELAY,      300); // ~1000 ms

    // 8. Current protections (OCC / OCD1 / OCD2 / SCD) scaled to R45 = 200 uOhm
    uint8_t occTh  = clampU8((int)std::lround((float)cfg.occLimitA  * cfg.shuntUohm / 2000.0f), 2, 62);
    uint8_t ocd1Th = clampU8((int)std::lround((float)cfg.ocd1LimitA * cfg.shuntUohm / 2000.0f), 2, 100);
    uint8_t ocd2Th = clampU8((int)std::lround((float)cfg.ocd2LimitA * cfg.shuntUohm / 2000.0f), 2, 100);
    uint8_t occDl  = clampU8((int)std::lround((cfg.occDelayMs  - 6.6f) / 3.3f), 1, 127);
    uint8_t ocd1Dl = clampU8((int)std::lround((cfg.ocd1DelayMs - 6.6f) / 3.3f), 1, 127);
    uint8_t ocd2Dl = clampU8((int)std::lround((cfg.ocd2DelayMs - 6.6f) / 3.3f), 1, 127);

    uint16_t scdMv = (uint16_t)((uint32_t)cfg.scdLimitA * cfg.shuntUohm / 1000u);
    uint8_t scdIdx = 0;
    for (int i = 15; i >= 0; --i) {
        if (scdMv >= bq::SCD_MV_TABLE[i]) { scdIdx = (uint8_t)i; break; }
    }
    uint8_t scdDl = clampU8((int)(cfg.scdDelayUs / 15) + 1, 1, 31);

    ok &= dmWriteU1(bq::DM_OCC_THRESHOLD,  occTh);
    ok &= dmWriteU1(bq::DM_OCC_DELAY,      occDl);
    ok &= dmWriteU1(bq::DM_OCD1_THRESHOLD, ocd1Th);
    ok &= dmWriteU1(bq::DM_OCD1_DELAY,     ocd1Dl);
    ok &= dmWriteU1(bq::DM_OCD2_THRESHOLD, ocd2Th);
    ok &= dmWriteU1(bq::DM_OCD2_DELAY,     ocd2Dl);
    ok &= dmWriteU1(bq::DM_SCD_THRESHOLD,  scdIdx);
    ok &= dmWriteU1(bq::DM_SCD_DELAY,      scdDl);

    // 9. Temperature protections (OTC / OTD / OTF / OTINT / UTC / UTD)
    ok &= dmWriteI1(bq::DM_OTC_THRESHOLD,   cfg.otcDegC);
    ok &= dmWriteI1(bq::DM_OTC_RECOVERY,    (int8_t)(cfg.otcDegC - 5));
    ok &= dmWriteU1(bq::DM_OTC_DELAY,       2);
    ok &= dmWriteI1(bq::DM_OTD_THRESHOLD,   cfg.otdDegC);
    ok &= dmWriteI1(bq::DM_OTD_RECOVERY,    (int8_t)(cfg.otdDegC - 5));
    ok &= dmWriteU1(bq::DM_OTD_DELAY,       2);
    ok &= dmWriteI1(bq::DM_OTF_THRESHOLD,   cfg.otfDegC);
    ok &= dmWriteI1(bq::DM_OTF_RECOVERY,    (int8_t)(cfg.otfDegC - 10));
    ok &= dmWriteU1(bq::DM_OTF_DELAY,       2);
    ok &= dmWriteI1(bq::DM_OTINT_THRESHOLD, cfg.otintDegC);
    ok &= dmWriteI1(bq::DM_OTINT_RECOVERY,  (int8_t)(cfg.otintDegC - 10));
    ok &= dmWriteU1(bq::DM_OTINT_DELAY,     2);
    ok &= dmWriteI1(bq::DM_UTC_THRESHOLD,   cfg.utcDegC);
    ok &= dmWriteI1(bq::DM_UTC_RECOVERY,    (int8_t)(cfg.utcDegC + 5));
    ok &= dmWriteU1(bq::DM_UTC_DELAY,       2);
    ok &= dmWriteI1(bq::DM_UTD_THRESHOLD,   cfg.utdDegC);
    ok &= dmWriteI1(bq::DM_UTD_RECOVERY,    (int8_t)(cfg.utdDegC + 5));
    ok &= dmWriteU1(bq::DM_UTD_DELAY,       2);

    // 10. Enable Protections A, B, C & ALERT masks
    uint8_t protA = bq::SAF_A_CUV | bq::SAF_A_COV | bq::SAF_A_OCC | bq::SAF_A_OCD1 | bq::SAF_A_OCD2 | bq::SAF_A_SCD;
    uint8_t protB = bq::SAF_B_OTC | bq::SAF_B_OTD | bq::SAF_B_OTF | bq::SAF_B_OTINT | bq::SAF_B_UTC | bq::SAF_B_UTD;
    uint8_t protC = bq::SAF_C_SCDL | bq::SAF_C_OCDL;
    ok &= dmWriteU1(bq::DM_PROT_ENABLED_A, protA);
    ok &= dmWriteU1(bq::DM_PROT_ENABLED_B, protB);
    ok &= dmWriteU1(bq::DM_PROT_ENABLED_C, protC);
    ok &= dmWriteU1(bq::DM_PROT_CHG_FET_A, bq::SAF_A_COV | bq::SAF_A_OCC);
    ok &= dmWriteU1(bq::DM_PROT_CHG_FET_B, bq::SAF_B_OTC | bq::SAF_B_OTF | bq::SAF_B_OTINT | bq::SAF_B_UTC);
    ok &= dmWriteU1(bq::DM_PROT_DSG_FET_A, bq::SAF_A_CUV | bq::SAF_A_OCD1 | bq::SAF_A_OCD2 | bq::SAF_A_SCD);
    ok &= dmWriteU1(bq::DM_PROT_DSG_FET_B, bq::SAF_B_OTD | bq::SAF_B_OTF | bq::SAF_B_OTINT | bq::SAF_B_UTD);
    ok &= dmWriteU1(bq::DM_SF_ALERT_MASK_A, protA);
    ok &= dmWriteU1(bq::DM_SF_ALERT_MASK_B, protB);
    ok &= dmWriteU1(bq::DM_SF_ALERT_MASK_C, protC);
    ok &= dmWriteU2(bq::DM_ALARM_DEFAULT_MASK, 0x1000); // Safety Status triggers ALERT pin

    // 11. Autonomous internal balancing (safe thermal bounds for SORA 0.3)
    ok &= dmWriteU1(bq::DM_CBAL_MAX_CELLS,      cfg.maxBalancedCells);
    ok &= dmWriteI1(bq::DM_CBAL_MAX_INT_TEMP,   cfg.balMaxChipTempC);
    ok &= dmWriteI1(bq::DM_CBAL_MIN_CELL_TEMP,  5);
    ok &= dmWriteI1(bq::DM_CBAL_MAX_CELL_TEMP,  45);
    ok &= dmWriteU1(bq::DM_CBAL_INTERVAL,       5);
    ok &= dmWriteI2(bq::DM_CBAL_CHG_MIN_CELL_V, (int16_t)cfg.balMinCellMv);
    ok &= dmWriteU1(bq::DM_CBAL_CHG_MIN_DELTA,  cfg.balStartDeltaMv);
    ok &= dmWriteU1(bq::DM_CBAL_CHG_STOP_DELTA, cfg.balStopDeltaMv);
    ok &= dmWriteI2(bq::DM_CBAL_RLX_MIN_CELL_V, (int16_t)cfg.balMinCellMv);
    ok &= dmWriteU1(bq::DM_CBAL_RLX_MIN_DELTA,  cfg.balStartDeltaMv);
    ok &= dmWriteU1(bq::DM_CBAL_RLX_STOP_DELTA, cfg.balStopDeltaMv);
    ok &= dmWriteI2(bq::DM_DSG_CURR_TH,         10); // 100 mA
    ok &= dmWriteI2(bq::DM_CHG_CURR_TH,         10); // 100 mA
    ok &= dmWriteU1(bq::DM_CBAL_CONF,           0x03); // Enable balancing during CHG & RELAX

    // Keep FETs OFF until firmware explicitly enables them after self-check!
    ok &= subcmdCmdOnly(bq::SUBCMD_ALL_FETS_OFF);

    // Enable normal autonomous FET control (exits default FET test mode if not already set)
    uint8_t mfgBuf[2] = {};
    if (subcmdRead(bq::SUBCMD_MFG_STATUS, mfgBuf, 2)) {
        uint16_t mfg = (uint16_t)(mfgBuf[0] | ((uint16_t)mfgBuf[1] << 8));
        if ((mfg & (1u << 4)) == 0) {
            ok &= subcmdCmdOnly(bq::SUBCMD_FET_ENABLE);
        }
    }

    ok &= setCfgUpdateMode(false);
    ok &= subcmdCmdOnly(bq::SUBCMD_SLEEP_DISABLE);

    hal_.log("[BQ76952] Init %s (ID=0x%04X, 13S=0x%04X, Shunt=%uuOhm, SCD=%uA, PDSG=%ums, BalMax=%u)\n",
             ok ? "OK" : "FAIL", devNum, bq::SORA_VCELL_MODE_13S,
             cfg.shuntUohm, cfg.scdLimitA, cfg.pdsgTimeoutMs, cfg.maxBalancedCells);
    return ok;
}

bool Bq76952Driver::setFets(bool allowChg, bool allowDsg) {
    // Remember FET_CONTROL (0x0097) inverted semantics: 1 = FORCE OFF!
    // Never assert PDSG_OFF when auto-PDSG is active (prevents breaking pre-discharge!)
    uint8_t ctrl = bq::FET_CTRL_PCHG_OFF;
    if (!allowDsg) ctrl |= bq::FET_CTRL_DSG_OFF;
    if (!autoPdsg_ && !allowDsg) ctrl |= bq::FET_CTRL_PDSG_OFF;
    if (!allowChg) ctrl |= bq::FET_CTRL_CHG_OFF;
    return subcmdWrite(bq::SUBCMD_FET_CONTROL, &ctrl, 1);
}

bool Bq76952Driver::allFetsOff() {
    return setFets(false, false);
}

bool Bq76952Driver::recoverLatchedFaults() {
    bool ok = true;
    ok &= subcmdCmdOnly(bq::SUBCMD_SCDL_RECOVER);
    ok &= subcmdCmdOnly(bq::SUBCMD_OCDL_RECOVER);
    return ok;
}

bool Bq76952Driver::enterShutdownShipMode() {
    allFetsOff();
    // Per TI SLUUBY2B: SHUTDOWN (0x0010) must be issued TWICE consecutively!
    bool ok = subcmdCmdOnly(bq::SUBCMD_SHUTDOWN);
    hal_.delayMs(2);
    ok &= subcmdCmdOnly(bq::SUBCMD_SHUTDOWN);
    return ok;
}

bool Bq76952Driver::pollTelemetry(BqTelemetry& out) {
    bool ok = true;
    uint16_t minMv = 65535, maxMv = 0;

    for (int i = 0; i < 13; ++i) {
        int16_t mv = 0;
        uint8_t reg = (uint8_t)(bq::CMD_VOLTAGE_CELL_1 + bq::SORA_CELL_CHANNELS[i] * 2);
        if (!directReadI2(reg, mv)) { ok = false; break; }
        uint16_t v = (mv > 0) ? (uint16_t)mv : 0;
        out.cellMv[i] = v;
        if (v < minMv) minMv = v;
        if (v > maxMv) maxMv = v;
    }

    int16_t vStack = 0, vPack = 0, vLd = 0, cc2 = 0;
    ok &= directReadI2(bq::CMD_VOLTAGE_STACK, vStack);
    ok &= directReadI2(bq::CMD_VOLTAGE_PACK,  vPack);
    ok &= directReadI2(bq::CMD_VOLTAGE_LD,    vLd);
    ok &= directReadI2(bq::CMD_CURRENT_CC2,   cc2);

    int16_t tTs1 = 0, tTs3 = 0, tCfet = 0, tDfet = 0, tDchg = 0, tInt = 0;
    ok &= directReadI2(bq::CMD_TEMP_TS1,     tTs1);
    ok &= directReadI2(bq::CMD_TEMP_TS3,     tTs3);
    ok &= directReadI2(bq::CMD_TEMP_CFETOFF, tCfet);
    ok &= directReadI2(bq::CMD_TEMP_DFETOFF, tDfet);
    ok &= directReadI2(bq::CMD_TEMP_DCHG,    tDchg);
    ok &= directReadI2(bq::CMD_TEMP_INT,     tInt);

    ok &= directReadU1(bq::CMD_SAFETY_STATUS_A, out.safetyStatusA);
    ok &= directReadU1(bq::CMD_SAFETY_STATUS_B, out.safetyStatusB);
    ok &= directReadU1(bq::CMD_SAFETY_STATUS_C, out.safetyStatusC);
    ok &= directReadU1(bq::CMD_FET_STATUS,      out.fetStatus);
    ok &= directReadU2(bq::CMD_BATTERY_STATUS,  out.batteryStatus);

    uint8_t balBuf[2] = {};
    if (ok && subcmdRead(bq::SUBCMD_CB_ACTIVE_CELLS, balBuf, 2)) {
        out.balActiveMask = (uint16_t)(balBuf[0] | ((uint16_t)balBuf[1] << 8));
    }

    out.i2cErrors = i2cErrs_;
    if (!ok) return false;

    out.minCellMv      = minMv;
    out.maxCellMv      = maxMv;
    out.cellDeltaMv    = (maxMv >= minMv) ? (uint16_t)(maxMv - minMv) : 0;
    out.stackVoltageMv = (vStack > 0) ? (uint32_t)vStack * 10u : 0u;
    out.packVoltageMv  = (vPack  > 0) ? (uint32_t)vPack  * 10u : 0u;
    out.ldVoltageMv    = (vLd    > 0) ? (uint32_t)vLd    * 10u : 0u;
    out.currentMa      = (int32_t)cc2 * 10; // 10 mA/LSB

    out.cellTempCentiC[0] = deciKelvinToCentiC(tTs1);
    out.cellTempCentiC[1] = deciKelvinToCentiC(tTs3);
    out.cellTempCentiC[2] = deciKelvinToCentiC(tCfet);
    out.cellTempMinCentiC = std::min({out.cellTempCentiC[0], out.cellTempCentiC[1], out.cellTempCentiC[2]});
    out.cellTempMaxCentiC = std::max({out.cellTempCentiC[0], out.cellTempCentiC[1], out.cellTempCentiC[2]});
    out.shuntTempCentiC   = deciKelvinToCentiC(tDfet);
    out.fetTempCentiC     = deciKelvinToCentiC(tDchg);
    out.dieTempCentiC     = deciKelvinToCentiC(tInt);
    out.valid             = true;
    return true;
}

} // namespace sora
