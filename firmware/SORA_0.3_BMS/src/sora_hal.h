#pragma once
/*
 * BOOSTED SORA 0.3 (rev 0.3.5) — Hardware Abstraction Layer (HAL)
 * Portable C++17 interface: identical firmware core compiles natively for the
 * Level 3 Virtual Bench (clang++ on macOS/Linux) AND for ESP32-S3-MINI-1-N8
 * (Arduino / ESP-IDF).
 */

#include <cstddef>
#include <cstdint>

namespace sora {

// Exact rev 0.3.5 ESP32-S3-MINI-1-N8 GPIO assignment (verified from rev 0.3.5 netlist)
struct PinMap {
    static constexpr int CHG_DETECT_ADC  = 1;   // Pin 5  (ADC1_CH0, 100k/5.1k + MMSZ4685T1G 3.6V -> 2.65V @ 54.6V)
    static constexpr int BQ_ALERT        = 2;   // Pin 6  (BQ76952 ALERT, 1M pull-up R26 to +3V3)
    static constexpr int CAN_TX          = 4;   // Pin 8  (SN65HVD230 D)
    static constexpr int CAN_RX          = 5;   // Pin 9  (SN65HVD230 R)
    static constexpr int CAN_STB         = 6;   // Pin 10 (SN65HVD230 Rs via R21=0R: LOW=Active, HIGH=Standby)
    static constexpr int BTN_LOW         = 7;   // Pin 11 (S1 push button: HIGH when pressed while awake)
    static constexpr int I2C_SDA         = 8;   // Pin 12 (BQ76952 SDA, 2.2k R32)
    static constexpr int I2C_SCL         = 9;   // Pin 13 (BQ76952 SCL, 2.2k R33)
    static constexpr int LED_BLUE        = 10;  // Pin 14 (rev 0.3.5: R72=100R -> LED1 Pin 6 Blue)
    static constexpr int LED_RED         = 11;  // Pin 15 (rev 0.3.5: R22=330R -> LED1 Pin 5 Red)
    static constexpr int LED_GREEN       = 12;  // Pin 16 (rev 0.3.5: R23=100R -> LED1 Pin 4 Green)
    static constexpr int SOC_LED1        = 13;  // Pin 17 (LED4 pink, R73=100R)
    static constexpr int SOC_LED2        = 14;  // Pin 18 (LED5 pink, R74=100R)
    static constexpr int SOC_LED3        = 17;  // Pin 21 (LED6 pink, R75=100R)
    static constexpr int SOC_LED4        = 18;  // Pin 22 (LED7 pink, R76=100R)
    static constexpr int SOC_LED5        = 21;  // Pin 25 (LED8 pink, R77=100R)
};

struct CanFrame {
    uint32_t id = 0;       // 29-bit extended identifier
    uint8_t  dlc = 0;      // 0..8
    uint8_t  data[8] = {};
    bool     extended = true;
};

struct RgbColor {
    uint8_t r = 0;         // 0..255 PWM
    uint8_t g = 0;
    uint8_t b = 0;
    bool operator==(const RgbColor& o) const { return r == o.r && g == o.g && b == o.b; }
    bool operator!=(const RgbColor& o) const { return !(*this == o); }
};

class IHal {
public:
    virtual ~IHal() = default;

    // Time
    virtual uint32_t millis() const = 0;
    virtual void     delayMs(uint32_t ms) = 0;
    virtual void     delayUs(uint32_t us) = 0;

    // I2C (BQ76952 @ 7-bit address 0x08)
    virtual bool i2cWrite(uint8_t addr7, uint8_t reg, const uint8_t* data, size_t len) = 0;
    virtual bool i2cRead(uint8_t addr7, uint8_t reg, uint8_t* data, size_t len) = 0;

    // CAN / TWAI (250 kbps, 29-bit extended)
    virtual void canSetStandby(bool standby) = 0;
    virtual bool canSend(const CanFrame& frame) = 0;
    virtual bool canReceive(CanFrame& frame) = 0;

    // Inputs
    virtual bool     readButtonS1() const = 0;          // true when S1 pressed (GPIO7 HIGH)
    virtual bool     readBqAlert() const = 0;           // true when BQ76952 ALERT asserted
    virtual uint16_t readChgDetectMv() const = 0;       // ADC1_CH0 mV on /CHG_DETECT (2650 mV @ 54.6V)

    // Outputs
    virtual void setStatusRgb(RgbColor c) = 0;          // LED1 (R=GPIO11, G=GPIO12, B=GPIO10)
    virtual void setSocLeds(uint8_t mask5) = 0;         // bit 0..4 -> LED4..LED8 pink

    // Logging
    virtual void log(const char* fmt, ...) = 0;
};

} // namespace sora
