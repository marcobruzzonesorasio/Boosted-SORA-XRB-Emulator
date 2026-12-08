/*
 * ====================================================================================================
 *   BOOSTED BOARD - ESC FAULT ANALYZER & SIMULATORE TENSIONE/SoC (v1.2)
 * ====================================================================================================
 *   Basato al 100% sull'handshake validato di Boosted_XRB_Battery_Emulator.ino (ACK 02 06 00 garantito)
 *   con aggiunta di:
 *     - Simulatore interattivo di Tensione Pacco / Celle / SoC da Monitor Seriale (tasti '0'..'5', '+', '-')
 *     - Scatola Nera CAN (log istantaneo di ogni frame ESC anomalo e di ogni errore EMI TEC/REC/BusErr)
 *     - Switch al volo 'f' per testare FIX 0x33448 (35A/23A) + 0x33443 @250ms
 *
 *   Velocità Monitor Seriale: 115200 baud
 *   Comandi:
 *     '0' = Dati REALI dal BMS JBD (default)
 *     '1' = Simula 50.00V (3846 mV/cella, SoC 90%)
 *     '2' = Simula 48.10V (3700 mV/cella, SoC 65% - centro range Boosted XR)
 *     '3' = Simula 46.80V (3600 mV/cella, SoC 50% - nominale Boosted XR)
 *     '4' = Simula 45.50V (3500 mV/cella, SoC 30%)
 *     '5' = Simula 39.80V (3316 mV/cella, SoC 50% - test range basso)
 *     '+' / '-' = Alza / Abbassa tensione simulata di 0.50V
 *     'f' = Toggle FIX protocollo (0x33448 fisso 35A/23A + 0x33443 @250ms)
 *     's' = Cruscotto completo | 'e' = Re-invia Registrazione | 'k' = Pairing | 'r' = Reset TWAI
 * ====================================================================================================
 */

#include <Arduino.h>
#include "driver/twai.h"
#include "driver/gpio.h"

// Pin Hardware (PCB BOOSTED - SORA 0.2)
#define CAN_TX_PIN  GPIO_NUM_2   // D1 -> CTX su MCU-230
#define CAN_RX_PIN  GPIO_NUM_3   // D2 -> CRX su MCU-230
#define BMS_TX_PIN  43           // D6 -> U2 PC817 -> BMS RX
#define BMS_RX_PIN  44           // D7 -> U1 PC817 <- BMS TX
#define U3_CTRL_PIN GPIO_NUM_4   // D3 -> U3 PC817

#ifndef LED_BUILTIN
#define LED_BUILTIN 21
#endif

// Modalità simulazione tensione/SoC & Profili Identità XRB
static bool     simActive      = false;
static uint32_t simPackMv      = 48100;
static uint8_t  simSoc         = 65;
static uint8_t  simCells       = 13;
static bool     useProtocolFix = true;   // 0x33448 (35A/23A) + 0x33443 (13S XRB) @250ms attivi
static bool     verbosePing    = false;
static uint8_t  xrbProfile     = 1;      // 1='a', 2='b', 3='c', 4='g' (cambia seriale finale per conferma live su BlastOff!)

// Telemetria reale BMS JBD
struct BatteryTelemetry {
    uint32_t packVoltageMv    = 46500;
    int32_t  currentMa        = 0;
    uint16_t lowestCellMv     = 3576;
    uint16_t highestCellMv    = 3586;
    uint8_t  socPercent       = 30;
    bool     chgMosfet        = true;
    bool     dsgMosfet        = true;
    bool     validData        = false;
    uint32_t lastBmsUpdate    = 0;
    uint32_t bmsRxPackets     = 0;
} bmsData;

// Buffer UART BMS
static uint8_t  bmsRxBuf[64];
static uint8_t  bmsRxIdx        = 0;
static uint32_t bmsLastByteTime = 0;

// Stato CAN / TWAI
static bool     twaiInstalled      = false;
static uint8_t  rollingCounter     = 0;
static bool     escRegistered      = false;
static uint8_t  currentEscMode     = 0xFF;
static uint32_t totalRxFrames      = 0;
static uint32_t totalTxFrames      = 0;
static uint32_t txFailCount        = 0;
static uint32_t lastEscPingTime    = 0;
static bool     escPingLostAlerted = false;

// Snapshot errori hardware TWAI
static uint32_t prevTxErr     = 0;
static uint32_t prevRxErr     = 0;
static uint32_t prevBusErr    = 0;
static uint32_t prevRxMissed  = 0;
static uint32_t prevTxFailed  = 0;
static twai_state_t prevState = TWAI_STATE_STOPPED;

// Tabella Header ESC ricevuti
struct SeenIdEntry {
    uint32_t header;
    uint32_t count;
    uint8_t  lastLen;
    uint8_t  lastData[8];
};
static SeenIdEntry seenIds[32];
static uint8_t     seenIdCount = 0;

// Timers
static uint32_t last20msTimer   = 0;
static uint32_t last100msTimer  = 0;
static uint32_t last250msTimer  = 0;
static uint32_t last1000msTimer = 0;
static uint32_t lastBmsPollReq  = 0;

static twai_timing_config_t activeTiming250k = TWAI_TIMING_CONFIG_250KBITS();

void cleanResetPin(gpio_num_t pin) {
    gpio_reset_pin(pin);
    pinMode((int)pin, INPUT_PULLUP);
}

bool sendBoostedFrame(uint32_t header20bit, uint8_t len, const uint8_t* payload) {
    if (!twaiInstalled) return false;
    twai_message_t txMsg = {};
    txMsg.extd = 1;
    txMsg.rtr = 0;
    txMsg.identifier = 0x10000000UL | ((header20bit & 0xFFFFFUL) << 4) | (rollingCounter & 0x0F);
    txMsg.data_length_code = len;
    for (uint8_t i = 0; i < len && i < 8; i++) txMsg.data[i] = payload[i];
    rollingCounter = (rollingCounter + 1) & 0x0F;

    if (twai_transmit(&txMsg, 0) == ESP_OK) {
        totalTxFrames++;
        return true;
    } else {
        txFailCount++;
        return false;
    }
}

void recordSeenHeader(uint32_t header, uint8_t len, const uint8_t* data) {
    for (uint8_t i = 0; i < seenIdCount; i++) {
        if (seenIds[i].header == header) {
            seenIds[i].count++;
            seenIds[i].lastLen = len;
            memcpy(seenIds[i].lastData, data, len > 8 ? 8 : len);
            return;
        }
    }
    if (seenIdCount < 32) {
        seenIds[seenIdCount].header = header;
        seenIds[seenIdCount].count = 1;
        seenIds[seenIdCount].lastLen = len;
        memcpy(seenIds[seenIdCount].lastData, data, len > 8 ? 8 : len);
        seenIdCount++;
    }
}

void printHexPayload(uint8_t len, const uint8_t* data) {
    for (uint8_t i = 0; i < len; i++) Serial.printf("%02X ", data[i]);
    Serial.print("| ASCII: ");
    for (uint8_t i = 0; i < len; i++) {
        char c = (data[i] >= 32 && data[i] <= 126) ? (char)data[i] : '.';
        Serial.print(c);
    }
}

void fillProfileIdentity(uint8_t btyVer[8], uint8_t btySn[8], uint8_t btyVerReg[8], uint8_t btySnReg[8]) {
    // Versione FW v2.5.1 + hash ASCII 5 byte (come SRB/XRB reali)
    btyVer[0] = 0x02; btyVer[1] = 0x05; btyVer[2] = 0x01;
    btyVer[3] = 0x33; btyVer[4] = 0x66; btyVer[5] = 0x34; btyVer[6] = 0x35; btyVer[7] = 0x31;

    btyVerReg[0] = 0x00; btyVerReg[1] = 0x00; btyVerReg[2] = 0x02; btyVerReg[3] = 0x05;
    btyVerReg[4] = 0x01; btyVerReg[5] = 0x00; btyVerReg[6] = 0xA2; btyVerReg[7] = 0x0F;

    // Seriale base + byte 4..7 diversi per profilo (così su BlastOff vedi subito l'aggiornamento!)
    uint8_t snLast = 0x55 + xrbProfile; // 'a'=0x56, 'b'=0x57, 'c'=0x58, 'g'=0x59
    btySn[0] = 0x34; btySn[1] = 0x12; btySn[2] = 0x78; btySn[3] = snLast;

    if (xrbProfile == 1) {
        // Profilo A: byte 4..7 = F7 8A 01 02 (tipo SRB F7 8A 01 01 ma con 02 finale = XR)
        btySn[4] = 0xF7; btySn[5] = 0x8A; btySn[6] = 0x01; btySn[7] = 0x02;
    } else if (xrbProfile == 2) {
        // Profilo B: byte 4..7 = 00 00 02 02
        btySn[4] = 0x00; btySn[5] = 0x00; btySn[6] = 0x02; btySn[7] = 0x02;
    } else if (xrbProfile == 3) {
        // Profilo C: byte 4..7 = A2 0F 02 01 (codice capacità XRB A2 0F nei byte 4..5)
        btySn[4] = 0xA2; btySn[5] = 0x0F; btySn[6] = 0x02; btySn[7] = 0x01;
    } else {
        // Profilo G: byte 4..7 = 02 02 02 02 + invio 0x33446 e timer 0x3344A = 00 00
        btySn[4] = 0x02; btySn[5] = 0x02; btySn[6] = 0x02; btySn[7] = 0x02;
    }

    btySnReg[0] = 0x00; btySnReg[1] = 0x00;
    btySnReg[2] = btySn[0]; btySnReg[3] = btySn[1]; btySnReg[4] = btySn[2]; btySnReg[5] = btySn[3];
    btySnReg[6] = btySn[6]; btySnReg[7] = btySn[7];
}

// ====================================================================================================
// REGISTRAZIONE XRB v2.5.1 (SEQUENZA VALIDATA CON ACK 02 06 00!)
// ====================================================================================================
void sendXrbRegistrationSequence() {
    uint8_t btyVer[8], btySn[8], btyVerReg[8], btySnReg[8];
    fillProfileIdentity(btyVer, btySn, btyVerReg, btySnReg);

    Serial.printf("[%7lu ms] ⚡ [XRB PROFILO %u] Invio Registrazione (SN_hi=0x%02X, Mod=%02X%02X%02X%02X)...\n",
                  millis(), xrbProfile, btySn[3], btySn[4], btySn[5], btySn[6], btySn[7]);

    const uint8_t btyRel[3]     = {0x00, 0x00, 0x02};
    const uint8_t xrbId[8]      = {0x81, 0x10, 0xC4, 0x09, 0x0D, 0x00, 0x00, 0x00}; // 4225mV, 2500mV, 13S
    const uint8_t xrbRegReq[7]  = {0x00, 0x7D, 0x00, 0x64, 0x00, 0x64, 0x00};
    const uint8_t xrbStandby[2] = {0x01, 0x0A};

    sendBoostedFrame(0x05415, 8, btyVerReg);
    sendBoostedFrame(0x25415, 8, btySnReg);
    sendBoostedFrame(0x15415, 3, btyRel);
    sendBoostedFrame(0x33440, 8, btyVer);
    sendBoostedFrame(0x33441, 8, btySn);
    sendBoostedFrame(0x33443, 8, xrbId);
    sendBoostedFrame(0x33417, 7, xrbRegReq);
    sendBoostedFrame(0x33417, 2, xrbStandby);

    escRegistered = true;
}

void triggerRemotePairingMode() {
    Serial.printf("[%7lu ms] 🔵 Pairing Telecomando: 5 click virtuali...\n", millis());
    const uint8_t btn5Clicks[3] = {0x00, 0x0D, 0x04};
    for (int i = 0; i < 3; i++) {
        sendBoostedFrame(0x3B41A, 3, btn5Clicks);
        delay(10);
    }
}

void getActiveTelemetry(uint16_t& pkMv, uint16_t& loMv, uint16_t& hiMv, uint8_t& soc, int32_t& curMa) {
    if (simActive) {
        pkMv = (uint16_t)(simPackMv > 65535 ? 65535 : simPackMv);
        uint16_t avg = pkMv / simCells;
        loMv = (avg > 10) ? (avg - 10) : avg;
        hiMv = avg + 10;
        soc  = simSoc;
        curMa = bmsData.validData ? bmsData.currentMa : -200;
    } else {
        pkMv = (uint16_t)(bmsData.packVoltageMv > 65535 ? 65535 : bmsData.packVoltageMv);
        loMv = bmsData.lowestCellMv;
        hiMv = bmsData.highestCellMv;
        soc  = bmsData.socPercent;
        curMa = bmsData.currentMa;
    }
    if (useProtocolFix && curMa == 0) curMa = -200;
}

void runXrbPeriodicTransmission() {
    uint32_t now = millis();
    uint16_t pkMv, loMv, hiMv;
    uint8_t  soc;
    int32_t  cur;
    getActiveTelemetry(pkMv, loMv, hiMv, soc, cur);

    // 1. OGNI 20 MS: 0x33448 e 0x33445
    if (now - last20msTimer >= 20) {
        last20msTimer = now;

        if (useProtocolFix) {
            const uint8_t payload48_fix[8] = {0xB8, 0x88, 0x00, 0x00, 0xD8, 0x59, 0x00, 0x00};
            sendBoostedFrame(0x33448, 8, payload48_fix);
        } else {
            uint8_t payload48[8] = {
                0xB8, 0x88, 0x00, 0x00,
                (uint8_t)(now & 0xFF), (uint8_t)((now >> 8) & 0xFF),
                (uint8_t)((now >> 16) & 0xFF), (uint8_t)((now >> 24) & 0xFF)
            };
            sendBoostedFrame(0x33448, 8, payload48);
        }

        uint8_t payload45[8] = {
            (uint8_t)(loMv & 0xFF), (uint8_t)((loMv >> 8) & 0xFF),
            (uint8_t)(hiMv & 0xFF), (uint8_t)((hiMv >> 8) & 0xFF),
            (uint8_t)(pkMv & 0xFF), (uint8_t)((pkMv >> 8) & 0xFF),
            0x00, 0x00
        };
        sendBoostedFrame(0x33445, 8, payload45);
    }

    // 2. OGNI 100 MS: 0x3344A
    if (now - last100msTimer >= 100) {
        last100msTimer = now;
        uint8_t msLsb = (uint8_t)(now & 0xFF);
        uint8_t tLo = (xrbProfile == 4) ? 0x00 : 0x73;
        uint8_t tHi = (xrbProfile == 4) ? 0x00 : 0x78;
        uint8_t payload4A[8] = {0x00, 0x00, tLo, tHi, 0x00, 0x00, msLsb, 0x00};
        sendBoostedFrame(0x3344A, 8, payload4A);
    }

    // 3. OGNI 250 MS: 0x33442, (0x33443), 0x33447, 0x33449, 0x3B41A
    if (now - last250msTimer >= 250) {
        last250msTimer = now;

        const uint8_t xrbPing[8] = {0x00, 0x00, 0xA2, 0x0F, 0x00, 0x00, 0x00, 0x00};
        sendBoostedFrame(0x33442, 8, xrbPing);

        if (useProtocolFix) {
            const uint8_t xrbId[8] = {0x81, 0x10, 0xC4, 0x09, 0x0D, 0x00, 0x00, 0x00};
            sendBoostedFrame(0x33443, 8, xrbId);
        }

        uint8_t payload47[8] = {
            (uint8_t)(cur & 0xFF), (uint8_t)((cur >> 8) & 0xFF),
            (uint8_t)((cur >> 16) & 0xFF), (uint8_t)((cur >> 24) & 0xFF),
            (uint8_t)(cur & 0xFF), (uint8_t)((cur >> 8) & 0xFF),
            (uint8_t)((cur >> 16) & 0xFF), (uint8_t)((cur >> 24) & 0xFF)
        };
        sendBoostedFrame(0x33447, 8, payload47);

        uint16_t den = 4002;
        uint16_t num = (uint16_t)(((uint32_t)soc * den) / 100);
        uint8_t payload49[8] = {
            (uint8_t)(num & 0xFF), (uint8_t)((num >> 8) & 0xFF),
            0xA2, 0x0F,
            soc,
            0x00, 0x05, 0x00
        };
        sendBoostedFrame(0x33449, 8, payload49);

        const uint8_t btnSteady[3] = {0x00, 0x08, 0x04};
        sendBoostedFrame(0x3B41A, 3, btnSteady);
    }

    // 4. OGNI 1000 MS: 0x3344E + refresh periodico 0x33440/0x33441 (+ 0x33446 in Profilo G)
    if (now - last1000msTimer >= 1000) {
        last1000msTimer = now;
        uint8_t sec = (uint8_t)((now / 1000) % 60);
        uint8_t min = (uint8_t)((now / 60000) % 60);
        uint8_t hr  = (uint8_t)((now / 3600000) % 24);
        uint8_t payload4E[8] = {sec, min, hr, 0x0A, 0x05, 0x05, 0x18, 0x00};
        sendBoostedFrame(0x3344E, 8, payload4E);

        uint8_t btyVer[8], btySn[8], btyVerReg[8], btySnReg[8];
        fillProfileIdentity(btyVer, btySn, btyVerReg, btySnReg);
        sendBoostedFrame(0x33440, 8, btyVer);
        sendBoostedFrame(0x33441, 8, btySn);

        if (xrbProfile == 4) {
            const uint8_t payload46[8] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
            sendBoostedFrame(0x33446, 8, payload46);
        }
    }
}

void analyzeEscPacket(const twai_message_t& msg) {
    uint32_t now    = millis();
    uint32_t canId  = msg.identifier;
    uint32_t header = (canId >> 4) & 0xFFFFF;
    uint8_t  len    = msg.data_length_code;

    recordSeenHeader(header, len, msg.data);

    if (header == 0x3434B) {
        lastEscPingTime = now;
        if (escPingLostAlerted) {
            Serial.printf("[%7lu ms] ✅ [ESC PING RIPRISTINATO]\n", now);
            escPingLostAlerted = false;
        }
        bool isZero = (len == 8 && msg.data[0] == 0 && msg.data[1] == 0 && msg.data[2] == 0 &&
                       msg.data[3] == 0 && msg.data[4] == 0 && msg.data[5] == 0 &&
                       msg.data[6] == 0 && msg.data[7] == 0);
        if (!isZero || verbosePing) {
            Serial.printf("[%7lu ms] 🚨 [ESC 0x3434B ANOMALO!] ", now);
            printHexPayload(len, msg.data);
            Serial.println();
        }
        return;
    }

    if (header == 0x34316) {
        if (len >= 3 && msg.data[0] == 0x01 && msg.data[1] == 0x0C) {
            Serial.printf("[%7lu ms] >>> [ESC -> BTY] Comando Registrazione (01 0C 00)\n", now);
            sendXrbRegistrationSequence();
        } else if (len >= 3 && msg.data[0] == 0x02 && msg.data[1] == 0x06) {
            Serial.printf("[%7lu ms] >>> [ESC] ✅ Registrazione ACCETTATA (02 06 00)!\n", now);
            escRegistered = true;
        } else {
            Serial.printf("[%7lu ms] 🚨 [ESC 0x34316 ALTRO] ", now);
            printHexPayload(len, msg.data);
            Serial.println();
        }
        return;
    }

    if (header == 0x34344) {
        if (!escRegistered) sendXrbRegistrationSequence();
        return;
    }

    if (header == 0x3B31A) {
        if (len >= 2 && msg.data[1] != currentEscMode) {
            currentEscMode = msg.data[1];
            Serial.printf("[%7lu ms] 🛹 [ESC MODALITA'] Mode=0x%02X\n", now, currentEscMode);
        }
        return;
    }

    Serial.printf("[%7lu ms] 🚨 [ESC MSG EXTRA/FAULT!] Hdr=0x%05lX Len=%u Data: ", now, (unsigned long)header, len);
    printHexPayload(len, msg.data);
    Serial.println();
}

void checkTwaiHardwareErrors() {
    if (!twaiInstalled) return;
    twai_status_info_t st;
    if (twai_get_status_info(&st) != ESP_OK) return;

    if (st.tx_error_counter != prevTxErr || st.rx_error_counter != prevRxErr ||
        st.bus_error_count != prevBusErr || st.state != prevState) {
        if (escRegistered) { // Stampa errori solo dopo l'aggancio per non sporcare il boot
            Serial.printf("[%7lu ms] ⚡ [CAN HW EVENT] State=%d TEC=%lu REC=%lu BusErr=%lu\n",
                          millis(), (int)st.state, (unsigned long)st.tx_error_counter,
                          (unsigned long)st.rx_error_counter, (unsigned long)st.bus_error_count);
        }
        if (st.state == TWAI_STATE_BUS_OFF) twai_initiate_recovery();
        prevTxErr = st.tx_error_counter; prevRxErr = st.rx_error_counter;
        prevBusErr = st.bus_error_count; prevState = st.state;
    }

    if (lastEscPingTime > 0 && !escPingLostAlerted && (millis() - lastEscPingTime > 350)) {
        Serial.printf("[%7lu ms] 🚨 [ESC PING PERSO >350ms!]\n", millis());
        escPingLostAlerted = true;
    }
}

void sendJbdPollRequest() {
    digitalWrite((int)U3_CTRL_PIN, HIGH);
    if (bmsRxIdx > 0 && (millis() - bmsLastByteTime > 200)) bmsRxIdx = 0;
    const uint8_t jbdCmd[7] = {0xDD, 0xA5, 0x03, 0x00, 0xFF, 0xFD, 0x77};
    Serial1.write(jbdCmd, sizeof(jbdCmd));
}

void processBmsIncomingBytes() {
    while (Serial1.available()) {
        uint8_t c = Serial1.read();
        bmsLastByteTime = millis();
        if (bmsRxIdx == 0) {
            if (c == 0xDD) bmsRxBuf[bmsRxIdx++] = c;
            continue;
        }
        bmsRxBuf[bmsRxIdx++] = c;
        if (bmsRxIdx >= 31 && bmsRxBuf[0] == 0xDD && bmsRxBuf[1] == 0x03) {
            uint16_t rawVolt = ((uint16_t)bmsRxBuf[4] << 8) | bmsRxBuf[5];
            int16_t  rawCurr = (int16_t)(((uint16_t)bmsRxBuf[6] << 8) | bmsRxBuf[7]);
            uint8_t  soc     = bmsRxBuf[23];
            uint8_t  fetStat = bmsRxBuf[24];

            uint32_t newVoltMv = (uint32_t)rawVolt * 10;
            int32_t  newCurrMa = (int32_t)rawCurr * 10;
            bool     newDsg    = (fetStat & 0x02);

            if (abs(newCurrMa) > 800) {
                Serial.printf("[%7lu ms] 🔋 [BMS CARICO] V_reale=%.2fV | I=%.2fA | DSG=%s\n",
                              millis(), newVoltMv * 0.001f, newCurrMa * 0.001f, newDsg ? "ON" : "OFF");
            }

            bmsData.packVoltageMv = newVoltMv;
            bmsData.currentMa     = newCurrMa;
            bmsData.socPercent    = soc;
            bmsData.chgMosfet     = (fetStat & 0x01);
            bmsData.dsgMosfet     = newDsg;
            uint16_t avgCell      = newVoltMv / 13;
            bmsData.lowestCellMv  = (avgCell > 10) ? (avgCell - 10) : avgCell;
            bmsData.highestCellMv = avgCell + 10;
            bmsData.validData     = true;
            bmsData.lastBmsUpdate = millis();
            bmsData.bmsRxPackets++;
            bmsRxIdx = 0;
            break;
        }
        if (bmsRxIdx >= 64) bmsRxIdx = 0;
    }
}

bool startNormalTWAI() {
    if (twaiInstalled) {
        twai_stop();
        twai_driver_uninstall();
        twaiInstalled = false;
    }
    cleanResetPin(CAN_TX_PIN);
    cleanResetPin(CAN_RX_PIN);

    twai_general_config_t g_config = TWAI_GENERAL_CONFIG_DEFAULT(CAN_TX_PIN, CAN_RX_PIN, TWAI_MODE_NORMAL);
    g_config.rx_queue_len = 64;
    g_config.tx_queue_len = 32;
    twai_filter_config_t f_config = TWAI_FILTER_CONFIG_ACCEPT_ALL();

    if (twai_driver_install(&g_config, &activeTiming250k, &f_config) != ESP_OK) return false;
    gpio_pullup_en(CAN_RX_PIN);
    if (twai_start() != ESP_OK) {
        twai_driver_uninstall();
        return false;
    }
    twaiInstalled = true;
    return true;
}

void printSimStatus() {
    uint16_t pkMv, loMv, hiMv;
    uint8_t  soc;
    int32_t  cur;
    getActiveTelemetry(pkMv, loMv, hiMv, soc, cur);
    Serial.printf("🧪 [TELEMETRIA INVIATA SU CAN] %s -> Pack=%.2fV | Cella=%u..%u mV | SoC=%u%% | I=%ld mA\n",
                  simActive ? "SIMULATA" : "REALE BMS", pkMv * 0.001f, loMv, hiMv, soc, (long)cur);
}

void printDashboard() {
    twai_status_info_t st = {};
    if (twaiInstalled) twai_get_status_info(&st);

    Serial.println("\n==================== CRUSCOTTO FAULT ANALYZER v1.2 ===================");
    printSimStatus();
    Serial.printf("⚙️  Protocollo: %s ('f' per cambiare)\n",
                  useProtocolFix ? "FIX (0x33448=35A/23A + 0x33443@250ms)" : "STANDARD (identico a Emulator)");
    Serial.printf("🔋 BMS Reale: %s (pkt=%lu) | V=%.2fV | I=%.2fA | SoC=%u%% | DSG=%s\n",
                  bmsData.validData ? "ONLINE" : "OFFLINE", (unsigned long)bmsData.bmsRxPackets,
                  bmsData.packVoltageMv * 0.001f, bmsData.currentMa * 0.001f, bmsData.socPercent,
                  bmsData.dsgMosfet ? "ON" : "OFF");
    Serial.printf("⚡ CAN TWAI: RX=%lu | TX=%lu | TEC=%lu | REC=%lu | BusErr=%lu\n",
                  (unsigned long)totalRxFrames, (unsigned long)totalTxFrames,
                  (unsigned long)st.tx_error_counter, (unsigned long)st.rx_error_counter,
                  (unsigned long)st.bus_error_count);
    Serial.printf("🛹 ESC: Registrato=%s | Mode=0x%02X | Ultimo Ping=%lu ms fa\n",
                  escRegistered ? "SI" : "NO", currentEscMode,
                  lastEscPingTime ? (millis() - lastEscPingTime) : 0UL);
    Serial.println("======================================================================\n");
}

void setup() {
    pinMode(LED_BUILTIN, OUTPUT);
    digitalWrite(LED_BUILTIN, LOW);
    pinMode((int)U3_CTRL_PIN, OUTPUT);
    digitalWrite((int)U3_CTRL_PIN, HIGH);

    Serial.begin(115200);
    uint32_t t0 = millis();
    while (!Serial && (millis() - t0 < 3000)) delay(10);
    delay(200);

    Serial1.begin(9600, SERIAL_8N1, BMS_RX_PIN, BMS_TX_PIN);
    gpio_pullup_dis(GPIO_NUM_44);
    gpio_pulldown_dis(GPIO_NUM_44);

    Serial.println("\n======================================================================");
    Serial.println("   BOOSTED ESC FAULT ANALYZER & PROBE IDENTITA' XRB (v1.4)            ");
    Serial.println("   PROFILI XRB: 'a'=F78A0102 | 'b'=00000202 | 'c'=A20F0201 | 'g'=Full ");
    Serial.println("   TENSIONI: '0'=Reale | '1'=50V | '2'=48.1V | '3'=46.8V | '4'=45.5V  ");
    Serial.println("   ALTRO: 's'=Stato | 'e'=Re-Reg | 'f'=Fix | 'k'=Pair | 'r'=Reset     ");
    Serial.println("======================================================================");

    sendJbdPollRequest();
    startNormalTWAI();
    digitalWrite(LED_BUILTIN, HIGH);
}

void loop() {
    if (Serial.available()) {
        char c = Serial.read();
        if      (c == 's' || c == 'S' || c == ' ') printDashboard();
        else if (c == 'a' || c == 'A') { xrbProfile = 1; sendXrbRegistrationSequence(); }
        else if (c == 'b' || c == 'B') { xrbProfile = 2; sendXrbRegistrationSequence(); }
        else if (c == 'c' || c == 'C') { xrbProfile = 3; sendXrbRegistrationSequence(); }
        else if (c == 'g' || c == 'G') { xrbProfile = 4; sendXrbRegistrationSequence(); }
        else if (c == '0') { simActive = false; printSimStatus(); }
        else if (c == '1') { simActive = true; simPackMv = 50000; simSoc = 90; simCells = 13; printSimStatus(); }
        else if (c == '2') { simActive = true; simPackMv = 48100; simSoc = 65; simCells = 13; printSimStatus(); }
        else if (c == '3') { simActive = true; simPackMv = 46800; simSoc = 50; simCells = 13; printSimStatus(); }
        else if (c == '4') { simActive = true; simPackMv = 45500; simSoc = 30; simCells = 13; printSimStatus(); }
        else if (c == '5') { simActive = true; simPackMv = 39800; simSoc = 50; simCells = 12; printSimStatus(); }
        else if (c == '+') { simActive = true; simPackMv += 500; printSimStatus(); }
        else if (c == '-') { simActive = true; if (simPackMv > 35000) simPackMv -= 500; printSimStatus(); }
        else if (c == 'f' || c == 'F') {
            useProtocolFix = !useProtocolFix;
            Serial.printf("🔄 Protocollo: %s\n", useProtocolFix ? "FIX (35A/23A + 0x33443)" : "STANDARD");
        }
        else if (c == 'e' || c == 'E') sendXrbRegistrationSequence();
        else if (c == 'k' || c == 'K') triggerRemotePairingMode();
        else if (c == 'v' || c == 'V') { verbosePing = !verbosePing; Serial.printf("Verbose=%d\n", verbosePing); }
        else if (c == 'r' || c == 'R') { seenIdCount = 0; totalRxFrames = 0; totalTxFrames = 0; startNormalTWAI(); }
    }

    processBmsIncomingBytes();

    if (millis() - lastBmsPollReq >= 300) {
        lastBmsPollReq = millis();
        sendJbdPollRequest();
    }

    if (!twaiInstalled) return;

    checkTwaiHardwareErrors();

    twai_message_t rxMsg;
    while (twai_receive(&rxMsg, 0) == ESP_OK) {
        totalRxFrames++;
        if (rxMsg.extd) analyzeEscPacket(rxMsg);
    }

    runXrbPeriodicTransmission();
}
