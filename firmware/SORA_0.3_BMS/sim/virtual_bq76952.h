#pragma once
/*
 * LEVEL 3 SIL — Register & Physics-Accurate Virtual TI BQ76952 + 13S2P Pack Emulator
 * Models:
 *   - Exact I2C slave (0x08), CFGUPDATE lock, RAM checksum validation, double-0x0010 SHUTDOWN
 *   - 13S2P cell bank (per-cell SoC, OCV, R_int, active internal balancing bleed ~65 mA)
 *   - Auto-PDSG RC charging of 1000 uF ESC bus cap via R63=30 Ohm + Q12
 *   - Hardware safety comparators (COV/CUV/OCC/OCD1/OCD2/SCD/OTC/OTD/OTF/OTINT) & SCDL/OCDL latches
 *   - REG18 power rail -> LMR38020 -> ESP32-S3 power gating (true Ship Mode wake via S1 or Charger LD!)
 */

#include "../src/bq76952_regs.h"
#include <array>
#include <cstddef>
#include <cstdint>
#include <map>

namespace sora {
namespace sim {

class VirtualBq76952 {
public:
    VirtualBq76952();

    void resetPack(double initSocPct = 70.0, double ambientC = 25.0);
    void setCellSocOffset(int cellIdx0to12, double deltaSocPct);
    void injectCellVoltageOverride(int cellIdx0to12, double voltsOrNegToClear);
    void injectFetTempOverride(double degCOrNegToClear);
    void injectShortCircuit(double amps); // >0 injects shorted PACK+ current
    void clearShortCircuit();
    void injectI2cGlitches(int count);

    // Physical external connections
    void setButtonS1(bool pressed);
    void setCharger(bool connected, double voltageV = 54.4, double maxCurrentA = 2.2);
    void setEscLoadCurrentA(double dischargePosRegenNegA); // + = discharge, - = regen

    // Advance physics by dtMs (call at 1..5 ms steps)
    void step(double dtMs);

    // True I2C slave callbacks (called by SimHal)
    bool i2cWrite(uint8_t reg, const uint8_t* data, size_t len);
    bool i2cRead(uint8_t reg, uint8_t* data, size_t len);

    // Physical pins observable by virtual PCB (LMR38020, ESP32-S3, ESC)
    bool     isReg18On() const { return !inShipMode_; }
    bool     isInShipMode() const { return inShipMode_; }
    bool     isAlertAsserted() const { return alertPinAsserted_; }
    bool     isButtonS1Pressed() const { return btnS1_; }
    uint16_t chgDetectAdcMv() const;
    double   packBusVoltageV() const { return vPackBus_; }
    double   stackVoltageV() const;
    double   packCurrentA() const { return iPackA_; } // + = charging, - = discharging
    double   fetTempC() const { return tFetC_; }
    double   cellVoltageV(int i) const { return cellV_[i]; }
    uint8_t  fetStatus() const { return fetStatus_; }
    uint16_t balancingMask() const { return balActiveMask_; }
    bool     hasWrittenDm(uint16_t addr) const { return dm_.count(addr) > 0; }
    uint8_t  readDmU1(uint16_t addr, uint8_t def = 0) const;
    uint16_t readDmU2(uint16_t addr, uint16_t def = 0) const;
    float    readDmF4(uint16_t addr, float def = 0.0f) const;

private:
    static double socToOcv(double soc01);
    void executeSubcommand(uint16_t subcmd);
    void updateHardwareProtections(double dtMs);
    void updateFetsAndBus(double dtMs);
    void updateBalancing(double dtMs);

    // Power & Ship Mode state
    bool     inShipMode_         = true;
    bool     pendingShutdown1_   = false;
    double   shutdownTimerMs_    = 0.0;
    bool     btnS1_              = false;
    bool     chargerConn_        = false;
    double   chargerV_           = 54.4;
    double   chargerMaxA_        = 2.2;
    double   escLoadA_           = 0.0;   // + discharge, - regen
    double   shortCircuitA_      = 0.0;
    int      i2cGlitchRemain_    = 0;

    // 13S2P Cell physics
    std::array<double, 13> cellSoc_      = {};
    std::array<double, 13> cellV_        = {};
    std::array<double, 13> cellOverrideV_= {};
    double   packCapAh_          = 5.2;
    double   ambientC_           = 25.0;
    double   tCellC_[3]          = {25.0, 25.0, 25.0};
    double   tFetC_              = 25.0;
    double   tShuntC_            = 25.0;
    double   tDieC_              = 25.0;
    double   fetTempOverrideC_   = -999.0;

    // Electrical rails
    double   vPackBus_           = 0.0;   // PACK+ node (1000 uF ESC bus cap)
    double   cEscBusF_           = 1000e-6;
    double   iPackA_             = 0.0;   // + charging, - discharging

    // BQ76952 internal registers & state
    bool     cfgUpdate_          = false;
    bool     fetEn_              = false;
    uint8_t  hostFetCtrl_        = 0x0F;  // All OFF initially (1 = FORCE OFF)
    uint8_t  fetStatus_          = 0x00;
    bool     pdsgActive_         = false;
    double   pdsgElapsedMs_      = 0.0;
    bool     pdsgTimedOut_       = false;
    bool     dsgWasOff_          = true;

    uint8_t  safetyA_            = 0;
    uint8_t  safetyB_            = 0;
    uint8_t  safetyC_            = 0;
    bool     alertPinAsserted_   = false;
    uint16_t balActiveMask_      = 0;

    // Protection debounce timers (ms)
    double   tCovMs_             = 0.0;
    double   tCuvMs_             = 0.0;
    double   tOcd1Ms_            = 0.0;
    double   tOcd2Ms_            = 0.0;
    double   tOccMs_             = 0.0;
    double   tOtfMs_             = 0.0;

    // Subcommand / Data Memory RAM interface
    uint16_t lastSubcmd_         = 0;
    uint8_t  ramBuf_[32]         = {};
    uint8_t  ramLen_             = 0;
    uint8_t  ramChk_             = 0;
    uint8_t  writeStage_[32]     = {};
    std::map<uint16_t, uint8_t> dm_;
};

} // namespace sim
} // namespace sora
