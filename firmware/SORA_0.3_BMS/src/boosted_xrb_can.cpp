#include "boosted_xrb_can.h"
#include <cstring>

namespace sora {

// 6-byte serial "ITSORA" + XRB HW suffix {0x01, 0x41}
static constexpr uint8_t XRB_SERIAL_6B[6] = { 0x49, 0x54, 0x53, 0x4F, 0x52, 0x41 };

void BoostedXrbCan::reset() {
    rollingCounter_    = 0;
    escRegistered_     = false;
    escSeen_           = false;
    remoteShutdownReq_ = false;
    currentEscMode_    = 0xFF;
    lastEscRxMs_       = 0;
    lastRegMs_         = 0;
    timersInit_        = false;
    txCount_           = 0;
    rxCount_           = 0;
}

bool BoostedXrbCan::sendBoostedFrame(uint32_t header20, uint8_t dlc, const uint8_t* payload) {
    CanFrame f;
    f.extended = true;
    f.id       = 0x10000000UL | ((header20 & 0xFFFFFUL) << 4) | (rollingCounter_ & 0x0Fu);
    f.dlc      = (dlc > 8) ? 8 : dlc;
    if (payload && f.dlc > 0) std::memcpy(f.data, payload, f.dlc);
    rollingCounter_ = (uint8_t)((rollingCounter_ + 1) & 0x0Fu);
    bool ok = hal_.canSend(f);
    if (ok) ++txCount_;
    return ok;
}

void BoostedXrbCan::sendBootAnnouncement() {
    const uint8_t btyVer[8]    = { 0x02, 0x05, 0x01, 0x39, 0x30, 0x38, 0x34, 0x30 }; // v2.5.1 "90840"
    const uint8_t btySn[8]     = { XRB_SERIAL_6B[0], XRB_SERIAL_6B[1], XRB_SERIAL_6B[2],
                                   XRB_SERIAL_6B[3], XRB_SERIAL_6B[4], XRB_SERIAL_6B[5], 0x01, 0x41 };
    const uint8_t xrbPing[8]   = { 0x00, 0x00, 0xA2, 0x0F, 0x00, 0x00, 0x00, 0x00 };
    const uint8_t xrbId[8]     = { 0x81, 0x10, 0xC4, 0x09, 0x0D, 0x00, 0x00, 0x00 }; // 0x0D = 13S XRB
    const uint8_t xrbRegReq[7] = { 0x00, 0x7D, 0x00, 0x64, 0x00, 0x64, 0x00 };
    const uint8_t xrbReady[2]  = { 0x01, 0x0A };

    sendBoostedFrame(0x33440, 8, btyVer);
    sendBoostedFrame(0x33441, 8, btySn);
    sendBoostedFrame(0x33442, 8, xrbPing);
    sendBoostedFrame(0x33443, 8, xrbId);
    sendBoostedFrame(0x33417, 7, xrbRegReq);
    sendBoostedFrame(0x33417, 2, xrbReady);
}

void BoostedXrbCan::sendExtendedIdentity() {
    // STRICT required order: 0x25415 (8B) -> 0x05415 (8B) -> 0x15415 (3B) spaced ~2 ms apart
    const uint8_t snReg[8]  = { 0x00, 0x00, XRB_SERIAL_6B[0], XRB_SERIAL_6B[1], XRB_SERIAL_6B[2],
                                XRB_SERIAL_6B[3], XRB_SERIAL_6B[4], XRB_SERIAL_6B[5] };
    const uint8_t verReg[8] = { 0x01, 0x41, 0x02, 0x05, 0x01, 0x00, 0xA2, 0x0F };
    const uint8_t rel[3]    = { 0x00, 0x00, 0x02 };

    sendBoostedFrame(0x25415, 8, snReg);
    hal_.delayMs(2);
    sendBoostedFrame(0x05415, 8, verReg);
    hal_.delayMs(2);
    sendBoostedFrame(0x15415, 3, rel);
}

void BoostedXrbCan::sendButtonEvent(uint8_t eventCode) {
    const uint8_t ev[3] = { 0x00, eventCode, 0x04 };
    sendBoostedFrame(0x3B41A, 3, ev);
}

bool BoostedXrbCan::consumeRemoteShutdownRequest() {
    bool v = remoteShutdownReq_;
    remoteShutdownReq_ = false;
    return v;
}

void BoostedXrbCan::decodeFrame(uint32_t nowMs, const CanFrame& f) {
    uint32_t header = (f.id >> 4) & 0xFFFFFUL;
    switch (header) {
        case 0x34344: // ESC boot announcement
            escSeen_     = true;
            lastEscRxMs_ = nowMs;
            if (!escRegistered_ || (nowMs - lastRegMs_ > 1500u)) {
                escRegistered_ = false;
                sendBootAnnouncement();
            }
            break;

        case 0x34316: // ESC handshake control
            escSeen_     = true;
            lastEscRxMs_ = nowMs;
            if (f.dlc >= 3 && f.data[0] == 0x01 && f.data[1] == 0x0C) {
                hal_.log("[CAN] ESC requested extended identity (01 0C 00) -> sending 25415->05415->15415\n");
                sendExtendedIdentity();
            } else if (f.dlc >= 3 && f.data[0] == 0x02 && f.data[1] == 0x06) {
                hal_.log("[CAN] ESC accepted XRB v2.5.1 registration (02 06 00)!\n");
                escRegistered_ = true;
                lastRegMs_     = nowMs;
            }
            break;

        case 0x3434B: // ESC 100 ms heartbeat & remote power-off command
            escSeen_     = true;
            lastEscRxMs_ = nowMs;
            if (f.dlc >= 1 && f.data[0] == 0x02) {
                hal_.log("[CAN] ESC requested REMOTE POWER-OFF (0x3434B D0=0x02)!\n");
                remoteShutdownReq_ = true;
            }
            break;

        case 0x3B31A: // ESC ride / pairing mode
            escSeen_     = true;
            lastEscRxMs_ = nowMs;
            if (f.dlc >= 2 && f.data[1] != currentEscMode_) {
                currentEscMode_ = f.data[1];
                hal_.log("[CAN] ESC mode -> 0x%02X%s\n", currentEscMode_,
                         currentEscMode_ == 0x15 ? " (PAIRING ACTIVE!)" : "");
            }
            break;

        default:
            break;
    }
}

void BoostedXrbCan::pollRx(uint32_t nowMs) {
    CanFrame f;
    while (hal_.canReceive(f)) {
        ++rxCount_;
        decodeFrame(nowMs, f);
    }
}

void BoostedXrbCan::tickTx(uint32_t nowMs, const CanBmsSnapshot& s) {
    if (!timersInit_) {
        timersInit_   = true;
        last20ms_     = nowMs - 20u;
        last25msBoot_ = nowMs - 25u;
        last100ms_    = nowMs - 100u;
        last250ms_    = nowMs - 250u;
        last1000ms_   = nowMs - 1000u;
        last2000ms_   = nowMs - 2000u;
    }

    // 0. 25 ms boot burst until ESC confirms 02 06 00
    if (!escRegistered_ && (nowMs - last25msBoot_ >= 25u)) {
        last25msBoot_ = nowMs;
        sendBootAnnouncement();
    }

    // 1. 20 ms (50 Hz): Current Limits (0x33448), Power Limits (0x23417 + 0x13417), Voltages (0x33445)
    if (nowMs - last20ms_ >= 20u) {
        last20ms_ = nowMs;

        uint32_t maxDisMa = (s.faultActive || s.chargerConnected || s.shuttingDown) ? 0u : s.maxDischargeMa;
        uint32_t maxRegMa = (s.faultActive || s.chargerConnected || s.shuttingDown) ? 0u
                            : ((s.socPercent >= 98) ? 7500u : s.maxRegenMa);
        uint32_t maxDisMw = (maxDisMa == 0u) ? 0u : s.maxDischargeMw;
        uint32_t maxRegMw = (uint32_t)(((uint64_t)maxRegMa * s.packVoltageMv) / 1000ULL);
        if (maxRegMw > 0x00FFFFFFUL) maxRegMw = 0x00FFFFFFUL;

        uint8_t p48[8] = {
            (uint8_t)(maxDisMa & 0xFF), (uint8_t)((maxDisMa >> 8) & 0xFF),
            (uint8_t)((maxDisMa >> 16) & 0xFF), (uint8_t)((maxDisMa >> 24) & 0xFF),
            (uint8_t)(maxRegMa & 0xFF), (uint8_t)((maxRegMa >> 8) & 0xFF),
            (uint8_t)((maxRegMa >> 16) & 0xFF), (uint8_t)((maxRegMa >> 24) & 0xFF)
        };
        sendBoostedFrame(0x33448, 8, p48);

        uint8_t p23417[8] = {
            0x02,
            (uint8_t)(maxDisMw & 0xFF), (uint8_t)((maxDisMw >> 8) & 0xFF),
            (uint8_t)((maxDisMw >> 16) & 0xFF), (uint8_t)((maxDisMw >> 24) & 0xFF),
            (uint8_t)(maxRegMw & 0xFF), (uint8_t)((maxRegMw >> 8) & 0xFF),
            (uint8_t)((maxRegMw >> 16) & 0xFF)
        };
        sendBoostedFrame(0x23417, 8, p23417);

        uint8_t p13417[1] = { (uint8_t)((maxRegMw >> 24) & 0xFF) };
        sendBoostedFrame(0x13417, 1, p13417);

        uint32_t pk = s.packVoltageMv;
        uint8_t p45[8] = {
            (uint8_t)(s.lowestCellMv & 0xFF), (uint8_t)((s.lowestCellMv >> 8) & 0xFF),
            (uint8_t)(s.highestCellMv & 0xFF), (uint8_t)((s.highestCellMv >> 8) & 0xFF),
            (uint8_t)(pk & 0xFF), (uint8_t)((pk >> 8) & 0xFF),
            (uint8_t)((pk >> 16) & 0xFF), (uint8_t)((pk >> 24) & 0xFF)
        };
        sendBoostedFrame(0x33445, 8, p45);
    }

    // 2. 100 ms: Heartbeat / charger flag / shutdown reason (0x3344A)
    if (nowMs - last100ms_ >= 100u) {
        last100ms_ = nowMs;
        int16_t negMs = (int16_t)(-(int32_t)(nowMs & 0xFFFFu));
        uint8_t p4A[8] = {
            (uint8_t)(s.chargerConnected ? 0x01 : 0x00),
            0x00,
            (uint8_t)(negMs & 0xFF), (uint8_t)((negMs >> 8) & 0xFF),
            s.shutdownReason,
            0x00,
            (uint8_t)(nowMs & 0xFF),
            0x00
        };
        sendBoostedFrame(0x3344A, 8, p4A);
    }

    // 3. 250 ms: Ping (0x33442), Current (0x33447), SoC & State (0x33449)
    if (nowMs - last250ms_ >= 250u) {
        last250ms_ = nowMs;
        const uint8_t xrbPing[8] = { 0x00, 0x00, 0xA2, 0x0F, 0x00, 0x00, 0x00, 0x00 };
        sendBoostedFrame(0x33442, 8, xrbPing);

        uint8_t p47[8] = {
            (uint8_t)(s.avgCurrentMa & 0xFF), (uint8_t)((s.avgCurrentMa >> 8) & 0xFF),
            (uint8_t)((s.avgCurrentMa >> 16) & 0xFF), (uint8_t)((s.avgCurrentMa >> 24) & 0xFF),
            (uint8_t)(s.currentMa & 0xFF), (uint8_t)((s.currentMa >> 8) & 0xFF),
            (uint8_t)((s.currentMa >> 16) & 0xFF), (uint8_t)((s.currentMa >> 24) & 0xFF)
        };
        sendBoostedFrame(0x33447, 8, p47);

        uint16_t fullCap = 4002; // 0x0FA2
        uint16_t remCap  = (uint16_t)(((uint32_t)s.socPercent * fullCap) / 100u);
        uint8_t  state   = s.faultActive ? 0x06 : (s.chargingActive ? 0x03 : 0x05);
        uint8_t p49[8] = {
            (uint8_t)(remCap & 0xFF), (uint8_t)((remCap >> 8) & 0xFF),
            (uint8_t)(fullCap & 0xFF), (uint8_t)((fullCap >> 8) & 0xFF),
            s.socPercent, 0x00, state, 0x00
        };
        sendBoostedFrame(0x33449, 8, p49);
    }

    // 4. 1000 ms: RTC Timestamp (0x3344E)
    if (nowMs - last1000ms_ >= 1000u) {
        last1000ms_ = nowMs;
        uint8_t p4E[8] = {
            (uint8_t)((nowMs / 1000u) % 60u),
            (uint8_t)((nowMs / 60000u) % 60u),
            (uint8_t)((nowMs / 3600000u) % 24u),
            0x1F, 0x04, 0x0C, 0x1A, 0x00
        };
        sendBoostedFrame(0x3344E, 8, p4E);
    }

    // 5. 2000 ms: NTC Temperatures in 0.01 C (0x33446)
    if (nowMs - last2000ms_ >= 2000u) {
        last2000ms_ = nowMs;
        uint16_t tMin = (uint16_t)s.tempMinCentiC;
        uint16_t tMax = (uint16_t)s.tempMaxCentiC;
        uint8_t p46[8] = {
            (uint8_t)(tMin & 0xFF), (uint8_t)((tMin >> 8) & 0xFF),
            (uint8_t)(tMin & 0xFF), (uint8_t)((tMin >> 8) & 0xFF),
            (uint8_t)(tMax & 0xFF), (uint8_t)((tMax >> 8) & 0xFF),
            (uint8_t)(tMax & 0xFF), (uint8_t)((tMax >> 8) & 0xFF)
        };
        sendBoostedFrame(0x33446, 8, p46);
    }
}

} // namespace sora
