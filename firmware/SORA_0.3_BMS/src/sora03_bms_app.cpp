#include "sora03_bms_app.h"
#include <algorithm>
#include <cmath>

namespace sora {

const char* Sora03BmsApp::stateName() const {
    switch (state_) {
        case BmsState::BOOT_INIT:     return "BOOT_INIT";
        case BmsState::PRE_DISCHARGE: return "PRE_DISCHARGE";
        case BmsState::STANDBY:       return "STANDBY";
        case BmsState::RIDE_ACTIVE:   return "RIDE_ACTIVE";
        case BmsState::CHARGING:      return "CHARGING";
        case BmsState::FAULT_LATCHED: return "FAULT_LATCHED";
        case BmsState::SHUTTING_DOWN: return "SHUTTING_DOWN";
        case BmsState::SHIP_MODE:     return "SHIP_MODE";
        default:                      return "UNKNOWN";
    }
}

uint8_t Sora03BmsApp::ocvToSocPercent(uint16_t avgCellMv, uint16_t fullCellMv) {
    // Piecewise-linear OCV curve for 18650 NMC/NCA (Samsung 30Q / Molicel P28A) scaled to fullCellMv
    struct Pt { uint16_t mv; uint8_t pct; };
    static constexpr Pt kCurve[] = {
        { 3000,   0 },
        { 3250,   5 },
        { 3450,  15 },
        { 3580,  30 },
        { 3680,  50 },
        { 3780,  70 },
        { 3890,  88 },
        { 3970, 100 }
    };
    uint16_t scaledMv = avgCellMv;
    if (fullCellMv > 3970 && avgCellMv > 3000) {
        // Stretch linearly when configured above 3.97 V (e.g. 4.18 V full mode)
        double frac = (double)(avgCellMv - 3000) / (double)(fullCellMv - 3000);
        scaledMv = (uint16_t)(3000.0 + frac * 970.0);
    }
    if (scaledMv <= kCurve[0].mv) return 0;
    constexpr size_t N = sizeof(kCurve) / sizeof(kCurve[0]);
    if (scaledMv >= kCurve[N - 1].mv) return 100;
    for (size_t i = 1; i < N; ++i) {
        if (scaledMv <= kCurve[i].mv) {
            uint32_t spanMv  = kCurve[i].mv - kCurve[i - 1].mv;
            uint32_t spanPct = kCurve[i].pct - kCurve[i - 1].pct;
            return (uint8_t)(kCurve[i - 1].pct + ((uint32_t)(scaledMv - kCurve[i - 1].mv) * spanPct) / spanMv);
        }
    }
    return 100;
}

bool Sora03BmsApp::begin(const SoraAppConfig& cfg) {
    cfg_   = cfg;
    state_ = BmsState::BOOT_INIT;
    uint32_t now = hal_.millis();
    stateEnterMs_    = now;
    lastActivityMs_  = now;
    lastBqPollMs_    = now;
    lastSocUpdateMs_ = now;
    socShowUntilMs_  = now + 4000u;
    socAnchored_     = false;
    chargerPresent_  = false;
    chargeTerminated_= false;
    cellsBalanced_   = false;
    shutdownReason_  = 0x00;
    fetsChgCmd_      = false;
    fetsDsgCmd_      = false;
    btnRawPrev_      = hal_.readButtonS1();
    btnStable_       = btnRawPrev_;
    btnHoldFired_    = btnStable_; // Ignore wake-up press hold until released once
    btnClickCount_   = 0;

    can_.reset();
    hal_.canSetStandby(false); // SN65HVD230 High-Speed active mode
    hal_.setStatusRgb({255, 180, 0}); // Amber during boot init

    if (!bq_.initialize(cfg_.bq)) {
        hal_.log("[APP] CRITICAL: BQ76952 init failed -> FAULT_LATCHED!\n");
        state_ = BmsState::FAULT_LATCHED;
        return false;
    }

    if (!bq_.pollTelemetry(telem_)) {
        hal_.log("[APP] CRITICAL: Initial telemetry poll failed!\n");
        state_ = BmsState::FAULT_LATCHED;
        return false;
    }

    updateChargerDetect();
    updateSoc(now);

    if (telem_.hasAnyFault()) {
        hal_.log("[APP] Boot fault detected (A=0x%02X B=0x%02X C=0x%02X) -> FAULT_LATCHED\n",
                 telem_.safetyStatusA, telem_.safetyStatusB, telem_.safetyStatusC);
        bq_.allFetsOff();
        state_ = BmsState::FAULT_LATCHED;
        return true;
    }

    if (chargerPresent_) {
        hal_.log("[APP] Boot with CHARGER detected (/CHG_DETECT=%umV) -> CHARGING\n", hal_.readChgDetectMv());
        fetsChgCmd_ = !chargeTerminated_;
        fetsDsgCmd_ = false; // Keep ESC bus isolated while charging!
        bq_.setFets(fetsChgCmd_, fetsDsgCmd_);
        state_ = BmsState::CHARGING;
        stateEnterMs_ = now;
    } else {
        hal_.log("[APP] Boot normal (Stack=%umV, SoC=%u%%) -> PRE_DISCHARGE (auto-PDSG)\n",
                 telem_.stackVoltageMv, socPercent_);
        fetsChgCmd_ = true;
        fetsDsgCmd_ = true;
        bq_.setFets(true, true); // BQ76952 auto-runs PDSG (Q12+R63) before closing DSG!
        state_ = BmsState::PRE_DISCHARGE;
        stateEnterMs_ = now;
    }

    return true;
}

void Sora03BmsApp::updateChargerDetect() {
    uint16_t adcMv = hal_.readChgDetectMv();
    if (!chargerPresent_ && adcMv >= cfg_.chgDetectEnterMv) {
        chargerPresent_ = true;
    } else if (chargerPresent_ && adcMv <= cfg_.chgDetectExitMv) {
        chargerPresent_   = false;
        chargeTerminated_ = false;
    }
}

void Sora03BmsApp::updateSoc(uint32_t nowMs) {
    if (!telem_.valid) return;
    uint32_t avgCellMv = telem_.stackVoltageMv / 13u;

    if (!socAnchored_) {
        socAnchored_    = true;
        socPercent_     = ocvToSocPercent((uint16_t)avgCellMv, cfg_.chargeStopCellMv);
        remCapacityMah_ = ((double)socPercent_ / 100.0) * (double)cfg_.packCapacityMah;
        lastSocUpdateMs_= nowMs;
        return;
    }

    uint32_t dtMs = nowMs - lastSocUpdateMs_;
    if (dtMs == 0) return;
    lastSocUpdateMs_ = nowMs;

    // Coulomb integration: dQ (mAh) = I (mA) * dt (ms) / 3,600,000
    double dMah = ((double)telem_.currentMa * (double)dtMs) / 3600000.0;
    remCapacityMah_ += dMah;
    if (remCapacityMah_ < 0.0) remCapacityMah_ = 0.0;
    if (remCapacityMah_ > (double)cfg_.packCapacityMah) remCapacityMah_ = (double)cfg_.packCapacityMah;

    // Gentle OCV drift correction when relaxed (|I| < 250 mA)
    if (std::abs(telem_.currentMa) < 250) {
        uint8_t ocvSoc = ocvToSocPercent((uint16_t)avgCellMv, cfg_.chargeStopCellMv);
        double ocvMah  = ((double)ocvSoc / 100.0) * (double)cfg_.packCapacityMah;
        remCapacityMah_ = remCapacityMah_ * 0.995 + ocvMah * 0.005;
    }

    if (chargeTerminated_) {
        remCapacityMah_ = (double)cfg_.packCapacityMah;
    }

    int pct = (int)std::lround((remCapacityMah_ * 100.0) / (double)cfg_.packCapacityMah);
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    socPercent_ = (uint8_t)pct;

    // Exponential moving average current for CAN 0x33447
    avgCurrentMa_ = (avgCurrentMa_ * 3 + telem_.currentMa) / 4;
}

void Sora03BmsApp::pollButton(uint32_t nowMs) {
    bool raw = hal_.readButtonS1();
    if (raw != btnRawPrev_) {
        btnRawPrev_    = raw;
        btnDebounceMs_ = nowMs;
    }
    if ((nowMs - btnDebounceMs_) >= 20u && raw != btnStable_) {
        btnStable_ = raw;
        if (btnStable_) {
            // Rising edge (press)
            btnPressStartMs_ = nowMs;
            btnHoldFired_    = false;
            lastActivityMs_  = nowMs;
            socShowUntilMs_  = nowMs + 4000u;
        } else {
            // Falling edge (release)
            if (!btnHoldFired_) {
                ++btnClickCount_;
                btnLastReleaseMs_ = nowMs;
            }
        }
    }

    // Long hold (>= 2000 ms)
    if (btnStable_ && !btnHoldFired_ && (nowMs - btnPressStartMs_ >= cfg_.btnShutdownHoldMs)) {
        btnHoldFired_  = true;
        btnClickCount_ = 0;
        if (state_ == BmsState::FAULT_LATCHED) {
            hal_.log("[BTN] Long hold in FAULT_LATCHED -> attempting fault recovery!\n");
            if (std::abs(telem_.currentMa) < 500) {
                bq_.recoverLatchedFaults();
                bq_.pollTelemetry(telem_);
                if (!telem_.hasAnyFault()) {
                    hal_.log("[APP] Latched faults CLEARED -> PRE_DISCHARGE\n");
                    fetsChgCmd_ = true;
                    fetsDsgCmd_ = true;
                    bq_.setFets(true, true);
                    state_        = BmsState::PRE_DISCHARGE;
                    stateEnterMs_ = nowMs;
                }
            }
        } else {
            hal_.log("[BTN] Long hold (2000ms) -> requesting SHUTDOWN Ship Mode!\n");
            requestShutdown(nowMs, 0x05);
        }
    }

    // Multi-click dispatch after quiet window
    if (!btnStable_ && btnClickCount_ > 0 && (nowMs - btnLastReleaseMs_ >= cfg_.btnClickWindowMs)) {
        uint8_t clicks = btnClickCount_;
        btnClickCount_ = 0;
        if (clicks == 1) {
            hal_.log("[BTN] 1-click -> show SoC (%u%%)\n", socPercent_);
            socShowUntilMs_ = nowMs + 4000u;
        } else if (clicks >= 5) {
            hal_.log("[BTN] 5-clicks -> triggering Boosted ESC Remote Pairing (0x3B41A 00 0D 04)!\n");
            for (int i = 0; i < 3; ++i) {
                can_.sendButtonEvent(0x0D);
                hal_.delayMs(10);
            }
            ++pairingTriggerCount_;
        }
    }
}

void Sora03BmsApp::requestShutdown(uint32_t nowMs, uint8_t reasonCode) {
    if (state_ == BmsState::SHUTTING_DOWN || state_ == BmsState::SHIP_MODE) return;
    shutdownReason_ = reasonCode;
    can_.sendButtonEvent(0x06); // Shutting down notification to ESC
    bq_.allFetsOff();
    fetsChgCmd_   = false;
    fetsDsgCmd_   = false;
    state_        = BmsState::SHUTTING_DOWN;
    stateEnterMs_ = nowMs;
}

void Sora03BmsApp::updateStateMachine(uint32_t nowMs) {
    if (state_ == BmsState::SHIP_MODE) return;

    // 1. Hardware fault supervision (highest priority! Edge-logged to avoid UART spam)
    uint32_t faultSig = ((uint32_t)telem_.safetyStatusA) |
                        ((uint32_t)telem_.safetyStatusB << 8) |
                        ((uint32_t)telem_.safetyStatusC << 16);
    if (state_ != BmsState::SHUTTING_DOWN && telem_.valid && faultSig != lastFaultSig_) {
        lastFaultSig_ = faultSig;
        if (faultSig != 0) {
            hal_.log("[SAFE] Hardware fault! A=0x%02X B=0x%02X C=0x%02X (min=%umV max=%umV I=%dmA Tfet=%.1fC)\n",
                     telem_.safetyStatusA, telem_.safetyStatusB, telem_.safetyStatusC,
                     telem_.minCellMv, telem_.maxCellMv, telem_.currentMa, telem_.fetTempCentiC / 100.0);
        } else {
            hal_.log("[SAFE] Hardware fault CLEARED (all safety flags = 0)\n");
        }
    }
    if (state_ != BmsState::SHUTTING_DOWN && telem_.valid && telem_.hasLatchedFault()) {
        if (state_ != BmsState::FAULT_LATCHED) {
            bq_.allFetsOff();
            fetsChgCmd_   = false;
            fetsDsgCmd_   = false;
            state_        = BmsState::FAULT_LATCHED;
            stateEnterMs_ = nowMs;
        }
        return;
    }

    // 2. Remote shutdown command from ESC (0x3434B D0=0x02)
    if (can_.consumeRemoteShutdownRequest()) {
        requestShutdown(nowMs, 0x02);
        return;
    }

    // 3. Per-state transitions
    switch (state_) {
        case BmsState::PRE_DISCHARGE:
            if (chargerPresent_) {
                fetsChgCmd_ = !chargeTerminated_;
                fetsDsgCmd_ = false;
                bq_.setFets(fetsChgCmd_, fetsDsgCmd_);
                state_        = BmsState::CHARGING;
                stateEnterMs_ = nowMs;
            } else if (telem_.isDsgOn()) {
                hal_.log("[APP] Pre-discharge complete (PACK=%umV, DSG=ON) -> STANDBY\n", telem_.packVoltageMv);
                state_          = BmsState::STANDBY;
                stateEnterMs_   = nowMs;
                lastActivityMs_ = nowMs;
            } else if (nowMs - stateEnterMs_ > (uint32_t)(cfg_.bq.pdsgTimeoutMs + 100u)) {
                hal_.log("[APP] Pre-discharge timeout (possible ESC short, PACK=%umV) -> FAULT_LATCHED\n",
                         telem_.packVoltageMv);
                bq_.allFetsOff();
                state_        = BmsState::FAULT_LATCHED;
                stateEnterMs_ = nowMs;
            }
            break;

        case BmsState::STANDBY:
            if (chargerPresent_) {
                hal_.log("[APP] Charger plugged in -> CHARGING (DSG isolated)\n");
                fetsChgCmd_ = !chargeTerminated_;
                fetsDsgCmd_ = false;
                bq_.setFets(fetsChgCmd_, fetsDsgCmd_);
                state_        = BmsState::CHARGING;
                stateEnterMs_ = nowMs;
            } else if (can_.isEscRegistered() && can_.isEscPresent(nowMs)) {
                hal_.log("[APP] ESC registered -> RIDE_ACTIVE\n");
                state_          = BmsState::RIDE_ACTIVE;
                stateEnterMs_   = nowMs;
                lastActivityMs_ = nowMs;
            } else if (nowMs - lastActivityMs_ >= cfg_.autoShutdownIdleMs) {
                hal_.log("[APP] 60s idle timeout (MDI_SHUTDOWN_EXPIRED) -> SHUTDOWN Ship Mode!\n");
                requestShutdown(nowMs, 0x00);
            }
            break;

        case BmsState::RIDE_ACTIVE:
            if (chargerPresent_) {
                hal_.log("[APP] Charger plugged during ride -> CHARGING (inhibit ESC)\n");
                fetsChgCmd_ = !chargeTerminated_;
                fetsDsgCmd_ = false;
                bq_.setFets(fetsChgCmd_, fetsDsgCmd_);
                state_        = BmsState::CHARGING;
                stateEnterMs_ = nowMs;
            } else if (!can_.isEscPresent(nowMs)) {
                hal_.log("[APP] ESC link lost -> STANDBY\n");
                state_          = BmsState::STANDBY;
                stateEnterMs_   = nowMs;
                lastActivityMs_ = nowMs;
            } else {
                lastActivityMs_ = nowMs;
            }
            break;

        case BmsState::CHARGING: {
            lastActivityMs_ = nowMs;
            // Periodic 0x3B41A charging event (00 05 04) every 1 s
            if (nowMs - lastChgEventMs_ >= 1000u) {
                lastChgEventMs_ = nowMs;
                can_.sendButtonEvent(0x05);
            }
            // Cell balance hysteresis (20 / 28 mV)
            if (!cellsBalanced_ && telem_.cellDeltaMv <= cfg_.balanceOkDeltaMv) {
                cellsBalanced_ = true;
            } else if (cellsBalanced_ && telem_.cellDeltaMv >= cfg_.balanceUnbalDeltaMv) {
                cellsBalanced_ = false;
            }
            // XR charge ceiling termination with debounce (ignores brief I*R jump at charge start)
            bool hitStop = (telem_.maxCellMv >= cfg_.chargeStopCellMv || telem_.stackVoltageMv >= cfg_.chargeStopPackMv);
            if (!chargeTerminated_) {
                if (hitStop) {
                    if (chargeStopSinceMs_ == 0) chargeStopSinceMs_ = nowMs;
                    if (nowMs - chargeStopSinceMs_ >= cfg_.chargeStopDebounceMs) {
                        hal_.log("[CHG] Target charge voltage reached (Stack=%umV, MaxCell=%umV, Delta=%umV) -> CHG FET OFF\n",
                                 telem_.stackVoltageMv, telem_.maxCellMv, telem_.cellDeltaMv);
                        chargeTerminated_  = true;
                        chargeStopSinceMs_ = 0;
                        fetsChgCmd_        = false;
                        bq_.setFets(false, false);
                    }
                } else {
                    chargeStopSinceMs_ = 0;
                }
            } else if (telem_.maxCellMv <= cfg_.chargeResumeCellMv) {
                hal_.log("[CHG] Cell balanced down to %umV -> resuming top-up charge\n", telem_.maxCellMv);
                chargeTerminated_ = false;
                fetsChgCmd_       = true;
                bq_.setFets(true, false);
            }
            if (!chargerPresent_) {
                hal_.log("[CHG] Charger unplugged -> PRE_DISCHARGE\n");
                chargeTerminated_  = false;
                chargeStopSinceMs_ = 0;
                fetsChgCmd_        = true;
                fetsDsgCmd_        = true;
                bq_.setFets(true, true);
                state_        = BmsState::PRE_DISCHARGE;
                stateEnterMs_ = nowMs;
            }
            break;
        }

        case BmsState::FAULT_LATCHED:
            // Stay safely latched OFF until user long-holds S1 (or auto-shutdown after 5 min)
            if (nowMs - stateEnterMs_ >= 300000u) {
                requestShutdown(nowMs, 0x00);
            }
            break;

        case BmsState::SHUTTING_DOWN:
            // Give 120 ms for 0x3344A / 0x3B41A shutdown frames to reach ESC, then cut REG18!
            if (nowMs - stateEnterMs_ >= 120u) {
                hal_.log("[APP] Issuing double BQ76952 SHUTDOWN (0x0010) -> SHIP MODE (<1 uA)\n");
                hal_.setStatusRgb({0, 0, 0});
                hal_.setSocLeds(0);
                hal_.canSetStandby(true);
                bq_.enterShutdownShipMode();
                state_ = BmsState::SHIP_MODE;
            }
            break;

        default:
            break;
    }
}

void Sora03BmsApp::updateLeds(uint32_t nowMs) {
    if (state_ == BmsState::SHIP_MODE) return;

    // 1. Status RGB LED1 (Pin 5=R/GPIO11, Pin 4=G/GPIO12, Pin 6=B/GPIO10)
    RgbColor rgb{0, 0, 0};
    if (state_ == BmsState::FAULT_LATCHED || telem_.hasAnyFault()) {
        rgb = ((nowMs / 150u) % 2u == 0) ? RgbColor{255, 0, 0} : RgbColor{0, 0, 0};
    } else if (can_.isPairingActive()) {
        rgb = ((nowMs / 250u) % 2u == 0) ? RgbColor{0, 0, 255} : RgbColor{0, 0, 40};
    } else if (state_ == BmsState::CHARGING) {
        if (!chargeTerminated_) {
            rgb = ((nowMs / 500u) % 2u == 0) ? RgbColor{255, 120, 0} : RgbColor{40, 20, 0}; // Slow amber
        } else if (!cellsBalanced_) {
            rgb = ((nowMs / 150u) % 2u == 0) ? RgbColor{0, 255, 120} : RgbColor{0, 0, 0};   // Fast balance blink
        } else {
            rgb = RgbColor{0, 255, 0}; // Solid green full & balanced!
        }
    } else if (state_ == BmsState::RIDE_ACTIVE) {
        rgb = RgbColor{0, 255, 0}; // Solid green
    } else if (state_ == BmsState::PRE_DISCHARGE) {
        rgb = RgbColor{255, 180, 0};
    } else if (state_ == BmsState::STANDBY) {
        rgb = RgbColor{0, 140, 140}; // Cyan standby
    }
    hal_.setStatusRgb(rgb);

    // 2. 5x Pink SoC LEDs (LED4..LED8, GL0603UP01)
    uint8_t bars = (socPercent_ == 0) ? 0 : (uint8_t)std::min<int>(5, (socPercent_ + 19) / 20);
    uint8_t mask = (uint8_t)((1u << bars) - 1u);
    if (state_ == BmsState::CHARGING && !chargeTerminated_ && bars < 5) {
        if ((nowMs / 500u) % 2u == 0) mask |= (uint8_t)(1u << bars); // Blink next bar while charging
    } else if (state_ == BmsState::STANDBY && nowMs > socShowUntilMs_) {
        mask = 0; // Save power after 4 s SoC display in standby
    }
    hal_.setSocLeds(mask);
}

void Sora03BmsApp::loopOnce() {
    if (state_ == BmsState::SHIP_MODE) return;
    uint32_t now = hal_.millis();

    // Always service CAN RX first (sub-ms response to ESC identity queries)
    can_.pollRx(now);
    pollButton(now);
    updateChargerDetect();

    // Poll BQ76952 every 50 ms (or immediately when ALERT pin is asserted!)
    if (hal_.readBqAlert() || (now - lastBqPollMs_ >= 50u)) {
        lastBqPollMs_ = now;
        if (bq_.pollTelemetry(telem_)) {
            updateSoc(now);
        }
    }

    updateStateMachine(now);
    if (state_ == BmsState::SHIP_MODE) return;

    // Build CAN telemetry snapshot
    CanBmsSnapshot snap;
    snap.packVoltageMv    = telem_.stackVoltageMv;
    snap.lowestCellMv     = telem_.minCellMv;
    snap.highestCellMv    = telem_.maxCellMv;
    snap.currentMa        = telem_.currentMa;
    snap.avgCurrentMa     = avgCurrentMa_;
    snap.tempMinCentiC    = telem_.cellTempMinCentiC;
    snap.tempMaxCentiC    = telem_.cellTempMaxCentiC;
    snap.socPercent       = socPercent_;
    snap.chargerConnected = chargerPresent_;
    snap.chargingActive   = (state_ == BmsState::CHARGING && !chargeTerminated_);
    snap.faultActive      = (state_ == BmsState::FAULT_LATCHED || telem_.hasAnyFault());
    snap.shuttingDown     = (state_ == BmsState::SHUTTING_DOWN);
    snap.shutdownReason   = shutdownReason_;
    // Safety interlock: NEVER allow motor/regen current while main DSG FETs are open (e.g. during PDSG!)
    if (!telem_.isDsgOn()) {
        snap.maxDischargeMa = 0;
        snap.maxDischargeMw = 0;
        snap.maxRegenMa     = 0;
    }
    can_.tickTx(now, snap);

    updateLeds(now);
}

} // namespace sora
