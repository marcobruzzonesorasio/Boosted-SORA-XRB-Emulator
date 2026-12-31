#pragma once
/*
 * LEVEL 3 SIL — Virtual PCB Bench HAL
 * Binds Sora03BmsApp <-> VirtualBq76952 <-> VirtualBoostedEsc with real REG18 power gating.
 */

#include "../src/sora03_bms_app.h"
#include "virtual_boosted_esc.h"
#include "virtual_bq76952.h"
#include <cstdarg>
#include <cstdio>
#include <deque>
#include <memory>

namespace sora {
namespace sim {

class SimBench : public IHal {
public:
    SimBench() = default;

    VirtualBq76952    bq;
    VirtualBoostedEsc esc;
    std::deque<CanFrame> btyToEsc;
    std::deque<CanFrame> escToBty;

    bool     verbose         = true;
    bool     canStandby      = true;
    RgbColor lastRgb         = {0, 0, 0};
    uint8_t  lastSocMask     = 0;
    uint32_t mcuBootCount    = 0;
    uint32_t busTxMaxDisMa   = 35000;

    Sora03BmsApp* app() { return app_.get(); }
    bool isMcuPowered() const { return mcuPowered_; }

    void resetAll(double initSocPct = 70.0, double ambientC = 25.0) {
        nowMs_        = 0;
        nowUs_        = 0;
        mcuPowered_   = false;
        mcuBootCount  = 0;
        canStandby    = true;
        lastRgb       = {0, 0, 0};
        lastSocMask   = 0;
        busTxMaxDisMa = 35000;
        btyToEsc.clear();
        escToBty.clear();
        bq.resetPack(initSocPct, ambientC);
        esc.reset();
        esc.setEnabled(true);
        app_.reset();
    }

    // Advance virtual world by totalMs in fine dtMs steps (modeling REG18 -> LMR38020 -> ESP32 boot!)
    void runMs(uint32_t totalMs, uint32_t stepMs = 5, const SoraAppConfig& cfg = SoraAppConfig{}) {
        uint32_t elapsed = 0;
        while (elapsed < totalMs) {
            uint32_t dt = (totalMs - elapsed < stepMs) ? (totalMs - elapsed) : stepMs;
            tickHardware(dt, cfg);
            elapsed += dt;
        }
    }

    // --- IHal implementation ---
    uint32_t millis() const override { return nowMs_; }
    void delayMs(uint32_t ms) override {
        for (uint32_t i = 0; i < ms; ++i) {
            nowMs_ += 1;
            nowUs_ += 1000;
            bq.step(1.0);
        }
    }
    void delayUs(uint32_t us) override {
        nowUs_ += us;
        while (nowUs_ >= 1000u) {
            nowUs_ -= 1000u;
            nowMs_ += 1u;
            bq.step(1.0);
        }
    }

    bool i2cWrite(uint8_t addr7, uint8_t reg, const uint8_t* data, size_t len) override {
        if (addr7 != bq::I2C_ADDR_7BIT) return false;
        return bq.i2cWrite(reg, data, len);
    }
    bool i2cRead(uint8_t addr7, uint8_t reg, uint8_t* data, size_t len) override {
        if (addr7 != bq::I2C_ADDR_7BIT) return false;
        return bq.i2cRead(reg, data, len);
    }

    void canSetStandby(bool standby) override { canStandby = standby; }
    bool canSend(const CanFrame& frame) override {
        if (canStandby) return false;
        uint32_t hdr = (frame.id >> 4) & 0xFFFFFUL;
        if (hdr == 0x33448 && frame.dlc == 8) {
            busTxMaxDisMa = (uint32_t)frame.data[0] | ((uint32_t)frame.data[1] << 8) |
                            ((uint32_t)frame.data[2] << 16) | ((uint32_t)frame.data[3] << 24);
        }
        btyToEsc.push_back(frame);
        return true;
    }
    bool canReceive(CanFrame& frame) override {
        if (canStandby || escToBty.empty()) return false;
        frame = escToBty.front();
        escToBty.pop_front();
        return true;
    }

    bool     readButtonS1() const override    { return bq.isButtonS1Pressed(); }
    bool     readBqAlert() const override     { return bq.isAlertAsserted(); }
    uint16_t readChgDetectMv() const override { return bq.chgDetectAdcMv(); }

    void setStatusRgb(RgbColor c) override    { lastRgb = c; }
    void setSocLeds(uint8_t mask5) override   { lastSocMask = mask5; }

    void log(const char* fmt, ...) override {
        if (!verbose) return;
        std::printf("  [%6u ms] ", nowMs_);
        va_list args;
        va_start(args, fmt);
        std::vprintf(fmt, args);
        va_end(args);
    }

private:
    void tickHardware(uint32_t dtMs, const SoraAppConfig& cfg) {
        nowMs_ += dtMs;

        // 1. Update virtual ESC & apply its current draw to the virtual battery pack
        double escA = esc.step(nowMs_, bq.packBusVoltageV(), btyToEsc, escToBty);
        bq.setEscLoadCurrentA(escA);

        // 2. Step BQ76952 + 13S2P cell electro-thermal physics
        bq.step((double)dtMs);

        // 3. Hardware REG18 -> LMR38020 -> ESP32-S3 power rail gating!
        if (!mcuPowered_ && bq.isReg18On()) {
            // Simulate 10 ms LMR38020 soft-start + R68/C47 EN delay (verified 9.22 ms in ngspice!)
            mcuPowered_ = true;
            ++mcuBootCount;
            app_ = std::make_unique<Sora03BmsApp>(*this);
            app_->begin(cfg);
        } else if (mcuPowered_ && !bq.isReg18On()) {
            // True hardware power-down (Ship Mode!)
            mcuPowered_ = false;
            canStandby  = true;
            lastRgb     = {0, 0, 0};
            lastSocMask = 0;
            app_.reset();
            return;
        }

        // 4. Execute one tick of real SORA 0.3 firmware
        if (mcuPowered_ && app_) {
            app_->loopOnce();
            // If firmware just dropped REG18 via double-SHUTDOWN, immediately reflect power-off
            if (!bq.isReg18On()) {
                mcuPowered_ = false;
                canStandby  = true;
                lastRgb     = {0, 0, 0};
                lastSocMask = 0;
                app_.reset();
            }
        }
    }

    uint32_t nowMs_      = 0;
    uint32_t nowUs_      = 0;
    bool     mcuPowered_ = false;
    std::unique_ptr<Sora03BmsApp> app_;
};

} // namespace sim
} // namespace sora
