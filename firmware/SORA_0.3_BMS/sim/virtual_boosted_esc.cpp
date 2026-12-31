#include "virtual_boosted_esc.h"
#include <algorithm>
#include <cstring>

namespace sora {
namespace sim {

void VirtualBoostedEsc::reset() {
    powered_         = false;
    registered_      = false;
    idRequested_     = false;
    idSeqStage_      = 0;
    pairingActive_   = false;
    sendRemoteOff_   = false;
    counter_         = 0;
    reqCurrentA_     = 0.0;
    throttleAllowed_ = false;
    throttleCutouts_ = 0;
    rxMaxDisMa_      = 0;
    rxMaxRegMa_      = 0;
    rxMaxDisMw_      = 0;
    lastLimitsRxMs_  = 0;
    lastPowerRxMs_   = 0;
    lastHbTxMs_      = 0;
    bootMs_          = 0;
    sawBootVer_ = sawBootSn_ = sawBootId_ = false;
    lastChargerFlag_ = false;
    sawChgEvent05_   = false;
    lastSoc_         = 0;
}

void VirtualBoostedEsc::sendEscFrame(std::deque<CanFrame>& escToBty, uint32_t header20,
                                     uint8_t dlc, const uint8_t* data) {
    CanFrame f;
    f.extended = true;
    f.id       = 0x10000000UL | ((header20 & 0xFFFFFUL) << 4) | (counter_ & 0x0Fu);
    f.dlc      = dlc;
    if (data && dlc > 0) std::memcpy(f.data, data, dlc);
    counter_ = (uint8_t)((counter_ + 1) & 0x0Fu);
    escToBty.push_back(f);
}

void VirtualBoostedEsc::processFrame(uint32_t nowMs, const CanFrame& f, std::deque<CanFrame>& escToBty) {
    uint32_t hdr = (f.id >> 4) & 0xFFFFFUL;
    switch (hdr) {
        case 0x33440:
            if (f.dlc == 8 && f.data[0] == 0x02 && f.data[1] == 0x05 && f.data[2] == 0x01) sawBootVer_ = true;
            break;
        case 0x33441:
            if (f.dlc == 8 && f.data[6] == 0x01 && f.data[7] == 0x41) sawBootSn_ = true;
            break;
        case 0x33443:
            if (f.dlc == 8 && f.data[4] == 0x0D) sawBootId_ = true;
            break;
        case 0x33417:
            if (!registered_ && !idRequested_ && sawBootVer_ && sawBootSn_ && sawBootId_) {
                idRequested_ = true;
                idSeqStage_  = 0;
                const uint8_t reqId[3] = { 0x01, 0x0C, 0x00 };
                sendEscFrame(escToBty, 0x34316, 3, reqId);
            }
            break;
        case 0x25415:
            if (idRequested_ && f.dlc == 8) idSeqStage_ = 1;
            break;
        case 0x05415:
            if (idRequested_ && idSeqStage_ == 1 && f.dlc == 8 && f.data[0] == 0x01 && f.data[1] == 0x41 &&
                f.data[2] == 0x02 && f.data[3] == 0x05 && f.data[4] == 0x01) {
                idSeqStage_ = 2;
            } else {
                idSeqStage_ = 0; // Strict sequence check!
            }
            break;
        case 0x15415:
            if (idRequested_ && idSeqStage_ == 2 && f.dlc == 3 && f.data[2] == 0x02) {
                idSeqStage_ = 3;
                registered_ = true;
                const uint8_t ack[3] = { 0x02, 0x06, 0x00 };
                sendEscFrame(escToBty, 0x34316, 3, ack);
                const uint8_t modePro[3] = { 0x00, 0x03, 0x04 }; // Mode 4 Pro
                sendEscFrame(escToBty, 0x3B31A, 3, modePro);
            } else {
                idSeqStage_ = 0;
            }
            break;
        case 0x33448:
            if (f.dlc == 8) {
                rxMaxDisMa_ = (uint32_t)f.data[0] | ((uint32_t)f.data[1] << 8) |
                              ((uint32_t)f.data[2] << 16) | ((uint32_t)f.data[3] << 24);
                rxMaxRegMa_ = (uint32_t)f.data[4] | ((uint32_t)f.data[5] << 8) |
                              ((uint32_t)f.data[6] << 16) | ((uint32_t)f.data[7] << 24);
                lastLimitsRxMs_ = nowMs;
            }
            break;
        case 0x23417:
            if (f.dlc == 8 && f.data[0] == 0x02) {
                rxMaxDisMw_ = (uint32_t)f.data[1] | ((uint32_t)f.data[2] << 8) |
                              ((uint32_t)f.data[3] << 16) | ((uint32_t)f.data[4] << 24);
            }
            break;
        case 0x13417:
            if (f.dlc == 1) lastPowerRxMs_ = nowMs;
            break;
        case 0x3344A:
            if (f.dlc == 8) lastChargerFlag_ = (f.data[0] == 0x01);
            break;
        case 0x33449:
            if (f.dlc == 8) lastSoc_ = f.data[4];
            break;
        case 0x3B41A:
            if (f.dlc == 3 && f.data[0] == 0x00 && f.data[2] == 0x04) {
                if (f.data[1] == 0x0D) {
                    pairingActive_ = true;
                    const uint8_t pairOn[3] = { 0x00, 0x15, 0x04 };
                    sendEscFrame(escToBty, 0x3B31A, 3, pairOn);
                } else if (f.data[1] == 0x05) {
                    sawChgEvent05_ = true;
                }
            }
            break;
        default:
            break;
    }
}

double VirtualBoostedEsc::step(uint32_t nowMs, double packBusV,
                               std::deque<CanFrame>& btyToEsc,
                               std::deque<CanFrame>& escToBty) {
    if (!attached_ || packBusV < 36.0) {
        if (powered_) {
            powered_         = false;
            registered_      = false;
            idRequested_     = false;
            throttleAllowed_ = false;
        }
        btyToEsc.clear();
        return 0.0;
    }

    if (!powered_) {
        powered_ = true;
        bootMs_  = nowMs;
        lastHbTxMs_ = nowMs;
        // Announce ESC v2.3.3 boot (0x34344)
        const uint8_t escBoot[8] = { 0x03, 0x03, 0x02, 0x11, 0x22, 0x33, 0x44, 0x55 };
        sendEscFrame(escToBty, 0x34344, 8, escBoot);
    }

    while (!btyToEsc.empty()) {
        CanFrame f = btyToEsc.front();
        btyToEsc.pop_front();
        processFrame(nowMs, f, escToBty);
    }

    // 100 ms ESC heartbeat (0x3434B) + remote shutdown command
    if (nowMs - lastHbTxMs_ >= 100u || sendRemoteOff_) {
        lastHbTxMs_ = nowMs;
        uint8_t hb[8] = { (uint8_t)(sendRemoteOff_ ? 0x02 : 0x00), 0, 0, 0, 0, 0, 0, 0 };
        sendRemoteOff_ = false;
        sendEscFrame(escToBty, 0x3434B, 8, hb);
    }

    // Real ESC v2.3.3 watchdog: requires fresh 0x33448 AND 0x23417/0x13417 within 60 ms!
    bool limitsFresh = registered_ &&
                       (nowMs - lastLimitsRxMs_ <= 60u) &&
                       (nowMs - lastPowerRxMs_  <= 60u) &&
                       (rxMaxDisMa_ > 0) && (rxMaxDisMw_ > 0) && !lastChargerFlag_;

    if (throttleAllowed_ && !limitsFresh && reqCurrentA_ > 0.5) {
        ++throttleCutouts_;
    }
    throttleAllowed_ = limitsFresh;

    if (!throttleAllowed_) return 0.05; // 50 mA ESC idle draw

    double maxDisA = rxMaxDisMa_ / 1000.0;
    double maxRegA = rxMaxRegMa_ / 1000.0;
    if (reqCurrentA_ >= 0.0) {
        return std::min(reqCurrentA_, maxDisA) + 0.05;
    } else {
        return -std::min(-reqCurrentA_, maxRegA);
    }
}

} // namespace sim
} // namespace sora
