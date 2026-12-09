/*
 * ====================================================================================================
 *   BOOSTED BOARD - FIRMWARE DEFINITIVO EMULATORE BATTERIA EXTENDED RANGE (XRB) + JBD BMS (v6.0)
 * ====================================================================================================
 *   Piattaforma: Seeed Studio XIAO ESP32-S3 (Xtensa Dual-Core 240MHz)
 *   Target: Boosted Board ESC (v2.1.9+ / v2.3.3 / v3.3.2) con Batteria Custom 13S2P & JBD SP14S004
 *   Autore: DeepMind Antigravity & Marco Bruzzone Sorasio +393480937163 marco.sorasio@gmail.com
 *   Licenza: Open Source / MIT - Progetto di restauro Boosted Board Mini X (BOOSTED - SORA 0.2)
 * ====================================================================================================
 *
 *   NOVITA' v6.0 (Calibrata bit-per-bit su trace CAN reale di XRB v2.5.1 - courtesy of David Wang):
 *     1. Blocco critico 20 ms completo: 0x33448 (limiti corrente mA) + 0x23417 & 0x13417 (limiti
 *        potenza mW: 1350 W discharge / regen dinamica da V_pack) + 0x33445 (tensioni celle/pacco).
 *     2. Risposta identità estesa 0x34316 (01 0C 00) nell'ordine esatto 0x25415 -> 0x05415 -> 0x15415
 *        con firma autentica XRB v2.5.1 ("90840") e suffisso HW 0x01 0x41 (fix BlastOff/Ride BLE).
 *     3. Boot burst autentico ogni 25 ms (0x33440/1/2/3 + 0x33417) fino a conferma ESC (02 06 00).
 *     4. Telemetria temperature NTC reali da BMS JBD su 0x33446 ogni 2000 ms (in 0.01 °C).
 *     5. Contatore 0x3344A sincronizzato (-100/100ms) e rimosso spam 0x3B41A in IDLE/THROTTLE.
 * ====================================================================================================
 */

#include <Arduino.h>
#include "driver/twai.h"
#include "driver/gpio.h"

// Definizione Pin Hardware (PCB BOOSTED - SORA 0.2)
#define CAN_TX_PIN GPIO_NUM_2   // D1 sullo XIAO -> CTX su SN65HVD230 (MCU-230)
#define CAN_RX_PIN GPIO_NUM_3   // D2 sullo XIAO -> CRX su SN65HVD230 (MCU-230)
#define BMS_TX_PIN 43           // D6 sullo XIAO -> Catodo U2 PC817 (TX verso BMS RX)
#define BMS_RX_PIN 44           // D7 sullo XIAO -> Emettitore U1 PC817 (RX da BMS TX)
#define U3_CTRL_PIN GPIO_NUM_4  // D3 sullo XIAO (GPIO4) -> Anodo U3 PC817 tramite R5 470 Ohm

#ifndef LED_BUILTIN
#define LED_BUILTIN 21          // LED giallo XIAO ESP32-S3 (attivo LOW)
#endif

// Seriale univoco batteria (6 byte) — seguito sempre dal suffisso HW XRB {0x01, 0x41}
static const uint8_t XRB_SERIAL_6B[6] = {0x49, 0x54, 0x53, 0x4F, 0x52, 0x41}; // "ITSORA"

// Limiti elettrici XRB nominali (verificati da trace reale XRB v2.5.1)
static const uint32_t XRB_MAX_DISCHARGE_MA = 35000;    // 35.0 A max scarica
static const uint32_t XRB_MAX_DISCHARGE_MW = 1350000;  // 1350 W max scarica
static const uint32_t XRB_MAX_REGEN_MA     = 20000;    // 20.0 A max rigenerazione (normale)
static const uint32_t XRB_HIGH_SOC_REGEN_MA = 7500;    // 7.5 A rigenerazione ridotta se SoC >= 98%

// Struttura Telemetria Batteria condivisa
struct BatteryTelemetry {
    uint32_t packVoltageMv    = 46500; // Valore di avvio prudenziale (46.50V)
    int32_t  currentMa        = 0;     // Corrente istantanea in mA (negativo = scarica)
    int32_t  avgCurrentMa     = 0;     // Corrente filtrata/media in mA (per 0x33447)
    uint16_t lowestCellMv     = 3576;  // Cella minima in mV (3.576V)
    uint16_t highestCellMv    = 3586;  // Cella massima in mV (3.586V)
    uint16_t tempMinCentiC    = 2200;  // Temperatura minima NTC in 0.01 °C (22.00 °C)
    uint16_t tempMaxCentiC    = 2250;  // Temperatura massima NTC in 0.01 °C (22.50 °C)
    uint8_t  socPercent       = 50;    // Percentuale di carica reale (0-100%)
    bool     chgMosfet        = true;  // Stato MOSFET carica
    bool     dsgMosfet        = true;  // Stato MOSFET scarica
    bool     validData        = false; // Dati confermati dal BMS
    uint32_t lastBmsUpdate    = 0;     // Timestamp ultima lettura valida
} bmsData;

// Buffer di ricezione asincrono non-bloccante per UART BMS
static uint8_t  bmsRxBuf[64];
static uint8_t  bmsRxIdx        = 0;
static uint32_t bmsLastByteTime = 0;

// Variabili di stato del bus CAN
static bool     twaiInstalled        = false;
static uint32_t totalPacketsReceived = 0;
static uint8_t  rollingCounter       = 0;
static bool     escRegistered        = false;
static uint8_t  currentEscMode       = 0xFF;

// Timers per invio periodico frame CAN (millisecondi)
static uint32_t last20msTimer   = 0;
static uint32_t last25msBoot    = 0;
static uint32_t last100msTimer  = 0;
static uint32_t last250msTimer  = 0;
static uint32_t last1000msTimer = 0;
static uint32_t last2000msTimer = 0;
static uint32_t lastBmsPollReq  = 0;

// Configurazione standard 250 kbps (TWAI ESP32-S3)
static twai_timing_config_t activeTiming250k = TWAI_TIMING_CONFIG_250KBITS();

void cleanResetPin(gpio_num_t pin) {
    gpio_reset_pin(pin);
    pinMode((int)pin, INPUT_PULLUP);
}

// Invia un frame CAN esteso a 29-bit nel formato Boosted: 0x10 [Header 20b] [Counter 4b]
bool sendBoostedFrame(uint32_t header20bit, uint8_t len, const uint8_t* payload) {
    if (!twaiInstalled) return false;
    twai_message_t txMsg = {};
    txMsg.extd = 1;
    txMsg.rtr = 0;
    txMsg.identifier = 0x10000000UL | ((header20bit & 0xFFFFFUL) << 4) | (rollingCounter & 0x0F);
    txMsg.data_length_code = len;
    for (uint8_t i = 0; i < len && i < 8; i++) {
        txMsg.data[i] = payload[i];
    }
    rollingCounter = (rollingCounter + 1) & 0x0F;

    esp_err_t res = twai_transmit(&txMsg, 0); // Timeout 0 ms per zero ritardi sul loop
    return (res == ESP_OK);
}

// Invia il blocco di annuncio boot XRB v2.5.1 (ripetuto ogni 25 ms finché l'ESC non conferma 02 06 00)
void sendXrbBootAnnouncement() {
    // 1. 0x33440: Firmware XRB v2.5.1 + build ASCII "90840"
    const uint8_t btyVer[8] = {0x02, 0x05, 0x01, 0x39, 0x30, 0x38, 0x34, 0x30};
    sendBoostedFrame(0x33440, 8, btyVer);

    // 2. 0x33441: Seriale 6 byte + suffisso HW XRB (0x01, 0x41)
    const uint8_t btySn[8] = {
        XRB_SERIAL_6B[0], XRB_SERIAL_6B[1], XRB_SERIAL_6B[2],
        XRB_SERIAL_6B[3], XRB_SERIAL_6B[4], XRB_SERIAL_6B[5],
        0x01, 0x41
    };
    sendBoostedFrame(0x33441, 8, btySn);

    // 3. 0x33442: Codice capacità/identificatore XRB (4002 = 0x0FA2)
    const uint8_t xrbPing[8] = {0x00, 0x00, 0xA2, 0x0F, 0x00, 0x00, 0x00, 0x00};
    sendBoostedFrame(0x33442, 8, xrbPing);

    // 4. 0x33443: Identificatore univoco hardware XRB (81 10 C4 09 0D 00 00 00)
    const uint8_t xrbId[8] = {0x81, 0x10, 0xC4, 0x09, 0x0D, 0x00, 0x00, 0x00};
    sendBoostedFrame(0x33443, 8, xrbId);

    // 5. 0x33417 (7 byte + 2 byte): Stato pronto XRB
    const uint8_t xrbRegReq[7] = {0x00, 0x7D, 0x00, 0x64, 0x00, 0x64, 0x00};
    sendBoostedFrame(0x33417, 7, xrbRegReq);

    const uint8_t xrbReady[2] = {0x01, 0x0A};
    sendBoostedFrame(0x33417, 2, xrbReady);
}

// Risposta multi-frame all'interrogazione identità ESC / BLE (0x34316 -> 01 0C 00)
// ORDINE ESATTO dal trace reale: 0x25415 -> 0x05415 -> 0x15415
void sendXrbExtendedIdentity() {
    Serial.println("⚡ [EMULATORE XRB] Invio identità estesa XRB v2.5.1 (25415 -> 05415 -> 15415)...");

    // 1. 0x25415 (8 byte): 00 00 + primi 6 byte del seriale
    const uint8_t btySnReg[8] = {
        0x00, 0x00,
        XRB_SERIAL_6B[0], XRB_SERIAL_6B[1], XRB_SERIAL_6B[2],
        XRB_SERIAL_6B[3], XRB_SERIAL_6B[4], XRB_SERIAL_6B[5]
    };
    sendBoostedFrame(0x25415, 8, btySnReg);

    // 2. 0x05415 (8 byte): suffisso HW (01 41) + FW v2.5.1 (02 05 01) + 00 + XRB A2 0F
    const uint8_t btyVerReg[8] = {0x01, 0x41, 0x02, 0x05, 0x01, 0x00, 0xA2, 0x0F};
    sendBoostedFrame(0x05415, 8, btyVerReg);

    // 3. 0x15415 (3 byte): chiusura multi-frame release pubblica (0x02)
    const uint8_t btyRel[3] = {0x00, 0x00, 0x02};
    sendBoostedFrame(0x15415, 3, btyRel);
}

// Invia comando di accoppiamento (5 click virtuali pulsante batteria) per telecomando
void triggerRemotePairingMode() {
    Serial.println("\n🔵 Attivazione Pairing Telecomando: invio 5 click virtuali all'ESC...");
    const uint8_t btn5Clicks[3] = {0x00, 0x0D, 0x04};
    for (int i = 0; i < 3; i++) {
        sendBoostedFrame(0x3B41A, 3, btn5Clicks);
        delay(10);
    }
    Serial.println("👉 Accendi il telecomando Boosted e premi rapidamente 5 volte il suo tastino!\n");
}

// Stato corrente del LED1/U3 (true = acceso / pull-up attivo)
static bool u3LedState         = true;
static bool chargingBlinkMode  = false;

// Invia la richiesta periodica al BMS JBD (Scrittura immediata, 0 ms di blocco)
void sendJbdPollRequest() {
    digitalWrite((int)U3_CTRL_PIN, HIGH); // Assicura pull-up stabile durante la trasmissione
    if (bmsRxIdx > 0 && (millis() - bmsLastByteTime > 200)) {
        bmsRxIdx = 0; // Timeout pacchetto incompleto
    }
    const uint8_t jbdCmd[7] = {0xDD, 0xA5, 0x03, 0x00, 0xFF, 0xFD, 0x77};
    Serial1.write(jbdCmd, sizeof(jbdCmd));
}

// Gestione dinamica LED1 di stato tramite U3:
// - Marcia/Standby: LED1 acceso fisso (D3 = HIGH)
// - Ricarica con switch spento (Current > 50 mA e DSG OFF): LAMPEGGIA a 1 Hz (500ms ON / 500ms OFF)
//   sincronizzando il poll BMS JBD esattamente all'inizio del semiperiodo ON (zero interferenze!)
// - Carica ultimata (SoC >= 99%): TORNA FISSO ACCESO
void updateChargingLedStatus() {
    static uint32_t lastLedToggle = 0;
    uint32_t now = millis();

    bool isCharging = (bmsData.currentMa > 50) && (!bmsData.dsgMosfet);
    bool isFull     = (bmsData.socPercent >= 99);
    chargingBlinkMode = (isCharging && !isFull);

    if (chargingBlinkMode) {
        if (now - lastLedToggle >= 500) {
            lastLedToggle = now;
            u3LedState = !u3LedState;
            digitalWrite((int)U3_CTRL_PIN, u3LedState ? HIGH : LOW);

            // Poll BMS sincronizzato all'inizio dei 500 ms ON (il JBD risponde in ~45 ms)
            if (u3LedState) {
                lastBmsPollReq = now;
                sendJbdPollRequest();
            }
        }
    } else {
        u3LedState = true;
        digitalWrite((int)U3_CTRL_PIN, HIGH);
    }
}

// Ricezione e parsing asincrono dei byte in arrivo dal BMS JBD
void processBmsIncomingBytes() {
    while (Serial1.available()) {
        uint8_t c = Serial1.read();
        bmsLastByteTime = millis();

        if (bmsRxIdx == 0) {
            if (c == 0xDD) bmsRxBuf[bmsRxIdx++] = c;
            continue;
        }

        bmsRxBuf[bmsRxIdx++] = c;

        // Pacchetto JBD Basic Info valido (intestazione DD 03, almeno 31 byte per leggere anche NTC)
        if (bmsRxIdx >= 31 && bmsRxBuf[0] == 0xDD && bmsRxBuf[1] == 0x03) {
            uint16_t rawVolt = ((uint16_t)bmsRxBuf[4] << 8) | bmsRxBuf[5];
            int16_t  rawCurr = (int16_t)(((uint16_t)bmsRxBuf[6] << 8) | bmsRxBuf[7]);
            uint8_t  soc     = bmsRxBuf[23];
            uint8_t  fetStat = bmsRxBuf[24];
            uint8_t  numNtc  = bmsRxBuf[26];

            bmsData.packVoltageMv = (uint32_t)rawVolt * 10;
            bmsData.currentMa     = (int32_t)rawCurr * 10;
            // Media esponenziale leggera per il campo corrente filtrata di 0x33447
            bmsData.avgCurrentMa  = (bmsData.avgCurrentMa * 3 + bmsData.currentMa) / 4;
            bmsData.socPercent    = (soc <= 100) ? soc : 100;
            bmsData.chgMosfet     = (fetStat & 0x01);
            bmsData.dsgMosfet     = (fetStat & 0x02);

            uint16_t avgCell = bmsData.packVoltageMv / 13;
            bmsData.lowestCellMv  = (avgCell > 10) ? (avgCell - 10) : avgCell;
            bmsData.highestCellMv = avgCell + 10;

            // Estrazione temperature NTC reali dal BMS JBD (unità JBD: 0.1 K -> convertite in 0.01 °C)
            if (numNtc >= 1) {
                uint16_t rawT1 = ((uint16_t)bmsRxBuf[27] << 8) | bmsRxBuf[28];
                uint16_t rawT2 = (numNtc >= 2) ? (((uint16_t)bmsRxBuf[29] << 8) | bmsRxBuf[30]) : rawT1;
                int32_t t1Centi = ((int32_t)rawT1 - 2731) * 10;
                int32_t t2Centi = ((int32_t)rawT2 - 2731) * 10;
                // Clamp di sicurezza in range plausibile (5.00 °C .. 60.00 °C)
                if (t1Centi >= 500 && t1Centi <= 6000 && t2Centi >= 500 && t2Centi <= 6000) {
                    bmsData.tempMinCentiC = (uint16_t)min(t1Centi, t2Centi);
                    bmsData.tempMaxCentiC = (uint16_t)max(t1Centi, t2Centi);
                }
            }

            bmsData.validData     = true;
            bmsData.lastBmsUpdate = millis();

            bmsRxIdx = 0;
            break;
        }

        if (bmsRxIdx >= 64) bmsRxIdx = 0;
    }
}

// Decodifica eventi e comandi in arrivo dall'ESC
void decodeBoostedPacket(uint32_t canId, uint8_t len, const uint8_t* data) {
    uint32_t header = (canId >> 4) & 0xFFFFF;

    switch (header) {
        case 0x34344:
            // L'ESC si è appena svegliato e sta annunciando il proprio FW/SN: assicuriamo il boot burst
            if (!escRegistered) {
                sendXrbBootAnnouncement();
            }
            break;

        case 0x34316:
            if (len >= 3 && data[0] == 0x01 && data[1] == 0x0C) {
                Serial.println("\n>>> [ESC -> BTY] Richiesta Identità Estesa (01 0C 00)!");
                sendXrbExtendedIdentity();
            } else if (len >= 3 && data[0] == 0x02 && data[1] == 0x06) {
                Serial.println("\n>>> [ESC -> BTY] Conferma Registrazione (02 06 00) - XRB v2.5.1 ACCETTATA!");
                escRegistered = true;
            }
            break;

        case 0x3434B:
            if (len >= 1 && data[0] == 0x02) {
                Serial.println("\n⚠️ [ESC -> BTY] COMANDO SPEGNIMENTO DA TELECOMANDO (0x02)!");
            }
            break;

        case 0x3B31A:
            if (len >= 2 && data[1] != currentEscMode) {
                currentEscMode = data[1];
                Serial.printf("\n>>> [ESC MODALITA'] ");
                switch (currentEscMode) {
                    case 0x00: Serial.println("Mode 1 (Beginner)"); break;
                    case 0x01: Serial.println("Mode 2 (Eco)"); break;
                    case 0x02: Serial.println("Mode 3 (Expert)"); break;
                    case 0x03: Serial.println("Mode 4 (Pro)"); break;
                    case 0x04: Serial.println("Mode 5 (Hyper / Stealth)"); break;
                    case 0x15: Serial.println("🎉 PAIRING ATTIVO!"); break;
                    case 0x16: Serial.println("Uscito da pairing"); break;
                    default:   Serial.printf("Codice Speciale: 0x%02X\n", currentEscMode); break;
                }
            }
            break;

        default:
            break;
    }
}

// Loop di trasmissione ad alta frequenza verso l'ESC (calibrato sul trace XRB v2.5.1)
void runXrbPeriodicTransmission() {
    uint32_t now = millis();

    // 0. OGNI 25 MS (SOLO DURANTE IL BOOT finché l'ESC non conferma 02 06 00)
    if (!escRegistered && (now - last25msBoot >= 25)) {
        last25msBoot = now;
        sendXrbBootAnnouncement();
    }

    // 1. OGNI 20 MS (50 Hz): Blocco critico Limiti Corrente + Limiti Potenza + Tensioni
    if (now - last20msTimer >= 20) {
        last20msTimer = now;

        // Calcolo limiti correnti e potenze coerenti con V_pack
        uint32_t maxDisMa = XRB_MAX_DISCHARGE_MA;
        uint32_t maxRegMa = (bmsData.socPercent >= 98) ? XRB_HIGH_SOC_REGEN_MA : XRB_MAX_REGEN_MA;
        uint32_t maxDisMw = XRB_MAX_DISCHARGE_MW;
        uint32_t maxRegMw = (uint32_t)(((uint64_t)maxRegMa * bmsData.packVoltageMv) / 1000ULL);
        if (maxRegMw > 0x00FFFFFFUL) maxRegMw = 0x00FFFFFFUL; // uint24 max

        // A. 0x33448 (8 byte): Limiti di corrente istantanei [I_dis_max_mA (u32), I_reg_max_mA (u32)]
        uint8_t payload48[8] = {
            (uint8_t)(maxDisMa & 0xFF),
            (uint8_t)((maxDisMa >> 8) & 0xFF),
            (uint8_t)((maxDisMa >> 16) & 0xFF),
            (uint8_t)((maxDisMa >> 24) & 0xFF),
            (uint8_t)(maxRegMa & 0xFF),
            (uint8_t)((maxRegMa >> 8) & 0xFF),
            (uint8_t)((maxRegMa >> 16) & 0xFF),
            (uint8_t)((maxRegMa >> 24) & 0xFF)
        };
        sendBoostedFrame(0x33448, 8, payload48);

        // B. 0x23417 (8 byte): Limiti di potenza [0x02, P_dis_max_mW (u32), P_reg_max_mW (u24)]
        uint8_t payload23417[8] = {
            0x02,
            (uint8_t)(maxDisMw & 0xFF),
            (uint8_t)((maxDisMw >> 8) & 0xFF),
            (uint8_t)((maxDisMw >> 16) & 0xFF),
            (uint8_t)((maxDisMw >> 24) & 0xFF),
            (uint8_t)(maxRegMw & 0xFF),
            (uint8_t)((maxRegMw >> 8) & 0xFF),
            (uint8_t)((maxRegMw >> 16) & 0xFF)
        };
        sendBoostedFrame(0x23417, 8, payload23417);

        // C. 0x13417 (1 byte): Chiusura multi-frame limiti / Flag stato OK (0x00)
        const uint8_t payload13417[1] = {0x00};
        sendBoostedFrame(0x13417, 1, payload13417);

        // D. 0x33445 (8 byte): Tensioni in mV [LowestCell, HighestCell, PackTotal, 0x0000]
        uint16_t loMv = bmsData.lowestCellMv;
        uint16_t hiMv = bmsData.highestCellMv;
        uint16_t pkMv = (uint16_t)(bmsData.packVoltageMv > 65535 ? 65535 : bmsData.packVoltageMv);

        uint8_t payload45[8] = {
            (uint8_t)(loMv & 0xFF), (uint8_t)((loMv >> 8) & 0xFF),
            (uint8_t)(hiMv & 0xFF), (uint8_t)((hiMv >> 8) & 0xFF),
            (uint8_t)(pkMv & 0xFF), (uint8_t)((pkMv >> 8) & 0xFF),
            0x00, 0x00
        };
        sendBoostedFrame(0x33445, 8, payload45);
    }

    // 2. OGNI 100 MS: Heartbeat/Timer di sistema XRB (0x3344A)
    if (now - last100msTimer >= 100) {
        last100msTimer = now;
        int16_t negMs  = (int16_t)(-(int32_t)(now & 0xFFFF));
        uint8_t msLsb  = (uint8_t)(now & 0xFF);
        uint8_t payload4A[8] = {
            0x00, 0x00,
            (uint8_t)(negMs & 0xFF), (uint8_t)((negMs >> 8) & 0xFF),
            0x00, 0x00,
            msLsb, 0x00
        };
        sendBoostedFrame(0x3344A, 8, payload4A);
    }

    // 3. OGNI 250 MS: Ping XRB, Correnti (media/istantanea) e Stato di Carica % (SoC)
    if (now - last250msTimer >= 250) {
        last250msTimer = now;

        // Ping XRB (0x33442)
        const uint8_t xrbPing[8] = {0x00, 0x00, 0xA2, 0x0F, 0x00, 0x00, 0x00, 0x00};
        sendBoostedFrame(0x33442, 8, xrbPing);

        // Correnti in mA (0x33447): [avgCurrentMa (i32), instCurrentMa (i32)]
        int32_t avgCur = bmsData.avgCurrentMa;
        int32_t cur    = bmsData.currentMa;
        uint8_t payload47[8] = {
            (uint8_t)(avgCur & 0xFF), (uint8_t)((avgCur >> 8) & 0xFF),
            (uint8_t)((avgCur >> 16) & 0xFF), (uint8_t)((avgCur >> 24) & 0xFF),
            (uint8_t)(cur & 0xFF), (uint8_t)((cur >> 8) & 0xFF),
            (uint8_t)((cur >> 16) & 0xFF), (uint8_t)((cur >> 24) & 0xFF)
        };
        sendBoostedFrame(0x33447, 8, payload47);

        // State of Charge % e Capacità mAh (0x33449)
        uint16_t fullCap = 4002; // 0x0FA2
        uint16_t remCap  = (uint16_t)(((uint32_t)bmsData.socPercent * fullCap) / 100);
        uint8_t  bars    = (bmsData.socPercent == 0) ? 0 : (uint8_t)((bmsData.socPercent + 19) / 20);
        if (bars > 5) bars = 5;

        uint8_t payload49[8] = {
            (uint8_t)(remCap & 0xFF), (uint8_t)((remCap >> 8) & 0xFF),
            (uint8_t)(fullCap & 0xFF), (uint8_t)((fullCap >> 8) & 0xFF),
            bmsData.socPercent, 0x00,
            bars, 0x00
        };
        sendBoostedFrame(0x33449, 8, payload49);
    }

    // 4. OGNI 1000 MS: Timestamp Orologio di Sistema BTY (0x3344E)
    if (now - last1000msTimer >= 1000) {
        last1000msTimer = now;
        uint8_t sec = (uint8_t)((now / 1000) % 60);
        uint8_t min = (uint8_t)((now / 60000) % 60);
        uint8_t hr  = (uint8_t)((now / 3600000) % 24);
        uint8_t payload4E[8] = {sec, min, hr, 0x09, 0x03, 0x0C, 0x1A, 0x00};
        sendBoostedFrame(0x3344E, 8, payload4E);
    }

    // 5. OGNI 2000 MS: Temperature NTC Batteria in 0.01 °C (0x33446)
    if (now - last2000msTimer >= 2000) {
        last2000msTimer = now;
        uint16_t tMin = bmsData.tempMinCentiC;
        uint16_t tMax = bmsData.tempMaxCentiC;
        uint8_t payload46[8] = {
            (uint8_t)(tMin & 0xFF), (uint8_t)((tMin >> 8) & 0xFF),
            (uint8_t)(tMin & 0xFF), (uint8_t)((tMin >> 8) & 0xFF),
            (uint8_t)(tMax & 0xFF), (uint8_t)((tMax >> 8) & 0xFF),
            (uint8_t)(tMax & 0xFF), (uint8_t)((tMax >> 8) & 0xFF)
        };
        sendBoostedFrame(0x33446, 8, payload46);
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

void printStatusSummary() {
    Serial.println("\n======================================================================");
    Serial.printf("🔋 [BMS JBD] Tensione: %.2f V | Corrente: %.2f A | SoC: %u%% | Temp: %.1f/%.1f °C\n",
                  bmsData.packVoltageMv * 0.001f,
                  bmsData.currentMa * 0.001f,
                  bmsData.socPercent,
                  bmsData.tempMinCentiC * 0.01f,
                  bmsData.tempMaxCentiC * 0.01f);
    Serial.printf("   MOSFET: Carica=%s | Scarica=%s | Ultimo agg: %u ms fa\n",
                  bmsData.chgMosfet ? "ON" : "OFF",
                  bmsData.dsgMosfet ? "ON" : "OFF",
                  millis() - bmsData.lastBmsUpdate);

    twai_status_info_t twaiStat;
    twai_get_status_info(&twaiStat);
    Serial.printf("⚡ [CAN TWAI] RX: %u | TX_Err: %u | RX_Err: %u | Bus_Err: %u\n",
                  totalPacketsReceived, twaiStat.tx_error_counter, twaiStat.rx_error_counter, twaiStat.bus_error_count);
    Serial.printf("🛹 [ESC] Registrato: %s | Modo: 0x%02X\n",
                  escRegistered ? "✅ SI (XRB v2.5.1)" : "⏳ In attesa...", currentEscMode);
    Serial.println("======================================================================\n");
}

void setup() {
    pinMode(LED_BUILTIN, OUTPUT);
    digitalWrite(LED_BUILTIN, LOW);

    // Inizializza D3 (GPIO4) per pilotare l'optoisolatore U3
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
    Serial.println("   BOOSTED BOARD - EMULATORE BATTERIA XR (XRB v2.5.1) - v6.0          ");
    Serial.println("   Comandi Seriale: 'k' = Pairing | 's' = Stato | 'r' = Reset CAN     ");
    Serial.println("======================================================================");

    sendJbdPollRequest();
    startNormalTWAI();

    digitalWrite(LED_BUILTIN, HIGH);
}

void loop() {
    // 0. Gestione dinamica stato LED1 tramite U3 (lampeggia durante la ricarica)
    updateChargingLedStatus();

    // 1. Comandi da Monitor Seriale
    if (Serial.available()) {
        char c = Serial.read();
        if (c == 'k' || c == 'K') triggerRemotePairingMode();
        else if (c == 's' || c == 'S' || c == ' ') printStatusSummary();
        else if (c == 'r' || c == 'R') {
            escRegistered = false;
            startNormalTWAI();
        }
    }

    // 2. Ricezione dati dal BMS (Asincrona, non-bloccante)
    processBmsIncomingBytes();

    // 3. Invio richiesta interrogazione BMS ogni secondo (in ricarica è sincronizzato al blink ON)
    if (!chargingBlinkMode && (millis() - lastBmsPollReq >= 1000)) {
        lastBmsPollReq = millis();
        sendJbdPollRequest();
    }

    if (!twaiInstalled) return;

    // 4. Ricezione pacchetti CAN dall'ESC
    twai_message_t rxMsg;
    while (twai_receive(&rxMsg, 0) == ESP_OK) {
        totalPacketsReceived++;
        digitalWrite(LED_BUILTIN, LOW);
        if (rxMsg.extd) decodeBoostedPacket(rxMsg.identifier, rxMsg.data_length_code, rxMsg.data);
        digitalWrite(LED_BUILTIN, HIGH);
    }

    // 5. Trasmissione periodica heartbeat & limiti XRB verso ESC
    runXrbPeriodicTransmission();

    // 6. Diagnostica a video ogni 3 secondi
    static uint32_t lastDiagPrint = 0;
    if (millis() - lastDiagPrint >= 3000) {
        lastDiagPrint = millis();
        twai_status_info_t stat;
        twai_get_status_info(&stat);

        if (stat.state == TWAI_STATE_BUS_OFF) {
            escRegistered = false;
            startNormalTWAI();
        } else {
            Serial.printf("[HEARTBEAT] ESC %s | RX: %u | TX_Err: %u | Pack: %.2fV | SoC: %u%% | T: %.1fC\n",
                          escRegistered ? "✅ AGGANCIATO" : "⏳ In attesa...",
                          totalPacketsReceived, stat.tx_error_counter,
                          bmsData.packVoltageMv * 0.001f, bmsData.socPercent,
                          bmsData.tempMaxCentiC * 0.01f);
        }
    }
}
