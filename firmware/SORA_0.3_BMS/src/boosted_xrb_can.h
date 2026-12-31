#pragma once
/*
 * BOOSTED SORA 0.3 (rev 0.3.5) — Boosted XRB v2.5.1 CAN Protocol Engine
 * Preserves 100% of road-tested SORA 0.2 v0.6.4 compatibility on Mini X (ESC v2.3.3)
 * and adds SORA 0.3 hardware-backed charging flags, remote shutdown, and button events.
 */

#include "sora_hal.h"
#include <cstdint>

namespace sora {

struct CanBmsSnapshot {
    uint32_t packVoltageMv       = 48000;
    uint16_t lowestCellMv        = 3690;
    uint16_t highestCellMv       = 3700;
    int32_t  currentMa           = 0;     // + charging, - discharging
    int32_t  avgCurrentMa        = 0;
    int16_t  tempMinCentiC       = 2500;
    int16_t  tempMaxCentiC       = 2500;
    uint8_t  socPercent          = 50;
    bool     chargerConnected    = false;
    bool     chargingActive      = false;
    bool     faultActive         = false;
    bool     shuttingDown        = false;
    uint8_t  shutdownReason      = 0x00;  // 0x00=ON, 0x02=ESC cmd, 0x03=chg disc, 0x05=btn hold
    uint32_t maxDischargeMa      = 35000; // 35.0 A XRB nominal (0 while charging or faulted!)
    uint32_t maxDischargeMw      = 1350000;
    uint32_t maxRegenMa          = 20000; // 20.0 A normal, 7.5 A when SoC >= 98%
};

class BoostedXrbCan {
public:
    explicit BoostedXrbCan(IHal& hal) : hal_(hal) {}

    void reset();
    void pollRx(uint32_t nowMs);
    void tickTx(uint32_t nowMs, const CanBmsSnapshot& snap);

    void sendBootAnnouncement();
    void sendExtendedIdentity();
    void sendButtonEvent(uint8_t eventCode); // 0x0D=5-click pairing, 0x05=charging, 0x06=shutting down

    bool     isEscRegistered() const { return escRegistered_; }
    bool     isEscPresent(uint32_t nowMs) const { return escSeen_ && (nowMs - lastEscRxMs_ < 2500u); }
    bool     isPairingActive() const { return currentEscMode_ == 0x15; }
    uint8_t  escMode() const { return currentEscMode_; }
    bool     consumeRemoteShutdownRequest();
    uint32_t txCount() const { return txCount_; }
    uint32_t rxCount() const { return rxCount_; }

private:
    bool sendBoostedFrame(uint32_t header20, uint8_t dlc, const uint8_t* payload);
    void decodeFrame(uint32_t nowMs, const CanFrame& f);

    IHal&    hal_;
    uint8_t  rollingCounter_     = 0;
    bool     escRegistered_      = false;
    bool     escSeen_            = false;
    bool     remoteShutdownReq_  = false;
    uint8_t  currentEscMode_     = 0xFF;
    uint32_t lastEscRxMs_        = 0;
    uint32_t lastRegMs_          = 0;
    uint32_t last20ms_           = 0;
    uint32_t last25msBoot_       = 0;
    uint32_t last100ms_          = 0;
    uint32_t last250ms_          = 0;
    uint32_t last1000ms_         = 0;
    uint32_t last2000ms_         = 0;
    bool     timersInit_         = false;
    uint32_t txCount_            = 0;
    uint32_t rxCount_            = 0;
};

} // namespace sora
