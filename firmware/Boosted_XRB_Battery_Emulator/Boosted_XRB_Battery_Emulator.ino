/*
 * ====================================================================================================
 *   BOOSTED BOARD - EMULATORE BATTERIA EXTENDED RANGE (XRB v2.5.1) + JBD BMS — v0.6.4
 * ====================================================================================================
 *   Piattaforma: Seeed Studio XIAO ESP32-S3 (Xtensa Dual-Core 240MHz)
 *   Target: Boosted Board ESC (v2.1.9+ / v2.3.3 / v3.3.2) con Batteria Custom 13S2P & JBD SP14S004
 *   Autore: Marco Bruzzone Sorasio +393480937163 marco.sorasio@gmail.com
 *   Licenza: Open Source / MIT - Progetto BOOSTED - SORA 0.2
 * ====================================================================================================
 *
 *   VERSIONE v0.6.4 (Operativa pulita — simulazioni LED spostate nello sketch di test hardware):
 *     - D3 (GPIO4) -> U3 fisso HIGH (pull-up BMS_RX sempre stabile con Zener 3.3V su BMS_RX/B-).
 *     - D4 (GPIO5) -> LED1 verde di stato (lato C-):
 *         * Solo USB / in attesa ESC:             SPENTO
 *         * ESC registrato XRB (non in carica):   VERDE FISSO
 *         * Carica (I > +100mA, isteresi +30mA):
 *             - SoC < 100%:                       LAMPEGGIO LENTO (1 Hz: 500/500 ms)
 *             - SoC == 100%, delta > 20 mV:       LAMPEGGIO RAPIDO (~3.3 Hz: 150/150 ms)
 *             - SoC == 100%, delta <= 20 mV:      VERDE FISSO (isteresi 20/28 mV)
 *     - Lettura reale 13 celle JBD (cmd 0x04 alternato a 0x03) con checksum verificato.
 *     - Limiti motori CAN (35 A / 1350 W) sempre invariati in sicurezza (zero blocchi motori).
 * ====================================================================================================
 */

#include <Arduino.h>
#include "driver/twai.h"
#include "driver/gpio.h"

// Definizione Pin Hardware (PCB BOOSTED - SORA 0.2 con modifica Zener 3.3V + LED1 su D4)
#define CAN_TX_PIN     GPIO_NUM_2   // D1 sullo XIAO -> CTX su SN65HVD230 (MCU-230)
#define CAN_RX_PIN     GPIO_NUM_3   // D2 sullo XIAO -> CRX su SN65HVD230 (MCU-230)
#define U3_CTRL_PIN    GPIO_NUM_4   // D3 sullo XIAO (GPIO4) -> Anodo U3 PC817 (fisso HIGH: pull-up BMS)
#define STATUS_LED_PIN GPIO_NUM_5   // D4 sullo XIAO (GPIO5) -> R 220-330 Ohm -> LED1 verde -> GND (C-)
#define BMS_TX_PIN     43           // D6 sullo XIAO -> Catodo U2 PC817 (TX verso BMS RX)
#define BMS_RX_PIN     44           // D7 sullo XIAO -> Emettitore U1 PC817 (RX da BMS TX)

#ifndef LED_BUILTIN
#define LED_BUILTIN    21           // LED giallo integrato XIAO ESP32-S3 (attivo LOW)
#endif

// Soglie con isteresi per stato di carica e bilanciamento (solo LED1 su D4)
static const int32_t  CHG_ENTER_CURRENT_MA  = 100; // Entra in stato carica LED se I > +100 mA
static const int32_t  CHG_EXIT_CURRENT_MA   = 30;  // Esce da stato carica LED se I < +30 mA
static const uint16_t BALANCE_OK_MAX_MV     = 20;  // Considerata bilanciata se delta <= 20 mV
static const uint16_t BALANCE_UNBAL_MIN_MV  = 28;  // Torna in bilanciamento solo se delta >= 28 mV

// Seriale univoco batteria (6 byte) — seguito sempre dal suffisso HW XRB {0x01, 0x41}
static const uint8_t XRB_SERIAL_6B[6] = {0x49, 0x54, 0x53, 0x4F, 0x52, 0x41}; // "ITSORA"

// Limiti elettrici XRB nominali (verificati da trace reale XRB v2.5.1 — SEMPRE attivi in sicurezza)
static const uint32_t XRB_MAX_DISCHARGE_MA  = 35000;    // 35.0 A max scarica
static const uint32_t XRB_MAX_DISCHARGE_MW  = 1350000;  // 1350 W max scarica
static const uint32_t XRB_MAX_REGEN_MA      = 20000;    // 20.0 A max rigenerazione (normale)
static const uint32_t XRB_HIGH_SOC_REGEN_MA = 7500;     // 7.5 A rigenerazione ridotta se SoC >= 98%

// Stati possibili del LED1 di stato su D4
enum LedStatusMode : uint8_t {
    LED_MODE_OFF_IDLE = 0,         // Solo USB / in attesa ESC -> SPENTO
    LED_MODE_RIDE_ESC_OK,          // ESC registrato XRB (non in carica) -> VERDE FISSO
    LED_MODE_CHG_CHARGING,         // Corrente positiva (carica < 100%) -> LAMPEGGIO LENTO (500/500 ms)
    LED_MODE_CHG_BALANCING,        // Corrente positiva, 100%, delta > soglia -> LAMPEGGIO RAPIDO (150/150 ms)
    LED_MODE_CHG_FULL_BALANCED     // Corrente positiva, 100% e bilanciata -> VERDE FISSO
};

static LedStatusMode lastLedMode      = LED_MODE_OFF_IDLE;
static bool          ledModeInit      = false;
static bool          ledChargingLatch = false; // Isteresi corrente carica (solo LED1)
static bool          cellsBalancedLat = false; // Isteresi bilanciamento celle (20/28 mV)

// Struttura Telemetria Batteria condivisa
struct BatteryTelemetry {
    uint32_t packVoltageMv    = 46500; // Valore di avvio prudenziale (46.50V)
    int32_t  currentMa        = 0;     // Corrente istantanea in mA (negativo = scarica, positivo = carica)
    int32_t  avgCurrentMa     = 0;     // Corrente filtrata/media in mA (per 0x33447)
    uint16_t lowestCellMv     = 3576;  // Cella minima reale in mV (da JBD cmd 0x04)
    uint16_t highestCellMv    = 3586;  // Cella massima reale in mV (da JBD cmd 0x04)
    uint16_t cellDeltaMv      = 999;   // Differenza (highestCellMv - lowestCellMv) in mV
    uint8_t  numCells         = 13;    // Numero serie lette dal BMS
    uint16_t tempMinCentiC    = 2200;  // Temperatura minima NTC in 0.01 °C (22.00 °C)
    uint16_t tempMaxCentiC    = 2250;  // Temperatura massima NTC in 0.01 °C (22.50 °C)
    uint8_t  socPercent       = 50;    // Percentuale di carica reale (0-100%)
    bool     chgMosfet        = true;  // Stato MOSFET carica
    bool     dsgMosfet        = true;  // Stato MOSFET scarica
    bool     validData        = false; // Dati Basic Info (0x03) confermati dal BMS
    bool     cellsValid       = false; // Tensioni singole celle (0x04) confermate dal BMS
    uint32_t lastBmsUpdate    = 0;     // Timestamp ultima lettura valida (0x03)
    uint32_t lastCellsUpdate  = 0;     // Timestamp ultima lettura celle (0x04)
} bmsData;

// Buffer di ricezione asincrono non-bloccante per UART BMS (gestisce sia 0x03 che 0x04)
static uint8_t  bmsRxBuf[64];
static uint8_t  bmsRxIdx        = 0;
static uint32_t bmsLastByteTime = 0;
static bool     pollCellsNext   = false; // Alterna 0x03 (Basic Info) e 0x04 (Cell Voltages)

// Variabili di stato del bus CAN
static bool     twaiInstalled        = false;
static uint32_t totalPacketsReceived = 0;
static uint8_t  rollingCounter       = 0;
static bool     escRegistered        = false;
static uint32_t lastRegistrationMs   = 0;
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

const char* ledModeName(LedStatusMode m) {
    switch (m) {
        case LED_MODE_OFF_IDLE:          return "SPENTO (solo USB / in attesa ESC)";
        case LED_MODE_RIDE_ESC_OK:       return "VERDE FISSO (ESC registrato XRB)";
        case LED_MODE_CHG_CHARGING:      return "LAMPEGGIO LENTO 1Hz (carica < 100%)";
        case LED_MODE_CHG_BALANCING:     return "LAMPEGGIO RAPIDO (100% in bilanciamento)";
        case LED_MODE_CHG_FULL_BALANCED: return "VERDE FISSO (100% e bilanciata!)";
        default:                         return "SCONOSCIUTO";
    }
}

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

    esp_err_t res = twai_transmit(&txMsg, 0);
    return (res == ESP_OK);
}

// Invia il blocco di annuncio boot XRB v2.5.1 (ripetuto ogni 25 ms finché l'ESC non conferma 02 06 00)
void sendXrbBootAnnouncement() {
    const uint8_t btyVer[8] = {0x02, 0x05, 0x01, 0x39, 0x30, 0x38, 0x34, 0x30};
    sendBoostedFrame(0x33440, 8, btyVer);

    const uint8_t btySn[8] = {
        XRB_SERIAL_6B[0], XRB_SERIAL_6B[1], XRB_SERIAL_6B[2],
        XRB_SERIAL_6B[3], XRB_SERIAL_6B[4], XRB_SERIAL_6B[5],
        0x01, 0x41
    };
    sendBoostedFrame(0x33441, 8, btySn);

    const uint8_t xrbPing[8] = {0x00, 0x00, 0xA2, 0x0F, 0x00, 0x00, 0x00, 0x00};
    sendBoostedFrame(0x33442, 8, xrbPing);

    const uint8_t xrbId[8] = {0x81, 0x10, 0xC4, 0x09, 0x0D, 0x00, 0x00, 0x00};
    sendBoostedFrame(0x33443, 8, xrbId);

    const uint8_t xrbRegReq[7] = {0x00, 0x7D, 0x00, 0x64, 0x00, 0x64, 0x00};
    sendBoostedFrame(0x33417, 7, xrbRegReq);

    const uint8_t xrbReady[2] = {0x01, 0x0A};
    sendBoostedFrame(0x33417, 2, xrbReady);
}

// Risposta multi-frame all'interrogazione identità ESC / BLE (0x34316 -> 01 0C 00)
// ORDINE e spaziatura (~2 ms) dal trace reale: 0x25415 -> 0x05415 -> 0x15415
void sendXrbExtendedIdentity() {
    Serial.println("⚡ [EMULATORE XRB] Invio identità estesa XRB v2.5.1 (25415 -> 05415 -> 15415)...");

    const uint8_t btySnReg[8] = {
        0x00, 0x00,
        XRB_SERIAL_6B[0], XRB_SERIAL_6B[1], XRB_SERIAL_6B[2],
        XRB_SERIAL_6B[3], XRB_SERIAL_6B[4], XRB_SERIAL_6B[5]
    };
    sendBoostedFrame(0x25415, 8, btySnReg);
    delay(2);

    const uint8_t btyVerReg[8] = {0x01, 0x41, 0x02, 0x05, 0x01, 0x00, 0xA2, 0x0F};
    sendBoostedFrame(0x05415, 8, btyVerReg);
    delay(2);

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

// Calcola lo stato logico corrente di LED1 (solo dati reali BMS / ESC)
LedStatusMode computeLedStatusMode() {
    // Aggiornamento isteresi corrente di carica (solo LED1, non influenza mai il CAN!)
    if (bmsData.validData) {
        if (!ledChargingLatch && bmsData.currentMa > CHG_ENTER_CURRENT_MA) {
            ledChargingLatch = true;
        } else if (ledChargingLatch && bmsData.currentMa < CHG_EXIT_CURRENT_MA) {
            ledChargingLatch = false;
        }
    } else {
        ledChargingLatch = false;
    }

    // Aggiornamento isteresi bilanciamento celle (20 mV / 28 mV)
    if (bmsData.cellsValid) {
        if (!cellsBalancedLat && bmsData.cellDeltaMv <= BALANCE_OK_MAX_MV) {
            cellsBalancedLat = true;
        } else if (cellsBalancedLat && bmsData.cellDeltaMv >= BALANCE_UNBAL_MIN_MV) {
            cellsBalancedLat = false;
        }
    } else {
        cellsBalancedLat = false;
    }

    // 1. Se corrente positiva in ingresso (carica attiva)
    if (ledChargingLatch) {
        if (bmsData.socPercent < 100) {
            return LED_MODE_CHG_CHARGING;
        }
        return cellsBalancedLat ? LED_MODE_CHG_FULL_BALANCED : LED_MODE_CHG_BALANCING;
    }

    // 2. Non in carica: verde fisso SOLO se l'ESC si è registrato (da sola USB resta SPENTO)
    return escRegistered ? LED_MODE_RIDE_ESC_OK : LED_MODE_OFF_IDLE;
}

// Pilota fisicamente LED1 su D4 (GPIO5) in base alla macchina a stati
void updateStatusLed() {
    static uint32_t lastLedToggle = 0;
    static bool     ledPinHigh    = false;
    uint32_t now = millis();

    LedStatusMode mode = computeLedStatusMode();

    if (!ledModeInit || mode != lastLedMode) {
        ledModeInit   = true;
        lastLedMode   = mode;
        lastLedToggle = now;
        Serial.printf("💡 [LED1 D4] %s\n", ledModeName(mode));
    }

    switch (mode) {
        case LED_MODE_OFF_IDLE:
            ledPinHigh = false;
            digitalWrite((int)STATUS_LED_PIN, LOW);
            break;

        case LED_MODE_RIDE_ESC_OK:
        case LED_MODE_CHG_FULL_BALANCED:
            ledPinHigh = true;
            digitalWrite((int)STATUS_LED_PIN, HIGH);
            break;

        case LED_MODE_CHG_CHARGING:
            // Lampeggio lento 1 Hz (500 ms ON / 500 ms OFF)
            if (now - lastLedToggle >= 500) {
                lastLedToggle = now;
                ledPinHigh = !ledPinHigh;
                digitalWrite((int)STATUS_LED_PIN, ledPinHigh ? HIGH : LOW);
            }
            break;

        case LED_MODE_CHG_BALANCING:
            // Lampeggio rapido ~3.3 Hz (150 ms ON / 150 ms OFF)
            if (now - lastLedToggle >= 150) {
                lastLedToggle = now;
                ledPinHigh = !ledPinHigh;
                digitalWrite((int)STATUS_LED_PIN, ledPinHigh ? HIGH : LOW);
            }
            break;
    }
}

// Invia la richiesta periodica al BMS JBD alternando 0x03 (Basic Info) e 0x04 (Cell Voltages)
void sendJbdPollRequest() {
    if (bmsRxIdx > 0 && (millis() - bmsLastByteTime > 200)) {
        bmsRxIdx = 0;
    }

    if (!pollCellsNext) {
        const uint8_t jbdCmd03[7] = {0xDD, 0xA5, 0x03, 0x00, 0xFF, 0xFD, 0x77};
        Serial1.write(jbdCmd03, sizeof(jbdCmd03));
    } else {
        const uint8_t jbdCmd04[7] = {0xDD, 0xA5, 0x04, 0x00, 0xFF, 0xFC, 0x77};
        Serial1.write(jbdCmd04, sizeof(jbdCmd04));
    }
    pollCellsNext = !pollCellsNext;
}

// Verifica checksum JBD (somma byte [2..3+len], complemento a 2 su 16 bit)
bool verifyJbdChecksum(const uint8_t* buf, uint8_t dataLen) {
    uint16_t sum = 0;
    for (uint8_t i = 2; i < 4 + dataLen; i++) {
        sum += buf[i];
    }
    uint16_t calc  = (uint16_t)(0x10000UL - sum);
    uint16_t rxChk = ((uint16_t)buf[4 + dataLen] << 8) | buf[5 + dataLen];
    return (calc == rxChk) && (buf[6 + dataLen] == 0x77);
}

// Ricezione e parsing asincrono dei byte in arrivo dal BMS JBD (comandi 0x03 e 0x04)
void processBmsIncomingBytes() {
    while (Serial1.available()) {
        uint8_t c = Serial1.read();
        bmsLastByteTime = millis();

        if (bmsRxIdx == 0) {
            if (c == 0xDD) bmsRxBuf[bmsRxIdx++] = c;
            continue;
        }

        bmsRxBuf[bmsRxIdx++] = c;

        if (bmsRxIdx >= 4) {
            uint8_t cmd      = bmsRxBuf[1];
            uint8_t status   = bmsRxBuf[2];
            uint8_t dataLen  = bmsRxBuf[3];
            uint8_t totalLen = 4 + dataLen + 3;

            if (totalLen > sizeof(bmsRxBuf) || status != 0x00 || (cmd != 0x03 && cmd != 0x04)) {
                bmsRxIdx = 0;
                continue;
            }

            if (bmsRxIdx >= totalLen) {
                if (verifyJbdChecksum(bmsRxBuf, dataLen)) {
                    if (cmd == 0x03 && dataLen >= 27) {
                        uint16_t rawVolt = ((uint16_t)bmsRxBuf[4] << 8) | bmsRxBuf[5];
                        int16_t  rawCurr = (int16_t)(((uint16_t)bmsRxBuf[6] << 8) | bmsRxBuf[7]);
                        uint8_t  soc     = bmsRxBuf[23];
                        uint8_t  fetStat = bmsRxBuf[24];
                        uint8_t  numNtc  = bmsRxBuf[26];

                        bmsData.packVoltageMv = (uint32_t)rawVolt * 10;
                        bmsData.currentMa     = (int32_t)rawCurr * 10;
                        bmsData.avgCurrentMa  = (bmsData.avgCurrentMa * 3 + bmsData.currentMa) / 4;
                        bmsData.socPercent    = (soc <= 100) ? soc : 100;
                        bmsData.chgMosfet     = (fetStat & 0x01);
                        bmsData.dsgMosfet     = (fetStat & 0x02);

                        if (!bmsData.cellsValid) {
                            uint16_t avgCell = bmsData.packVoltageMv / 13;
                            bmsData.lowestCellMv  = (avgCell > 10) ? (avgCell - 10) : avgCell;
                            bmsData.highestCellMv = avgCell + 10;
                        }

                        if (numNtc >= 1 && dataLen >= 25) {
                            uint16_t rawT1 = ((uint16_t)bmsRxBuf[27] << 8) | bmsRxBuf[28];
                            uint16_t rawT2 = (numNtc >= 2 && dataLen >= 27)
                                                 ? (((uint16_t)bmsRxBuf[29] << 8) | bmsRxBuf[30])
                                                 : rawT1;
                            int32_t t1Centi = ((int32_t)rawT1 - 2731) * 10;
                            int32_t t2Centi = ((int32_t)rawT2 - 2731) * 10;
                            if (t1Centi >= 500 && t1Centi <= 6000 && t2Centi >= 500 && t2Centi <= 6000) {
                                bmsData.tempMinCentiC = (uint16_t)min(t1Centi, t2Centi);
                                bmsData.tempMaxCentiC = (uint16_t)max(t1Centi, t2Centi);
                            }
                        }

                        bmsData.validData     = true;
                        bmsData.lastBmsUpdate = millis();
                    } else if (cmd == 0x04 && dataLen >= 2) {
                        uint8_t nCells = dataLen / 2;
                        uint16_t cMin = 65535;
                        uint16_t cMax = 0;
                        for (uint8_t i = 0; i < nCells; i++) {
                            uint16_t mv = ((uint16_t)bmsRxBuf[4 + i * 2] << 8) | bmsRxBuf[5 + i * 2];
                            if (mv < cMin) cMin = mv;
                            if (mv > cMax) cMax = mv;
                        }
                        if (cMin > 1500 && cMax < 5000 && cMax >= cMin) {
                            bmsData.numCells        = nCells;
                            bmsData.lowestCellMv    = cMin;
                            bmsData.highestCellMv   = cMax;
                            bmsData.cellDeltaMv     = cMax - cMin;
                            bmsData.cellsValid      = true;
                            bmsData.lastCellsUpdate = millis();
                        }
                    }
                }
                bmsRxIdx = 0;
                break;
            }
        }

        if (bmsRxIdx >= sizeof(bmsRxBuf)) bmsRxIdx = 0;
    }
}

// Decodifica eventi e comandi in arrivo dall'ESC
void decodeBoostedPacket(uint32_t canId, uint8_t len, const uint8_t* data) {
    uint32_t header = (canId >> 4) & 0xFFFFF;

    switch (header) {
        case 0x34344:
            if (!escRegistered || (millis() - lastRegistrationMs > 1500)) {
                escRegistered = false;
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
                lastRegistrationMs = millis();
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

        uint32_t maxDisMa = XRB_MAX_DISCHARGE_MA;
        uint32_t maxRegMa = (bmsData.socPercent >= 98) ? XRB_HIGH_SOC_REGEN_MA : XRB_MAX_REGEN_MA;
        uint32_t maxDisMw = XRB_MAX_DISCHARGE_MW;
        uint32_t maxRegMw = (uint32_t)(((uint64_t)maxRegMa * bmsData.packVoltageMv) / 1000ULL);
        if (maxRegMw > 0x00FFFFFFUL) maxRegMw = 0x00FFFFFFUL;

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

        const uint8_t payload13417[1] = {0x00};
        sendBoostedFrame(0x13417, 1, payload13417);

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

        const uint8_t xrbPing[8] = {0x00, 0x00, 0xA2, 0x0F, 0x00, 0x00, 0x00, 0x00};
        sendBoostedFrame(0x33442, 8, xrbPing);

        int32_t avgCur = bmsData.avgCurrentMa;
        int32_t cur    = bmsData.currentMa;
        uint8_t payload47[8] = {
            (uint8_t)(avgCur & 0xFF), (uint8_t)((avgCur >> 8) & 0xFF),
            (uint8_t)((avgCur >> 16) & 0xFF), (uint8_t)((avgCur >> 24) & 0xFF),
            (uint8_t)(cur & 0xFF), (uint8_t)((cur >> 8) & 0xFF),
            (uint8_t)((cur >> 16) & 0xFF), (uint8_t)((cur >> 24) & 0xFF)
        };
        sendBoostedFrame(0x33447, 8, payload47);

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

void printHelpMenu() {
    Serial.println("   Comandi Monitor Seriale (115200 baud):");
    Serial.println("     's' = Stato completo BMS / Celle / CAN / LED1");
    Serial.println("     'k' = Pairing telecomando (5 click virtuali)");
    Serial.println("     'r' = Reset bus CAN + rinegoziazione ESC");
    Serial.println("     'h' = Mostra nuovamente questa legenda");
}

void printStatusSummary() {
    LedStatusMode mode = computeLedStatusMode();

    Serial.println("\n======================================================================");
    Serial.printf("🔋 [BMS JBD] Dati validi: %s | Pack: %.2f V | I: %.2f A | SoC: %u%% | Temp: %.1f/%.1f °C\n",
                  bmsData.validData ? "SI" : "NO",
                  bmsData.packVoltageMv * 0.001f,
                  bmsData.currentMa * 0.001f,
                  bmsData.socPercent,
                  bmsData.tempMinCentiC * 0.01f,
                  bmsData.tempMaxCentiC * 0.01f);
    Serial.printf("   Celle (%uS, valide=%s): Min=%u mV | Max=%u mV | Delta=%u mV (%s, isteresi %u/%u mV)\n",
                  bmsData.numCells, bmsData.cellsValid ? "SI" : "NO",
                  bmsData.lowestCellMv, bmsData.highestCellMv, bmsData.cellDeltaMv,
                  cellsBalancedLat ? "BILANCIATE" : "NON BILANCIATE",
                  BALANCE_OK_MAX_MV, BALANCE_UNBAL_MIN_MV);
    Serial.printf("   MOSFET: CHG=%s | DSG=%s | Carica LED latch: %s\n",
                  bmsData.chgMosfet ? "ON" : "OFF",
                  bmsData.dsgMosfet ? "ON" : "OFF",
                  ledChargingLatch ? "SI" : "NO");
    Serial.printf("💡 [LED1 D4] Modo: %s\n", ledModeName(mode));

    twai_status_info_t twaiStat;
    twai_get_status_info(&twaiStat);
    Serial.printf("⚡ [CAN TWAI] RX: %u | TX_Err: %u | RX_Err: %u | Bus_Err: %u\n",
                  totalPacketsReceived, twaiStat.tx_error_counter, twaiStat.rx_error_counter, twaiStat.bus_error_count);
    Serial.printf("🛹 [ESC] Registrato: %s | Modo: 0x%02X\n",
                  escRegistered ? "SI (XRB v2.5.1)" : "In attesa...", currentEscMode);
    Serial.println("======================================================================\n");
}

void setup() {
    pinMode(LED_BUILTIN, OUTPUT);
    digitalWrite(LED_BUILTIN, LOW);

    // D3 (GPIO4): pilota U3 fisso HIGH per pull-up BMS_RX sempre attivo finché lo XIAO è acceso
    pinMode((int)U3_CTRL_PIN, OUTPUT);
    digitalWrite((int)U3_CTRL_PIN, HIGH);

    // D4 (GPIO5): parte SPENTO finché ESC o carica non lo attivano
    pinMode((int)STATUS_LED_PIN, OUTPUT);
    digitalWrite((int)STATUS_LED_PIN, LOW);

    Serial.begin(115200);
    uint32_t t0 = millis();
    while (!Serial && (millis() - t0 < 3000)) delay(10);
    delay(200);

    Serial1.begin(9600, SERIAL_8N1, BMS_RX_PIN, BMS_TX_PIN);
    gpio_pullup_dis(GPIO_NUM_44);
    gpio_pulldown_dis(GPIO_NUM_44);

    Serial.println("\n======================================================================");
    Serial.println("   BOOSTED BOARD - EMULATORE BATTERIA XR (XRB v2.5.1) - v0.6.4        ");
    Serial.println("======================================================================");
    printHelpMenu();
    Serial.println("======================================================================");

    sendJbdPollRequest();
    startNormalTWAI();

    digitalWrite(LED_BUILTIN, HIGH);
}

void loop() {
    // 0. Gestione LED1 verde di stato su D4 (GPIO5)
    updateStatusLed();

    // 1. Comandi da Monitor Seriale
    if (Serial.available()) {
        char c = Serial.read();
        if (c == 'k' || c == 'K') triggerRemotePairingMode();
        else if (c == 's' || c == 'S' || c == ' ') printStatusSummary();
        else if (c == 'h' || c == 'H' || c == '?') printHelpMenu();
        else if (c == 'r' || c == 'R') {
            escRegistered = false;
            startNormalTWAI();
        }
    }

    // 2. Ricezione dati dal BMS (Asincrona, non-bloccante — 0x03 Basic Info & 0x04 Cell Voltages)
    processBmsIncomingBytes();

    // 3. Interrogazione BMS ogni 500 ms (alterna 0x03 e 0x04 -> ciascuno aggiornato ogni 1 s)
    if (millis() - lastBmsPollReq >= 500) {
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
            Serial.printf("[HEARTBEAT] ESC:%s | BMS:%s | Pack:%.2fV | I:%.2fA | SoC:%u%% | dCelle:%umV | LED:%s\n",
                          escRegistered ? "OK" : "WAIT",
                          bmsData.validData ? "OK" : "NO",
                          bmsData.packVoltageMv * 0.001f,
                          bmsData.currentMa * 0.001f,
                          bmsData.socPercent,
                          bmsData.cellDeltaMv,
                          ledModeName(computeLedStatusMode()));
        }
    }
}
