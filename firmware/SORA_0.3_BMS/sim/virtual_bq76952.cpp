#include "virtual_bq76952.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace sora {
namespace sim {

VirtualBq76952::VirtualBq76952() {
    resetPack(70.0, 25.0);
}

void VirtualBq76952::resetPack(double initSocPct, double ambientC) {
    inShipMode_       = true;
    pendingShutdown1_ = false;
    shutdownTimerMs_  = 0.0;
    btnS1_            = false;
    chargerConn_      = false;
    escLoadA_         = 0.0;
    shortCircuitA_    = 0.0;
    i2cGlitchRemain_  = 0;
    ambientC_         = ambientC;
    tCellC_[0] = tCellC_[1] = tCellC_[2] = ambientC;
    tFetC_ = tShuntC_ = tDieC_ = ambientC;
    fetTempOverrideC_ = -999.0;
    vPackBus_         = 0.0;
    iPackA_           = 0.0;
    cfgUpdate_        = false;
    fetEn_            = false;
    hostFetCtrl_      = 0x0F;
    fetStatus_        = 0x00;
    pdsgActive_       = false;
    pdsgElapsedMs_    = 0.0;
    pdsgTimedOut_     = false;
    dsgWasOff_        = true;
    safetyA_ = safetyB_ = safetyC_ = 0;
    alertPinAsserted_ = false;
    balActiveMask_    = 0;
    tCovMs_ = tCuvMs_ = tOcd1Ms_ = tOcd2Ms_ = tOccMs_ = tOtfMs_ = 0.0;
    dm_.clear();

    double s01 = std::max(0.0, std::min(1.0, initSocPct / 100.0));
    for (int i = 0; i < 13; ++i) {
        cellSoc_[i]       = s01;
        cellOverrideV_[i] = -1.0;
        cellV_[i]         = socToOcv(s01);
    }
}

void VirtualBq76952::setCellSocOffset(int idx, double deltaSocPct) {
    if (idx < 0 || idx >= 13) return;
    cellSoc_[idx] = std::max(0.0, std::min(1.0, cellSoc_[idx] + deltaSocPct / 100.0));
    cellV_[idx]   = socToOcv(cellSoc_[idx]);
}

void VirtualBq76952::injectCellVoltageOverride(int idx, double v) {
    if (idx >= 0 && idx < 13) cellOverrideV_[idx] = v;
}

void VirtualBq76952::injectFetTempOverride(double c) { fetTempOverrideC_ = c; }
void VirtualBq76952::injectShortCircuit(double amps) { shortCircuitA_ = amps; }
void VirtualBq76952::clearShortCircuit()             { shortCircuitA_ = 0.0; }
void VirtualBq76952::injectI2cGlitches(int count)    { i2cGlitchRemain_ = count; }

void VirtualBq76952::setButtonS1(bool pressed) {
    btnS1_ = pressed;
    // Hardware wake-up from Ship Mode when S1 pulls TS2 low!
    if (inShipMode_ && pressed) {
        inShipMode_       = false;
        pendingShutdown1_ = false;
        cfgUpdate_        = false;
        fetEn_            = false;
        hostFetCtrl_      = 0x0F;
        fetStatus_        = 0x00;
        dsgWasOff_        = true;
    }
}

void VirtualBq76952::setCharger(bool connected, double voltageV, double maxCurrentA) {
    chargerConn_ = connected;
    chargerV_    = voltageV;
    chargerMaxA_ = maxCurrentA;
    // Hardware wake-up from Ship Mode when charger pulls LD (/CHG_IN+) high!
    if (inShipMode_ && connected && voltageV > 20.0) {
        inShipMode_       = false;
        pendingShutdown1_ = false;
        cfgUpdate_        = false;
        fetEn_            = false;
        hostFetCtrl_      = 0x0F;
        fetStatus_        = 0x00;
        dsgWasOff_        = true;
    }
}

void VirtualBq76952::setEscLoadCurrentA(double dischargePosRegenNegA) {
    escLoadA_ = dischargePosRegenNegA;
}

double VirtualBq76952::socToOcv(double s) {
    // Smooth 18650 NMC/NCA curve: 0%=3.00V .. 100%=3.97V (matches OEM XR ceiling)
    struct Pt { double s; double v; };
    static constexpr Pt kC[] = {
        {0.00, 3.000}, {0.05, 3.250}, {0.15, 3.450}, {0.30, 3.580},
        {0.50, 3.680}, {0.70, 3.780}, {0.88, 3.890}, {1.00, 3.970}, {1.15, 4.180}
    };
    if (s <= kC[0].s) return kC[0].v;
    constexpr size_t N = sizeof(kC) / sizeof(kC[0]);
    if (s >= kC[N - 1].s) return kC[N - 1].v;
    for (size_t i = 1; i < N; ++i) {
        if (s <= kC[i].s) {
            double t = (s - kC[i - 1].s) / (kC[i].s - kC[i - 1].s);
            return kC[i - 1].v + t * (kC[i].v - kC[i - 1].v);
        }
    }
    return 3.970;
}

double VirtualBq76952::stackVoltageV() const {
    double s = 0.0;
    for (double v : cellV_) s += v;
    return s;
}

uint16_t VirtualBq76952::chgDetectAdcMv() const {
    // Exact SORA 0.3 rev 0.3.5 divider: R70=100k, R71=5.1k, D26=MMSZ4685T1G (3.6V sharp)
    if (!chargerConn_) {
        // D25 MURS320 worst-case hot leakage ~5 uA * 4.85k = 24 mV
        return 23;
    }
    double v = chargerV_ * (5.1 / 105.1) * 1000.0;
    if (v > 3600.0) v = 3600.0;
    return (uint16_t)std::lround(v);
}

uint8_t VirtualBq76952::readDmU1(uint16_t addr, uint8_t def) const {
    auto it = dm_.find(addr);
    return (it == dm_.end()) ? def : it->second;
}

uint16_t VirtualBq76952::readDmU2(uint16_t addr, uint16_t def) const {
    if (!dm_.count(addr) || !dm_.count((uint16_t)(addr + 1))) return def;
    return (uint16_t)(dm_.at(addr) | ((uint16_t)dm_.at((uint16_t)(addr + 1)) << 8));
}

float VirtualBq76952::readDmF4(uint16_t addr, float def) const {
    uint8_t b[4];
    for (int i = 0; i < 4; ++i) {
        if (!dm_.count((uint16_t)(addr + i))) return def;
        b[i] = dm_.at((uint16_t)(addr + i));
    }
    float out = def;
    std::memcpy(&out, b, 4);
    return out;
}

void VirtualBq76952::executeSubcommand(uint16_t subcmd) {
    lastSubcmd_ = subcmd;
    ramLen_     = 0;
    std::memset(ramBuf_, 0, sizeof(ramBuf_));

    auto setRam = [&](const uint8_t* d, uint8_t n) {
        ramLen_ = n;
        if (n > 0) std::memcpy(ramBuf_, d, n);
        uint8_t sum = (uint8_t)((subcmd & 0xFF) + (subcmd >> 8));
        for (uint8_t i = 0; i < n; ++i) sum = (uint8_t)(sum + d[i]);
        ramChk_ = (uint8_t)(~sum);
    };

    switch (subcmd) {
        case bq::SUBCMD_DEVICE_NUMBER: {
            uint8_t d[2] = { 0x95, 0x76 }; // 0x7695
            setRam(d, 2);
            break;
        }
        case bq::SUBCMD_MFG_STATUS: {
            uint16_t mfg = fetEn_ ? (1u << 4) : 0u;
            uint8_t d[2] = { (uint8_t)(mfg & 0xFF), (uint8_t)(mfg >> 8) };
            setRam(d, 2);
            break;
        }
        case bq::SUBCMD_CB_ACTIVE_CELLS: {
            uint8_t d[2] = { (uint8_t)(balActiveMask_ & 0xFF), (uint8_t)(balActiveMask_ >> 8) };
            setRam(d, 2);
            break;
        }
        case bq::SUBCMD_SET_CFGUPDATE:
            cfgUpdate_ = true;
            break;
        case bq::SUBCMD_EXIT_CFGUPDATE:
            cfgUpdate_ = false;
            break;
        case bq::SUBCMD_FET_ENABLE:
            fetEn_ = true;
            break;
        case bq::SUBCMD_ALL_FETS_OFF:
            hostFetCtrl_ = 0x0F;
            break;
        case bq::SUBCMD_ALL_FETS_ON:
            hostFetCtrl_ = 0x00;
            break;
        case bq::SUBCMD_SCDL_RECOVER:
            safetyA_ &= (uint8_t)(~bq::SAF_A_SCD);
            safetyC_ &= (uint8_t)(~bq::SAF_C_SCDL);
            pdsgTimedOut_ = false;
            break;
        case bq::SUBCMD_OCDL_RECOVER:
            safetyA_ &= (uint8_t)(~(bq::SAF_A_OCD1 | bq::SAF_A_OCD2));
            safetyC_ &= (uint8_t)(~bq::SAF_C_OCDL);
            pdsgTimedOut_ = false;
            break;
        case bq::SUBCMD_SHUTDOWN:
            if (pendingShutdown1_ && shutdownTimerMs_ < 4000.0) {
                // Second SHUTDOWN within 4 s -> enter true Ship Mode (REG18=0)!
                inShipMode_       = true;
                pendingShutdown1_ = false;
                fetStatus_        = 0x00;
                pdsgActive_       = false;
                vPackBus_         = 0.0;
                iPackA_           = 0.0;
            } else {
                pendingShutdown1_ = true;
                shutdownTimerMs_  = 0.0;
            }
            break;
        default:
            break;
    }
}

bool VirtualBq76952::i2cWrite(uint8_t reg, const uint8_t* data, size_t len) {
    if (inShipMode_) return false;
    if (i2cGlitchRemain_ > 0) { --i2cGlitchRemain_; return false; }

    if (reg == bq::CMD_SUBCMD_LOWER && len == 2) {
        uint16_t cmd = (uint16_t)(data[0] | ((uint16_t)data[1] << 8));
        // If it's a command-only / read subcmd (not DataMem or FET_CONTROL write), execute now
        lastSubcmd_ = cmd;
        if (cmd < 0x9180 && cmd != bq::SUBCMD_FET_CONTROL) {
            executeSubcommand(cmd);
        }
        return true;
    }
    if (reg == bq::CMD_SUBCMD_DATA_START && len <= 32) {
        std::memcpy(writeStage_, data, len);
        return true;
    }
    if (reg == bq::CMD_SUBCMD_CHECKSUM && len == 2) {
        uint8_t rxChk = data[0];
        uint8_t rxLen = data[1];
        if (rxLen < 4 || rxLen > 36) return false;
        uint8_t n = (uint8_t)(rxLen - 4);
        uint8_t sum = (uint8_t)((lastSubcmd_ & 0xFF) + (lastSubcmd_ >> 8));
        for (uint8_t i = 0; i < n; ++i) sum = (uint8_t)(sum + writeStage_[i]);
        if ((uint8_t)(~sum) != rxChk) return false; // Real BQ76952 drops bad checksums!

        if (lastSubcmd_ == bq::SUBCMD_FET_CONTROL && n == 1) {
            hostFetCtrl_ = writeStage_[0];
            if ((hostFetCtrl_ & bq::FET_CTRL_DSG_OFF) != 0) {
                pdsgActive_   = false;
                pdsgTimedOut_ = false;
                dsgWasOff_    = true;
            }
            return true;
        }
        if (lastSubcmd_ >= 0x9180 && lastSubcmd_ < 0x9400) {
            if (!cfgUpdate_) return true; // Real BQ76952 silently ignores DM writes outside CFGUPDATE!
            for (uint8_t i = 0; i < n; ++i) {
                dm_[(uint16_t)(lastSubcmd_ + i)] = writeStage_[i];
            }
            return true;
        }
        return true;
    }
    return true;
}

bool VirtualBq76952::i2cRead(uint8_t reg, uint8_t* data, size_t len) {
    if (inShipMode_) return false;
    if (i2cGlitchRemain_ > 0) { --i2cGlitchRemain_; return false; }

    auto putU1 = [&](uint8_t v)  { if (len >= 1) data[0] = v; };
    auto putU2 = [&](uint16_t v) { if (len >= 2) { data[0] = (uint8_t)(v & 0xFF); data[1] = (uint8_t)(v >> 8); } };
    auto putI2 = [&](int16_t v)  { putU2((uint16_t)v); };
    auto cToDk = [](double c) -> int16_t { return (int16_t)std::lround((c + 273.15) * 10.0); };

    if (reg >= bq::CMD_VOLTAGE_CELL_1 && reg <= bq::CMD_VOLTAGE_CELL_16 && ((reg - bq::CMD_VOLTAGE_CELL_1) % 2 == 0)) {
        int ch = (reg - bq::CMD_VOLTAGE_CELL_1) / 2; // 0..15
        int cellIdx = (ch < 12) ? ch : (ch == 15 ? 12 : -1); // 13S map (0x8FFF): VC13..15 = 0 mV!
        int16_t mv = (cellIdx >= 0) ? (int16_t)std::lround(cellV_[cellIdx] * 1000.0) : 0;
        putI2(mv);
        return true;
    }

    switch (reg) {
        case bq::CMD_SAFETY_STATUS_A: putU1(safetyA_); return true;
        case bq::CMD_SAFETY_STATUS_B: putU1(safetyB_); return true;
        case bq::CMD_SAFETY_STATUS_C: putU1(safetyC_); return true;
        case bq::CMD_FET_STATUS:      putU1(fetStatus_); return true;
        case bq::CMD_BATTERY_STATUS: {
            uint16_t bs = 0;
            if (cfgUpdate_) bs |= bq::BAT_STAT_CFGUPDATE;
            if (pendingShutdown1_) bs |= bq::BAT_STAT_SD_CMD;
            putU2(bs);
            return true;
        }
        case bq::CMD_VOLTAGE_STACK: putI2((int16_t)std::lround(stackVoltageV() * 100.0)); return true; // 10 mV/LSB
        case bq::CMD_VOLTAGE_PACK:  putI2((int16_t)std::lround(vPackBus_ * 100.0)); return true;
        case bq::CMD_VOLTAGE_LD:    putI2((int16_t)std::lround((chargerConn_ ? chargerV_ : 0.0) * 100.0)); return true;
        case bq::CMD_CURRENT_CC2:   putI2((int16_t)std::lround(iPackA_ * 100.0)); return true; // 10 mA/LSB (DA=0x06)
        case bq::CMD_TEMP_INT:      putI2(cToDk(tDieC_)); return true;
        case bq::CMD_TEMP_TS1:      putI2(cToDk(tCellC_[0])); return true;
        case bq::CMD_TEMP_TS3:      putI2(cToDk(tCellC_[1])); return true;
        case bq::CMD_TEMP_CFETOFF:  putI2(cToDk(tCellC_[2])); return true;
        case bq::CMD_TEMP_DFETOFF:  putI2(cToDk(tShuntC_)); return true;
        case bq::CMD_TEMP_DCHG:     putI2(cToDk(tFetC_)); return true;
        case bq::CMD_SUBCMD_LOWER:  putU2(lastSubcmd_); return true;
        case bq::CMD_SUBCMD_LENGTH: putU1((uint8_t)(ramLen_ + 4)); return true;
        case bq::CMD_SUBCMD_CHECKSUM: putU1(ramChk_); return true;
        case bq::CMD_SUBCMD_DATA_START:
            if (len <= 32) std::memcpy(data, ramBuf_, len);
            return true;
        default:
            std::memset(data, 0, len);
            return true;
    }
}

void VirtualBq76952::updateHardwareProtections(double dtMs) {
    uint8_t enA = readDmU1(bq::DM_PROT_ENABLED_A, 0x88);
    uint8_t enB = readDmU1(bq::DM_PROT_ENABLED_B, 0x00);
    uint8_t enC = readDmU1(bq::DM_PROT_ENABLED_C, 0x00);

    double covV     = readDmU1(bq::DM_COV_THRESHOLD, 84) * 0.0506;
    double covRecV  = covV - readDmU1(bq::DM_COV_RECOV_HYST, 2) * 0.0506;
    double cuvV     = readDmU1(bq::DM_CUV_THRESHOLD, 55) * 0.0506;
    double cuvRecV  = cuvV + readDmU1(bq::DM_CUV_RECOV_HYST, 5) * 0.0506;
    double shuntOhm = 7568.4e-6 / std::max(1.0, (double)readDmF4(bq::DM_CC_GAIN, 37.842f)); // ~200 uOhm
    double ocd1A    = (readDmU1(bq::DM_OCD1_THRESHOLD, 5) * 0.002) / shuntOhm;
    double ocd2A    = (readDmU1(bq::DM_OCD2_THRESHOLD, 6) * 0.002) / shuntOhm;
    double occA     = (readDmU1(bq::DM_OCC_THRESHOLD,  3) * 0.002) / shuntOhm;
    uint8_t scdIdx  = readDmU1(bq::DM_SCD_THRESHOLD, 1) & 0x0F;
    double scdA     = (bq::SCD_MV_TABLE[scdIdx] * 0.001) / shuntOhm;
    double otfC     = (double)(int8_t)readDmU1(bq::DM_OTF_THRESHOLD, 85);
    double otfRecC  = (double)(int8_t)readDmU1(bq::DM_OTF_RECOVERY, 75);

    double minV = 9.0, maxV = 0.0;
    for (double v : cellV_) { minV = std::min(minV, v); maxV = std::max(maxV, v); }

    // 1. SCD (ultra-fast ~45 us comparator) — check BOTH active iPackA_ and injected shortCircuitA_!
    double disA = (iPackA_ < 0.0) ? (-iPackA_) : 0.0;
    double chgA = (iPackA_ > 0.0) ? iPackA_ : 0.0;
    if ((enA & bq::SAF_A_SCD) && (disA >= scdA || (shortCircuitA_ >= scdA && (fetStatus_ & bq::FET_STAT_DSG)))) {
        safetyA_ |= bq::SAF_A_SCD;
        if (enC & bq::SAF_C_SCDL) safetyC_ |= bq::SAF_C_SCDL; // Latch OFF! (No LD auto-recovery!)
    }

    // 2. OCD1 / OCD2
    if ((enA & bq::SAF_A_OCD1) && disA >= ocd1A) {
        tOcd1Ms_ += dtMs;
        if (tOcd1Ms_ >= 100.0) {
            safetyA_ |= bq::SAF_A_OCD1;
            if (enC & bq::SAF_C_OCDL) safetyC_ |= bq::SAF_C_OCDL;
        }
    } else {
        tOcd1Ms_ = 0.0;
        if (!(safetyC_ & bq::SAF_C_OCDL)) safetyA_ &= (uint8_t)(~bq::SAF_A_OCD1);
    }
    if ((enA & bq::SAF_A_OCD2) && disA >= ocd2A) {
        tOcd2Ms_ += dtMs;
        if (tOcd2Ms_ >= 20.0) {
            safetyA_ |= bq::SAF_A_OCD2;
            if (enC & bq::SAF_C_OCDL) safetyC_ |= bq::SAF_C_OCDL;
        }
    } else {
        tOcd2Ms_ = 0.0;
        if (!(safetyC_ & bq::SAF_C_OCDL)) safetyA_ &= (uint8_t)(~bq::SAF_A_OCD2);
    }

    // 3. OCC
    if ((enA & bq::SAF_A_OCC) && chgA >= occA) {
        tOccMs_ += dtMs;
        if (tOccMs_ >= 50.0) safetyA_ |= bq::SAF_A_OCC;
    } else {
        tOccMs_ = 0.0;
        safetyA_ &= (uint8_t)(~bq::SAF_A_OCC);
    }

    // 4. COV / CUV
    if ((enA & bq::SAF_A_COV) && maxV >= covV) {
        tCovMs_ += dtMs;
        if (tCovMs_ >= 100.0) safetyA_ |= bq::SAF_A_COV;
    } else if (maxV <= covRecV) {
        tCovMs_ = 0.0;
        safetyA_ &= (uint8_t)(~bq::SAF_A_COV);
    }

    if ((enA & bq::SAF_A_CUV) && minV <= cuvV) {
        tCuvMs_ += dtMs;
        if (tCuvMs_ >= 100.0) safetyA_ |= bq::SAF_A_CUV;
    } else if (minV >= cuvRecV) {
        tCuvMs_ = 0.0;
        safetyA_ &= (uint8_t)(~bq::SAF_A_CUV);
    }

    // 5. OTF (MOSFET NTC RT1 on DCHG)
    if ((enB & bq::SAF_B_OTF) && tFetC_ >= otfC) {
        tOtfMs_ += dtMs;
        if (tOtfMs_ >= 50.0) safetyB_ |= bq::SAF_B_OTF;
    } else if (tFetC_ <= otfRecC) {
        tOtfMs_ = 0.0;
        safetyB_ &= (uint8_t)(~bq::SAF_B_OTF);
    }

    alertPinAsserted_ = (safetyA_ != 0) || (safetyB_ != 0) || (safetyC_ != 0);
}

void VirtualBq76952::updateFetsAndBus(double dtMs) {
    bool dsgBlockedByFault = (safetyA_ & (bq::SAF_A_CUV | bq::SAF_A_OCD1 | bq::SAF_A_OCD2 | bq::SAF_A_SCD)) ||
                             (safetyB_ & (bq::SAF_B_OTD | bq::SAF_B_OTF | bq::SAF_B_OTINT | bq::SAF_B_UTD)) ||
                             (safetyC_ & (bq::SAF_C_SCDL | bq::SAF_C_OCDL));
    bool chgBlockedByFault = (safetyA_ & (bq::SAF_A_COV | bq::SAF_A_OCC)) ||
                             (safetyB_ & (bq::SAF_B_OTC | bq::SAF_B_OTF | bq::SAF_B_OTINT | bq::SAF_B_UTC));

    bool wantChg = fetEn_ && !cfgUpdate_ && ((hostFetCtrl_ & bq::FET_CTRL_CHG_OFF) == 0) && !chgBlockedByFault;
    bool wantDsg = fetEn_ && !cfgUpdate_ && ((hostFetCtrl_ & bq::FET_CTRL_DSG_OFF) == 0) && !dsgBlockedByFault;
    bool autoPdsg = (readDmU1(bq::DM_FET_OPTIONS, 0x0D) & 0x10) != 0;
    double pdsgTimeoutMs = readDmU1(bq::DM_FET_PDSG_TIMEOUT, 15) * 10.0;
    double pdsgStopDv    = readDmU1(bq::DM_FET_PDSG_STOP_DV, 50) * 0.01;
    double vStack        = stackVoltageV();

    uint8_t st = 0;
    if (wantChg) st |= bq::FET_STAT_CHG;

    if (!wantDsg) {
        pdsgActive_ = false;
        dsgWasOff_  = true;
    } else if (autoPdsg && dsgWasOff_ && (vStack - vPackBus_ > pdsgStopDv)) {
        if (!pdsgActive_ && !pdsgTimedOut_) {
            pdsgActive_    = true;
            pdsgElapsedMs_ = 0.0;
        }
        if (pdsgActive_) {
            st |= bq::FET_STAT_PDSG;
            pdsgElapsedMs_ += dtMs;
            // Exact RC pre-discharge through R63 = 30 Ohm onto 1000 uF ESC bus cap!
            double dtS = dtMs * 1e-3;
            double tau = 30.0 * cEscBusF_; // 30 ms
            if (shortCircuitA_ > 10.0) {
                vPackBus_ = 0.0; // Dead short prevents pre-discharge from rising!
            } else {
                vPackBus_ = vStack - (vStack - vPackBus_) * std::exp(-dtS / tau);
            }
            if ((vStack - vPackBus_) <= pdsgStopDv) {
                pdsgActive_ = false;
                dsgWasOff_  = false;
                st &= (uint8_t)(~bq::FET_STAT_PDSG);
                st |= bq::FET_STAT_DSG;
            } else if (pdsgElapsedMs_ >= pdsgTimeoutMs) {
                pdsgActive_   = false;
                pdsgTimedOut_ = true;
                st &= (uint8_t)(~bq::FET_STAT_PDSG);
            }
        }
    } else if (!pdsgTimedOut_) {
        dsgWasOff_ = false;
        st |= bq::FET_STAT_DSG;
    }

    fetStatus_ = st;

    // Update PACK+ bus voltage & pack current
    if (fetStatus_ & bq::FET_STAT_DSG) {
        vPackBus_ = vStack;
        if (shortCircuitA_ > 0.0) {
            iPackA_ = -shortCircuitA_;
        } else if (chargerConn_ && (fetStatus_ & bq::FET_STAT_CHG) && chargerV_ > vStack) {
            iPackA_ = std::min(chargerMaxA_, (chargerV_ - vStack) / 0.20) - escLoadA_;
        } else {
            iPackA_ = -escLoadA_;
        }
    } else {
        // DSG OFF: bleed 1000 uF ESC bus cap if not pre-discharging
        if (!(fetStatus_ & bq::FET_STAT_PDSG)) {
            vPackBus_ *= std::exp(-(dtMs * 1e-3) / 0.05); // 50 ms ESC standby bleed
        }
        // Charger enters via D25 -> CHG+ -> CHG FETs -> BAT+ even with DSG OFF!
        if (chargerConn_ && (fetStatus_ & bq::FET_STAT_CHG) && chargerV_ > (vStack + 0.7)) {
            iPackA_ = std::min(chargerMaxA_, (chargerV_ - 0.7 - vStack) / 0.25);
        } else {
            iPackA_ = 0.0;
        }
    }
}

void VirtualBq76952::updateBalancing(double dtMs) {
    balActiveMask_ = 0;
    uint8_t cbalConf = readDmU1(bq::DM_CBAL_CONF, 0x00);
    if (cbalConf == 0) return;
    int8_t maxIntT   = (int8_t)readDmU1(bq::DM_CBAL_MAX_INT_TEMP, 75);
    if (tDieC_ >= (double)maxIntT) return;

    uint8_t maxCells = readDmU1(bq::DM_CBAL_MAX_CELLS, 3);
    double minCellV  = readDmU2(bq::DM_CBAL_CHG_MIN_CELL_V, 3850) * 1e-3;
    double startDv   = readDmU1(bq::DM_CBAL_CHG_MIN_DELTA, 20) * 1e-3;
    double minV = 9.0;
    for (double v : cellV_) minV = std::min(minV, v);

    // Pick up to maxCells non-adjacent highest cells above minCellV and minV + startDv
    std::array<int, 13> order = {0,1,2,3,4,5,6,7,8,9,10,11,12};
    std::sort(order.begin(), order.end(), [&](int a, int b) { return cellV_[a] > cellV_[b]; });

    uint8_t active = 0;
    bool picked[13] = {};
    for (int idx : order) {
        if (active >= maxCells) break;
        if (cellV_[idx] < minCellV || (cellV_[idx] - minV) < startDv) break;
        if ((idx > 0 && picked[idx - 1]) || (idx < 12 && picked[idx + 1])) continue; // No adjacent balancing
        picked[idx] = true;
        ++active;
        balActiveMask_ |= (uint16_t)(1u << bq::SORA_CELL_CHANNELS[idx]);
        // Internal balancing bleed current: V / (20 + 20 + 25 Ohm) ~ 62 mA
        double iBalA = cellV_[idx] / 65.0;
        double dAh   = iBalA * (dtMs / 3600000.0);
        cellSoc_[idx] = std::max(0.0, cellSoc_[idx] - dAh / packCapAh_);
    }
}

void VirtualBq76952::step(double dtMs) {
    if (inShipMode_) {
        vPackBus_ *= std::exp(-(dtMs * 1e-3) / 0.05);
        iPackA_ = 0.0;
        return;
    }

    if (pendingShutdown1_) {
        shutdownTimerMs_ += dtMs;
        if (shutdownTimerMs_ >= 4000.0) pendingShutdown1_ = false;
    }

    // 1. Integrate cell SoC & compute terminal voltages with R_int = 10 mOhm/cell
    double dAh = iPackA_ * (dtMs / 3600000.0);
    for (int i = 0; i < 13; ++i) {
        cellSoc_[i] = std::max(0.0, std::min(1.15, cellSoc_[i] + dAh / packCapAh_));
        if (cellOverrideV_[i] > 0.0) {
            cellV_[i] = cellOverrideV_[i];
        } else {
            cellV_[i] = socToOcv(cellSoc_[i]) + iPackA_ * 0.010;
        }
    }

    // 2. Thermal RC evolution (IPT015N10N5 1.5 mOhm, R45 200 uOhm, thermal pad tau)
    double pFet   = iPackA_ * iPackA_ * 0.0015;
    double pShunt = iPackA_ * iPackA_ * 0.0002;
    double dtS    = dtMs * 1e-3;
    if (fetTempOverrideC_ > -100.0) {
        tFetC_ = fetTempOverrideC_;
    } else {
        double tFetTarget = ambientC_ + pFet * 10.0;
        tFetC_ += (tFetTarget - tFetC_) * (dtS / 15.0);
    }
    tShuntC_ += ((ambientC_ + pShunt * 12.0) - tShuntC_) * (dtS / 15.0);
    int balCnt = __builtin_popcount((unsigned)balActiveMask_);
    tDieC_   += ((ambientC_ + 3.0 + balCnt * 4.5) - tDieC_) * (dtS / 10.0);

    // 3. Hardware protections -> FETs & Bus -> Balancing
    updateHardwareProtections(dtMs);
    updateFetsAndBus(dtMs);
    // Re-check protections immediately if short circuit just flowed through newly closed DSG!
    if (shortCircuitA_ > 0.0 && (fetStatus_ & bq::FET_STAT_DSG)) {
        updateHardwareProtections(dtMs);
        updateFetsAndBus(dtMs);
    }
    updateBalancing(dtMs);
}

} // namespace sim
} // namespace sora
