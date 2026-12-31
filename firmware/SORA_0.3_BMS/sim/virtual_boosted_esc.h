#pragma once
/*
 * LEVEL 3 SIL — Virtual Boosted Mini X ESC (v2.3.3) over Virtual 250 kbps CAN Bus
 * Strictly verifies:
 *   - Power-up only when PACK+ rail > 40 V
 *   - Exact XRB v2.5.1 boot sequence & STRICT 0x25415 -> 0x05415 -> 0x15415 identity order
 *   - 60 ms watchdog on 0x33448 (current limits) + 0x23417/0x13417 (power limits)
 *   - Enforces battery CAN discharge/regen limits on simulated riding throttle
 *   - Responds to 5-click remote pairing (0x3B41A 00 0D 04 -> 0x3B31A 00 15 04)
 *   - Sends 100 ms heartbeat 0x3434B and optional Remote Power-Off (0x3434B D0=0x02)
 */

#include "../src/sora_hal.h"
#include <cstdint>
#include <deque>

namespace sora {
namespace sim {

class VirtualBoostedEsc {
public:
    void reset();
    void setEnabled(bool attached) { attached_ = attached; if (!attached) powered_ = false; }
    void setThrottleRequestA(double dischargePosRegenNegA) { reqCurrentA_ = dischargePosRegenNegA; }
    void commandRemoteShutdown() { sendRemoteOff_ = true; }

    // Called each tick (dtMs) with current PACK+ voltage; returns actual load current (+dis / -chg)
    double step(uint32_t nowMs, double packBusV,
                std::deque<CanFrame>& btyToEsc,
                std::deque<CanFrame>& escToBty);

    bool     isPowered() const { return powered_; }
    bool     isXrbRegistered() const { return registered_; }
    bool     isPairingMode() const { return pairingActive_; }
    bool     isThrottleAllowed() const { return throttleAllowed_; }
    bool     sawChargerFlag() const { return lastChargerFlag_; }
    bool     sawChargingEvent() const { return sawChgEvent05_; }
    uint32_t maxDisMaRx() const { return rxMaxDisMa_; }
    uint32_t maxRegMaRx() const { return rxMaxRegMa_; }
    uint32_t maxDisMwRx() const { return rxMaxDisMw_; }
    uint32_t throttleCutouts() const { return throttleCutouts_; }
    uint8_t  lastSocRx() const { return lastSoc_; }

private:
    void sendEscFrame(std::deque<CanFrame>& escToBty, uint32_t header20, uint8_t dlc, const uint8_t* data);
    void processFrame(uint32_t nowMs, const CanFrame& f, std::deque<CanFrame>& escToBty);

    bool     attached_         = true;
    bool     powered_          = false;
    bool     registered_       = false;
    bool     idRequested_      = false;
    uint8_t  idSeqStage_       = 0;      // Must strictly progress 0 -> 1 (25415) -> 2 (05415) -> 3 (15415)!
    bool     pairingActive_    = false;
    bool     sendRemoteOff_    = false;
    uint8_t  counter_          = 0;

    double   reqCurrentA_      = 0.0;
    bool     throttleAllowed_  = false;
    uint32_t throttleCutouts_  = 0;
    uint32_t rxMaxDisMa_       = 0;
    uint32_t rxMaxRegMa_       = 0;
    uint32_t rxMaxDisMw_       = 0;
    uint32_t lastLimitsRxMs_   = 0;
    uint32_t lastPowerRxMs_    = 0;
    uint32_t lastHbTxMs_       = 0;
    uint32_t bootMs_           = 0;
    bool     sawBootVer_       = false;
    bool     sawBootSn_        = false;
    bool     sawBootId_        = false;
    bool     lastChargerFlag_  = false;
    bool     sawChgEvent05_    = false;
    uint8_t  lastSoc_          = 0;
};

} // namespace sim
} // namespace sora
