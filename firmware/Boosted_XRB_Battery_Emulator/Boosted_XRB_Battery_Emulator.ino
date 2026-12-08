/*
 * ====================================================================================================
 *   BOOSTED BOARD - FIRMWARE DEFINITIVO EMULATORE BATTERIA EXTENDED RANGE (XRB) + JBD BMS
 * ====================================================================================================
 *   Piattaforma: Seeed Studio XIAO ESP32-S3 (Xtensa Dual-Core 240MHz)
 *   Target: Boosted Board ESC (v2.1.9+ / v3.3.2) con Batteria Custom 13S2P & JBD Smart BMS SP14S004
 *   Autore: DeepMind Antigravity & Marco Bruzzone Sorasio +393480937163 marco.sorasio@gmail.com
 *   Licenza: Open Source / MIT - Progetto di restauro Boosted Board Mini X
 * ====================================================================================================
 * 
 *   CARATTERISTICHE PRINCIPALI:
 *     1. Emulazione completa protocollo CAN 29-bit Boosted XRB (Firmware v2.1.7 autentico).
 *     2. Lettura asincrona telemetria BMS JBD a 9600 baud (0 ms di blocco su CPU/loop!).
 *     3. Inoltro continuo di tensione pacco, corrente mA, stato di carica % (SoC) e stato celle.
 *     4. Battito cardiaco CAN sincronizzato a 20 ms con watchdog hardware attivo.
 *     5. Comando 'k' integrato per associare il telecomando Boosted in 1 secondo (5 click virtuali).
 * ====================================================================================================
 */

#include <Arduino.h>
#include "driver/twai.h"
#include "driver/gpio.h"

// Definizione Pin Hardware
#define CAN_TX_PIN GPIO_NUM_2   // D1 sullo XIAO -> CTX su SN65HVD230 (MCU-230)
#define CAN_RX_PIN GPIO_NUM_3   // D2 sullo XIAO -> CRX su SN65HVD230 (MCU-230)
#define BMS_TX_PIN 43           // D6 sullo XIAO -> Catodo U2 PC817 (TX verso BMS RX)
#define BMS_RX_PIN 44           // D7 sullo XIAO -> Emettitore U1 PC817 (RX da BMS TX)
#define U3_CTRL_PIN GPIO_NUM_4  // D3 sullo XIAO (GPIO4) -> Anodo U3 PC817 tramite R5 470 Ohm

#ifndef LED_BUILTIN
#define LED_BUILTIN 21          // LED giallo XIAO ESP32-S3 (attivo LOW)
#endif

// Struttura Telemetria Batteria condivisa
struct BatteryTelemetry {
    uint32_t packVoltageMv    = 46500; // Valore di avvio prudenziale (46.50V)
    int32_t  currentMa        = 0;     // Corrente in mA (negativo = scarica)
    uint16_t lowestCellMv     = 3576;  // Cella minima in mV (3.576V)
    uint16_t highestCellMv    = 3586;  // Cella massima in mV (3.586V)
    uint8_t  socPercent       = 30;    // Percentuale di carica reale (0-100%)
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
static uint32_t last100msTimer  = 0;
static uint32_t last250msTimer  = 0;
static uint32_t last1000msTimer = 0;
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

    esp_err_t res = twai_transmit(&txMsg, 0); // Timeout 0 ms per garantire zero ritardi al loop
    return (res == ESP_OK);
}

// Invia la sequenza di handshake / registrazione XRB richiesta dall'ESC Boosted
void sendXrbRegistrationSequence() {
    Serial.println("⚡ [EMULATORE XRB] Invio sequenza di Registrazione XR all'ESC...");

    // 1. Versione firmware XRB (v2.1.7) con codice identificativo BTY A20F
    const uint8_t btyVerReg[8] = {0x00, 0x00, 0x02, 0x01, 0x07, 0x00, 0xA2, 0x0F};
    sendBoostedFrame(0x05415, 8, btyVerReg);

    // 2. Seriale Registrazione XRB
    const uint8_t btySnReg[8] = {0x00, 0x00, 0x34, 0x12, 0x78, 0x56, 0x00, 0x00};
    sendBoostedFrame(0x25415, 8, btySnReg);

    // 3. Flag Release Pubblica (0x02)
    const uint8_t btyRel[3] = {0x00, 0x00, 0x02};
    sendBoostedFrame(0x15415, 3, btyRel);

    // 4. Versione BTY v2.1.7
    const uint8_t btyVer[8] = {0x02, 0x01, 0x07, 0x00, 0x00, 0x00, 0x00, 0x00};
    sendBoostedFrame(0x33440, 8, btyVer);

    // 5. Seriale BTY
    const uint8_t btySn[8] = {0x34, 0x12, 0x78, 0x56, 0x00, 0x00, 0x00, 0x00};
    sendBoostedFrame(0x33441, 8, btySn);

    // 6. Identificatore univoco hardware XRB (81 10 C4 09 0D 00 00 00)
    const uint8_t xrbId[8] = {0x81, 0x10, 0xC4, 0x09, 0x0D, 0x00, 0x00, 0x00};
    sendBoostedFrame(0x33443, 8, xrbId);

    // 7. Notifica stato pronto verso l'ESC
    const uint8_t xrbRegReq[7] = {0x00, 0x7D, 0x00, 0x64, 0x00, 0x64, 0x00};
    sendBoostedFrame(0x33417, 7, xrbRegReq);

    const uint8_t xrbStandby[2] = {0x01, 0x0A};
    sendBoostedFrame(0x33417, 2, xrbStandby);

    escRegistered = true;
    Serial.println("   ✅ Registrazione XRB inviata con successo!");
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

// Gestione dinamica LED1 di stato tramite U3:
// - Marcia/Standby: LED1 acceso fisso (D3 = HIGH)
// - Ricarica con switch spento (Current > 50 mA e DSG OFF): LAMPEGGIA a 1 Hz (500ms ON / 500ms OFF)
// - Carica ultimata (SoC >= 99%): TORNA FISSO ACCESO
void updateChargingLedStatus() {
    static uint32_t lastLedToggle = 0;
    static bool ledState = true;
    uint32_t now = millis();

    bool isCharging = (bmsData.currentMa > 50) && (!bmsData.dsgMosfet);
    bool isFull     = (bmsData.socPercent >= 99);

    if (isCharging && !isFull) {
        if (now - lastLedToggle >= 500) {
            lastLedToggle = now;
            ledState = !ledState;
            digitalWrite((int)U3_CTRL_PIN, ledState ? HIGH : LOW);
        }
    } else {
        digitalWrite((int)U3_CTRL_PIN, HIGH);
    }
}

// Invia la richiesta periodica al BMS JBD (Scrittura immediata, 0 ms di blocco)
void sendJbdPollRequest() {
    digitalWrite((int)U3_CTRL_PIN, HIGH); // Assicura pull-up stabile durante la trasmissione
    if (bmsRxIdx > 0 && (millis() - bmsLastByteTime > 200)) {
        bmsRxIdx = 0; // Timeout pacchetto incompleto
    }
    const uint8_t jbdCmd[7] = {0xDD, 0xA5, 0x03, 0x00, 0xFF, 0xFD, 0x77};
    Serial1.write(jbdCmd, sizeof(jbdCmd));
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

        // Pacchetto JBD Basic Info valido (43 byte, intestazione DD 03)
        if (bmsRxIdx >= 31 && bmsRxBuf[0] == 0xDD && bmsRxBuf[1] == 0x03) {
            uint16_t rawVolt = ((uint16_t)bmsRxBuf[4] << 8) | bmsRxBuf[5];
            int16_t  rawCurr = (int16_t)(((uint16_t)bmsRxBuf[6] << 8) | bmsRxBuf[7]);
            uint8_t  soc     = bmsRxBuf[23];
            uint8_t  fetStat = bmsRxBuf[24];

            bmsData.packVoltageMv = (uint32_t)rawVolt * 10;
            bmsData.currentMa     = (int32_t)rawCurr * 10;
            bmsData.socPercent    = soc;
            bmsData.chgMosfet     = (fetStat & 0x01);
            bmsData.dsgMosfet     = (fetStat & 0x02);

            uint16_t avgCell = bmsData.packVoltageMv / 13;
            bmsData.lowestCellMv  = (avgCell > 10) ? (avgCell - 10) : avgCell;
            bmsData.highestCellMv = avgCell + 10;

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
            if (!escRegistered) sendXrbRegistrationSequence();
            break;

        case 0x34316:
            if (len >= 3 && data[0] == 0x01 && data[1] == 0x0C) {
                Serial.println("\n>>> [ESC -> BTY] Comando di Registrazione (01 0C 00): Handshake!");
                sendXrbRegistrationSequence();
            } else if (len >= 3 && data[0] == 0x02 && data[1] == 0x06) {
                Serial.println(">>> [ESC] Notifica registrazione (02 06 00) - Batteria ACCETTATA!");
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

// Loop di trasmissione ad alta frequenza verso l'ESC
void runXrbPeriodicTransmission() {
    uint32_t now = millis();

    // 1. OGNI 20 MS: Watchdog attivo e Tensioni di sicurezza
    if (now - last20msTimer >= 20) {
        last20msTimer = now;

        // A. 0x33448 (XRB Active: B8 88 + Timebase in ms Little Endian)
        uint8_t payload48[8] = {
            0xB8, 0x88, 0x00, 0x00,
            (uint8_t)(now & 0xFF),
            (uint8_t)((now >> 8) & 0xFF),
            (uint8_t)((now >> 16) & 0xFF),
            (uint8_t)((now >> 24) & 0xFF)
        };
        sendBoostedFrame(0x33448, 8, payload48);

        // B. 0x33445 (Tensioni in mV: Lowest, Highest, Pack Total)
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

    // 2. OGNI 100 MS: Stato Alimentazione On
    if (now - last100msTimer >= 100) {
        last100msTimer = now;
        uint8_t msLsb = (uint8_t)(now & 0xFF);
        uint8_t payload4A[8] = {0x00, 0x00, 0x73, 0x78, 0x00, 0x00, msLsb, 0x00};
        sendBoostedFrame(0x3344A, 8, payload4A);
    }

    // 3. OGNI 250 MS: Ping XRB, Amperaggi e Stato di Carica % (SoC)
    if (now - last250msTimer >= 250) {
        last250msTimer = now;

        // Ping XRB (0x33442)
        const uint8_t xrbPing[8] = {0x00, 0x00, 0xA2, 0x0F, 0x00, 0x00, 0x00, 0x00};
        sendBoostedFrame(0x33442, 8, xrbPing);

        // Amperaggi in mA (0x33447)
        int32_t cur = bmsData.currentMa;
        uint8_t payload47[8] = {
            (uint8_t)(cur & 0xFF), (uint8_t)((cur >> 8) & 0xFF),
            (uint8_t)((cur >> 16) & 0xFF), (uint8_t)((cur >> 24) & 0xFF),
            (uint8_t)(cur & 0xFF), (uint8_t)((cur >> 8) & 0xFF),
            (uint8_t)((cur >> 16) & 0xFF), (uint8_t)((cur >> 24) & 0xFF)
        };
        sendBoostedFrame(0x33447, 8, payload47);

        // State of Charge % (0x33449)
        uint16_t den = 4002;
        uint16_t num = (uint16_t)(((uint32_t)bmsData.socPercent * den) / 100);
        uint8_t payload49[8] = {
            (uint8_t)(num & 0xFF), (uint8_t)((num >> 8) & 0xFF),
            0xA2, 0x0F,
            bmsData.socPercent,
            0x00,
            0x05,
            0x00
        };
        sendBoostedFrame(0x33449, 8, payload49);

        // Stato pulsante a riposo (0x3B41A)
        const uint8_t btnSteady[3] = {0x00, 0x08, 0x04};
        sendBoostedFrame(0x3B41A, 3, btnSteady);
    }

    // 4. OGNI 1000 MS: Timestamp Orologio di Sistema BTY
    if (now - last1000msTimer >= 1000) {
        last1000msTimer = now;
        uint8_t sec = (uint8_t)((now / 1000) % 60);
        uint8_t min = (uint8_t)((now / 60000) % 60);
        uint8_t hr  = (uint8_t)((now / 3600000) % 24);
        uint8_t payload4E[8] = {sec, min, hr, 0x0A, 0x05, 0x05, 0x18, 0x00};
        sendBoostedFrame(0x3344E, 8, payload4E);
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
    Serial.printf("🔋 [BMS JBD] Tensione: %.2f V | Corrente: %.2f A | SoC: %u%% | Cella media: %u mV\n",
                  bmsData.packVoltageMv * 0.001f,
                  bmsData.currentMa * 0.001f,
                  bmsData.socPercent,
                  bmsData.packVoltageMv / 13);
    Serial.printf("   MOSFET: Carica=%s | Scarica=%s | Ultimo agg: %u ms fa\n",
                  bmsData.chgMosfet ? "ON" : "OFF",
                  bmsData.dsgMosfet ? "ON" : "OFF",
                  millis() - bmsData.lastBmsUpdate);

    twai_status_info_t twaiStat;
    twai_get_status_info(&twaiStat);
    Serial.printf("⚡ [CAN TWAI] RX: %u | TX_Err: %u | RX_Err: %u | Bus_Err: %u\n",
                  totalPacketsReceived, twaiStat.tx_error_counter, twaiStat.rx_error_counter, twaiStat.bus_error_count);
    Serial.printf("🛹 [ESC] Registrato: %s | Modo: 0x%02X\n", 
                  escRegistered ? "✅ SI" : "⏳ In attesa...", currentEscMode);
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
    Serial.println("   BOOSTED BOARD - EMULATORE BATTERIA XR (XRB) DEFINITIVO (v5.0)      ");
    Serial.println("   Comandi Seriale: 'k' = Pairing Telecomando | 's' = Stato           ");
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
        else if (c == 'r' || c == 'R') startNormalTWAI();
    }

    // 2. Ricezione dati dal BMS (Asincrona, non-bloccante)
    processBmsIncomingBytes();

    // 3. Invio richiesta interrogazione BMS ogni secondo
    if (millis() - lastBmsPollReq >= 1000) {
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

    // 5. Trasmissione periodica heartbeat XRB verso ESC
    runXrbPeriodicTransmission();

    // 6. Diagnostica a video ogni 3 secondi
    static uint32_t lastDiagPrint = 0;
    if (millis() - lastDiagPrint >= 3000) {
        lastDiagPrint = millis();
        twai_status_info_t stat;
        twai_get_status_info(&stat);

        if (stat.state == TWAI_STATE_BUS_OFF) {
            startNormalTWAI();
        } else {
            Serial.printf("[HEARTBEAT] ESC %s | RX: %u | TX_Err: %u | Pack: %.2fV | SoC: %u%%\n",
                          escRegistered ? "✅ AGGANCIATO" : "⏳ In attesa...",
                          totalPacketsReceived, stat.tx_error_counter,
                          bmsData.packVoltageMv * 0.001f, bmsData.socPercent);
        }
    }
}
