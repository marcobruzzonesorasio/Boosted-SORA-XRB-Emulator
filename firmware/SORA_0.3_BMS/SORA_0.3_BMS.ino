/*
 * ====================================================================================================
 *   BOOSTED SORA 0.3 (rev 0.3.5) — Single-Board Replacement BMS Firmware (ESP32-S3 + TI BQ76952)
 * ====================================================================================================
 *   Hardware Target : BOOSTED SORA 0.3 rev 0.3.5 (ESP32-S3-MINI-1-N8 + TI BQ76952 + SN65HVD230)
 *   Author          : Marco Bruzzone Sorasio (marco.sorasio@gmail.com)
 *   License         : MIT (Firmware) / CERN-OHL-W-2.0 (Hardware)
 *
 *   Thin Arduino/ESP32-S3 HAL wrapper over the portable SIL-verified core in src/:
 *     - src/bq76952_driver.*  (13S 0x8FFF, R45=200uOhm, auto-PDSG 150ms, latch-off SCD/OCD, Ship Mode)
 *     - src/boosted_xrb_can.* (Boosted XRB v2.5.1 250 kbps 29-bit CAN protocol)
 *     - src/sora03_bms_app.*  (State machine, S1 gestures, /CHG_DETECT, Coulomb+OCV SoC, RGB+Pink LEDs)
 * ====================================================================================================
 */

#include <Arduino.h>
#include <Wire.h>
#include <cstdarg>
#include <cstdio>
#include "driver/twai.h"
#include "src/sora03_bms_app.h"

class Esp32S3Hal : public sora::IHal {
public:
    void initHardware() {
        Serial.begin(115200);
        delay(50);

        // Inputs
        pinMode(sora::PinMap::BTN_LOW,  INPUT);
        pinMode(sora::PinMap::BQ_ALERT, INPUT);
        analogReadResolution(12);
        analogSetPinAttenuation(sora::PinMap::CHG_DETECT_ADC, ADC_11db);

        // CAN transceiver standby pin (LOW = High-Speed Active)
        pinMode(sora::PinMap::CAN_STB, OUTPUT);
        digitalWrite(sora::PinMap::CAN_STB, LOW);

        // LED1 RGB (rev 0.3.5 datasheet-verified pins: B=GPIO10, R=GPIO11, G=GPIO12)
        pinMode(sora::PinMap::LED_RED,   OUTPUT);
        pinMode(sora::PinMap::LED_GREEN, OUTPUT);
        pinMode(sora::PinMap::LED_BLUE,  OUTPUT);

        // 5x Pink SoC LEDs (LED4..LED8)
        const int socPins[5] = {
            sora::PinMap::SOC_LED1, sora::PinMap::SOC_LED2, sora::PinMap::SOC_LED3,
            sora::PinMap::SOC_LED4, sora::PinMap::SOC_LED5
        };
        for (int p : socPins) {
            pinMode(p, OUTPUT);
            digitalWrite(p, LOW);
        }

        // I2C to TI BQ76952 (100 kHz standard for maximum noise immunity)
        Wire.begin(sora::PinMap::I2C_SDA, sora::PinMap::I2C_SCL, 100000);

        // TWAI CAN bus @ 250 kbps (Boosted Board standard)
        twai_general_config_t g_cfg = TWAI_GENERAL_CONFIG_DEFAULT(
            (gpio_num_t)sora::PinMap::CAN_TX, (gpio_num_t)sora::PinMap::CAN_RX, TWAI_MODE_NORMAL);
        g_cfg.rx_queue_len = 64;
        g_cfg.tx_queue_len = 32;
        twai_timing_config_t t_cfg = TWAI_TIMING_CONFIG_250KBITS();
        twai_filter_config_t f_cfg = TWAI_FILTER_CONFIG_ACCEPT_ALL();
        if (twai_driver_install(&g_cfg, &t_cfg, &f_cfg) == ESP_OK && twai_start() == ESP_OK) {
            twaiReady_ = true;
        }
    }

    uint32_t millis() const override { return ::millis(); }
    void     delayMs(uint32_t ms) override { ::delay(ms); }
    void     delayUs(uint32_t us) override { ::delayMicroseconds(us); }

    bool i2cWrite(uint8_t addr7, uint8_t reg, const uint8_t* data, size_t len) override {
        Wire.beginTransmission(addr7);
        Wire.write(reg);
        if (data && len > 0) Wire.write(data, len);
        return Wire.endTransmission(true) == 0;
    }

    bool i2cRead(uint8_t addr7, uint8_t reg, uint8_t* data, size_t len) override {
        Wire.beginTransmission(addr7);
        Wire.write(reg);
        if (Wire.endTransmission(false) != 0) return false;
        size_t got = Wire.requestFrom((int)addr7, (int)len, (int)true);
        if (got != len) return false;
        for (size_t i = 0; i < len; ++i) data[i] = (uint8_t)Wire.read();
        return true;
    }

    void canSetStandby(bool standby) override {
        digitalWrite(sora::PinMap::CAN_STB, standby ? HIGH : LOW);
    }

    bool canSend(const sora::CanFrame& frame) override {
        if (!twaiReady_) return false;
        twai_message_t m = {};
        m.extd             = frame.extended ? 1 : 0;
        m.rtr              = 0;
        m.identifier       = frame.id;
        m.data_length_code = frame.dlc;
        for (uint8_t i = 0; i < frame.dlc && i < 8; ++i) m.data[i] = frame.data[i];
        return twai_transmit(&m, 0) == ESP_OK;
    }

    bool canReceive(sora::CanFrame& frame) override {
        if (!twaiReady_) return false;
        twai_message_t m = {};
        if (twai_receive(&m, 0) != ESP_OK) return false;
        frame.extended = (m.extd != 0);
        frame.id       = m.identifier;
        frame.dlc      = m.data_length_code;
        for (uint8_t i = 0; i < frame.dlc && i < 8; ++i) frame.data[i] = m.data[i];
        return true;
    }

    bool readButtonS1() const override    { return digitalRead(sora::PinMap::BTN_LOW) == HIGH; }
    bool readBqAlert() const override     { return digitalRead(sora::PinMap::BQ_ALERT) == LOW; } // Open-drain active-low
    uint16_t readChgDetectMv() const override { return (uint16_t)analogReadMilliVolts(sora::PinMap::CHG_DETECT_ADC); }

    void setStatusRgb(sora::RgbColor c) override {
        analogWrite(sora::PinMap::LED_RED,   c.r);
        analogWrite(sora::PinMap::LED_GREEN, c.g);
        analogWrite(sora::PinMap::LED_BLUE,  c.b);
    }

    void setSocLeds(uint8_t mask5) override {
        digitalWrite(sora::PinMap::SOC_LED1, (mask5 & (1u << 0)) ? HIGH : LOW);
        digitalWrite(sora::PinMap::SOC_LED2, (mask5 & (1u << 1)) ? HIGH : LOW);
        digitalWrite(sora::PinMap::SOC_LED3, (mask5 & (1u << 2)) ? HIGH : LOW);
        digitalWrite(sora::PinMap::SOC_LED4, (mask5 & (1u << 3)) ? HIGH : LOW);
        digitalWrite(sora::PinMap::SOC_LED5, (mask5 & (1u << 4)) ? HIGH : LOW);
    }

    void log(const char* fmt, ...) override {
        char buf[256];
        va_list args;
        va_start(args, fmt);
        vsnprintf(buf, sizeof(buf), fmt, args);
        va_end(args);
        Serial.print(buf);
    }

private:
    bool twaiReady_ = false;
};

static Esp32S3Hal         gHal;
static sora::Sora03BmsApp gApp(gHal);

void setup() {
    gHal.initHardware();
    sora::SoraAppConfig cfg;
    gApp.begin(cfg);
}

void loop() {
    gApp.loopOnce();
    delay(1);
}
