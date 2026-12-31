#pragma once
/*
 * BOOSTED SORA 0.3 (rev 0.3.5) — Main BMS State Machine & UI Controller
 * Coordinates BQ76952 AFE, Boosted XRB CAN protocol, S1 button gestures,
 * /CHG_DETECT charger monitor, Coulomb+OCV SoC, LED1 RGB, and 5x Pink SoC LEDs.
 */

#include "boosted_xrb_can.h"
#include "bq76952_driver.h"
#include "sora_hal.h"

namespace sora {

enum class BmsState : uint8_t {
    BOOT_INIT = 0,
    PRE_DISCHARGE,
    STANDBY,
    RIDE_ACTIVE,
    CHARGING,
    FAULT_LATCHED,
    SHUTTING_DOWN,
    SHIP_MODE
};

struct SoraAppConfig {
    BqConfig bq;
    uint32_t packCapacityMah       = 5200;   // 13S2P Samsung 30Q / Molicel P28A
    uint16_t chargeStopCellMv      = 3970;   // OEM XR ~51.6V ceiling (regen headroom! Set 4180 for 54.4V full)
    uint16_t chargeResumeCellMv    = 3945;   // Allows top-up after balancing pulls high cell down
    uint16_t chargeStopPackMv      = 51650;
    uint32_t chargeStopDebounceMs  = 1500;   // Ignore brief I*R spikes on charge start
    uint16_t chgDetectEnterMv      = 1200;   // /CHG_DETECT ADC mV (2650 mV @ 54.6V, 23 mV unplugged @ 85C)
    uint16_t chgDetectExitMv       = 700;
    uint32_t autoShutdownIdleMs    = 60000;  // OEM Pacman v2.1.7 MDI_SHUTDOWN_EXPIRED = 60 s
    uint32_t btnShutdownHoldMs     = 2000;   // OEM 2000 ms long hold -> Ship Mode
    uint32_t btnClickWindowMs      = 450;
    uint16_t balanceOkDeltaMv      = 20;
    uint16_t balanceUnbalDeltaMv   = 28;
};

class Sora03BmsApp {
public:
    explicit Sora03BmsApp(IHal& hal) : hal_(hal), bq_(hal), can_(hal) {}

    bool begin(const SoraAppConfig& cfg = SoraAppConfig{});
    void loopOnce();

    BmsState           state() const { return state_; }
    const BqTelemetry& telemetry() const { return telem_; }
    uint8_t            socPercent() const { return socPercent_; }
    bool               isChargerConnected() const { return chargerPresent_; }
    bool               isEscRegistered() const { return can_.isEscRegistered(); }
    bool               isChargingComplete() const { return chargeTerminated_; }
    uint32_t           pairingTriggers() const { return pairingTriggerCount_; }
    const char*        stateName() const;

private:
    void pollButton(uint32_t nowMs);
    void updateSoc(uint32_t nowMs);
    void updateChargerDetect();
    void updateStateMachine(uint32_t nowMs);
    void updateLeds(uint32_t nowMs);
    void requestShutdown(uint32_t nowMs, uint8_t reasonCode);
    static uint8_t ocvToSocPercent(uint16_t avgCellMv, uint16_t fullCellMv);

    IHal&          hal_;
    Bq76952Driver  bq_;
    BoostedXrbCan  can_;
    SoraAppConfig  cfg_;
    BqTelemetry    telem_;

    BmsState state_               = BmsState::BOOT_INIT;
    uint32_t stateEnterMs_        = 0;
    uint32_t lastBqPollMs_        = 0;
    uint32_t lastSocUpdateMs_     = 0;
    uint32_t lastActivityMs_      = 0;
    uint32_t socShowUntilMs_      = 0;
    uint32_t lastFaultSig_        = 0;

    // SoC (Coulomb counter in micro-amp-hours + OCV anchor)
    double   remCapacityMah_      = 2600.0;
    bool     socAnchored_         = false;
    uint8_t  socPercent_          = 50;
    int32_t  avgCurrentMa_        = 0;

    // Charger & balancing state
    bool     chargerPresent_      = false;
    bool     chargeTerminated_    = false;
    uint32_t chargeStopSinceMs_   = 0;
    bool     cellsBalanced_       = false;
    uint32_t lastChgEventMs_      = 0;
    uint8_t  shutdownReason_      = 0x00;
    bool     fetsChgCmd_          = false;
    bool     fetsDsgCmd_          = false;

    // S1 button debouncer & gesture decoder
    bool     btnRawPrev_          = false;
    bool     btnStable_           = false;
    bool     btnHoldFired_        = false;
    uint32_t btnDebounceMs_       = 0;
    uint32_t btnPressStartMs_     = 0;
    uint32_t btnLastReleaseMs_    = 0;
    uint8_t  btnClickCount_       = 0;
    uint32_t pairingTriggerCount_ = 0;
};

} // namespace sora
