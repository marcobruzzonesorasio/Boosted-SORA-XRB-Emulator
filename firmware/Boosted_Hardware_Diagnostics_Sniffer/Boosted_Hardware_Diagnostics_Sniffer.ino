/*
 * ====================================================================================================
 *   BOOSTED BOARD - TOOL DEFINITIVO DI DIAGNOSTICA HARDWARE, OSCILLOSCOPIO & CAN SNIFFER
 * ====================================================================================================
 *   Piattaforma: Seeed Studio XIAO ESP32-S3 (Xtensa LX7 Dual-Core 240MHz)
 *   Destinazione: Restauro e validazione hardware Boosted Board (V2 / V3 / Mini S / Mini X / Stealth)
 *   Autore: DeepMind Antigravity & Marco Bruzzone Sorasio +393480937163 marco.sorasio@gmail.com
 *   Licenza: Open Source / MIT - Dedicato alla community DIY Boosted Board
 * ====================================================================================================
 * 
 *   ARCHITETTURA HARDWARE E COLLEGAMENTI:
 * 
 *   [DOMINIO 2: ALIMENTAZIONE ESC & CAN BUS - Riferimento Massa: C- / Chassis / Connettore Higo]
 *     - XIAO 3V3         --> 3.3V modulo Transceiver CAN SN65HVD230 (MCU-230)
 *     - XIAO GND         --> GND modulo MCU-230 e polo C- (negativo batteria commutato dell'ESC)
 *     - XIAO D1 (GPIO2)  --> CTX del modulo MCU-230 (TX CAN)
 *     - XIAO D2 (GPIO3)  --> CRX del modulo MCU-230 (RX CAN)
 *     - MCU-230 CAN-H    --> Filo GIALLO connettore ESC (CAN High)
 *     - MCU-230 CAN-L    --> Filo VERDE connettore ESC (CAN Low)
 *     - NOTA MODULO: Il pin 8 Rs del chip SN65HVD230 (resistenza R2 da 10k) DEVE essere cortocircuitato
 *                    a GND (High-Speed Mode) per eliminare i ritardi di pendenza a 250 kbps.
 * 
 *   [OPTOISOLAMENTO GALVANICO BMS - Riferimento Massa: B- / Polo negativo celle]
 *     - U1 (BMS TX -> XIAO RX):
 *         * Anodo (Pin 1)     <-- TX della porta UART del JBD BMS
 *         * Catodo (Pin 2)    --> BMS_GND (B-)
 *         * Collettore (Pin 4)<-- XIAO 3V3
 *         * Emettitore (Pin 3)--> XIAO D7 (GPIO44) con R_pulldown = 2.2 kOhm a XIAO GND
 *     - U2 (XIAO TX -> BMS RX):
 *         * Anodo (Pin 1)     <-- XIAO 3V3 tramite R_limit = 470 Ohm
 *         * Catodo (Pin 2)    <-- XIAO D6 (GPIO43) (pilotaggio attivo LOW)
 *         * Emettitore (Pin 3)--> BMS_GND (B-)
 *         * Collettore (Pin 4)--> BMS_RX (pull-up da BMS V+ via R4 = 20 kOhm tramite U3, clamp Zener 3.3V verso B-)
 *     - U3 (Interruttore ottico pull-up BMS):
 *         * Anodo (Pin 1)     <-- XIAO D3 (GPIO4) tramite R5 = 470 Ohm (fisso HIGH a logica accesa)
 *         * Catodo (Pin 2)    --> XIAO GND (C-)
 *         * Collettore (Pin 4)<-- BMS V+ tramite R4 = 20 kOhm
 *         * Emettitore (Pin 3)--> Nodo BMS_RX + Catodo Zener 3.3V (Anodo Zener verso B-)
 *     - LED1 (LED verde di stato, lato C-):
 *         * Anodo             <-- XIAO D4 (GPIO5) tramite R 220-330 Ohm
 *         * Catodo            --> XIAO GND (C-)
 *
 *   COMANDI DISPONIBILI NEL MONITOR SERIALE (115200 baud):
 *     't' = AUTOTEST CAN (Livelli a riposo, loopback, misura tempi ns, TWAI 250 kbps)
 *     'b' = TEST TELEMETRIA BMS (Interrogazione seriale 9600 baud via PC817, lettura risposta JBD)
 *     'u' = TEST STATICO U2 (Accende il LED di U2 per 6 secondi per misura col multimetro)
 *     'l' = TEST U3 SU D3 (Commuta D3 ON/OFF per 6 s per verifica multimetro su Zener/BMS_RX)
 *     '1'..'5' = SIMULAZIONE STATI LED1 SU D4 (1=Spento, 2=Fisso, 3=Lento 1Hz, 4=Rapido, 5=Fisso 100%)
 *     '0' = Spegne LED1 su D4 (fine simulazione)
 *     'p' = ATTIVA/DISATTIVA PROBE DI RISVEGLIO (Invia frame di wake-up verso l'ESC)
 *     'r' = RESET / RECOVERY TWAI (Riavvia e ripulisce il driver CAN dell'ESP32-S3)
 *     'h' = Mostra la legenda comandi
 * ====================================================================================================
 */

#include <Arduino.h>
#include "driver/twai.h"
#include "driver/gpio.h"

#define CAN_TX_PIN     GPIO_NUM_2   // D1 sullo XIAO -> CTX su MCU-230
#define CAN_RX_PIN     GPIO_NUM_3   // D2 sullo XIAO -> CRX su MCU-230
#define U3_CTRL_PIN    GPIO_NUM_4   // D3 sullo XIAO (GPIO4) -> Anodo U3 PC817 tramite R5 470 Ohm
#define STATUS_LED_PIN GPIO_NUM_5   // D4 sullo XIAO (GPIO5) -> R 220-330 Ohm -> LED1 verde -> C-
#define BMS_TX_PIN     43           // D6 sullo XIAO -> Catodo U2 PC817
#define BMS_RX_PIN     44           // D7 sullo XIAO -> Emettitore U1 PC817

#ifndef LED_BUILTIN
#define LED_BUILTIN    21           // LED giallo integrato XIAO ESP32-S3
#endif

static uint32_t totalPacketsReceived = 0;
static uint32_t lastProbeTime        = 0;
static uint8_t  rollingCounter       = 0;
static bool     probeEnabled         = true;
static bool     twaiInstalled        = false;
static uint8_t  ledSimMode           = 0; // 0=Spento, 1=Spento, 2=Fisso, 3=Lento 1Hz, 4=Rapido, 5=Fisso 100%

// Configurazione timing TWAI attiva per 250 kbps
static twai_timing_config_t activeTiming250k = TWAI_TIMING_CONFIG_250KBITS();

void cleanResetPin(gpio_num_t pin) {
    gpio_reset_pin(pin);
    pinMode((int)pin, INPUT_PULLUP);
}

// ====================================================================================================
//   FASE 2: TEST FISICO IMPULSI ATTRAVERSO IL TRANSCEIVER MCU-230
// ====================================================================================================
int testTransceiverPulses(gpio_num_t txPin, gpio_num_t rxPin) {
    cleanResetPin(rxPin);
    pinMode((int)rxPin, INPUT_PULLUP);
    gpio_reset_pin(txPin);
    pinMode((int)txPin, OUTPUT);
    digitalWrite((int)txPin, HIGH); // Recessivo (3.3V)
    delayMicroseconds(200);

    if (digitalRead((int)rxPin) != HIGH) {
        cleanResetPin(txPin);
        return -1; // CRX bloccato a 0V!
    }

    int successCount = 0;
    for (int i = 0; i < 10; i++) {
        digitalWrite((int)txPin, LOW);  // Dominante (0V)
        delayMicroseconds(100);
        bool lowRead = (digitalRead((int)rxPin) == LOW);

        digitalWrite((int)txPin, HIGH); // Recessivo (3.3V)
        delayMicroseconds(100);
        bool highRead = (digitalRead((int)rxPin) == HIGH);

        if (lowRead && highRead) successCount++;
    }

    cleanResetPin(txPin);
    return successCount;
}

// ====================================================================================================
//   FASE 2B: OSCILLOSCOPIO SOFTWARE IN NANOSECONDI (MISURA TEMPI DI SALITA/DISCESA SOTTO CARICO 60 OHM)
// ====================================================================================================
bool measureTransceiverEdgeNanoseconds(gpio_num_t txPin, gpio_num_t rxPin, uint32_t* fallNs, uint32_t* riseNs) {
    cleanResetPin(rxPin);
    pinMode((int)rxPin, INPUT_PULLUP);
    gpio_reset_pin(txPin);
    pinMode((int)txPin, OUTPUT);
    digitalWrite((int)txPin, HIGH);
    delayMicroseconds(500);

    // Misura del fronte di discesa (1 -> 0)
    uint32_t startCycle = ESP.getCycleCount();
    digitalWrite((int)txPin, LOW);
    while (digitalRead((int)rxPin) == HIGH) {
        if ((ESP.getCycleCount() - startCycle) > 24000) break; // Timeout 100 us a 240MHz
    }
    uint32_t endFallCycle = ESP.getCycleCount();
    uint32_t cyclesFall = endFallCycle - startCycle;

    delayMicroseconds(50);

    // Misura del fronte di salita (0 -> 1)
    uint32_t startRiseCycle = ESP.getCycleCount();
    digitalWrite((int)txPin, HIGH);
    while (digitalRead((int)rxPin) == LOW) {
        if ((ESP.getCycleCount() - startRiseCycle) > 24000) break; // Timeout 100 us
    }
    uint32_t endRiseCycle = ESP.getCycleCount();
    uint32_t cyclesRise = endRiseCycle - startRiseCycle;

    cleanResetPin(txPin);

    // ESP32-S3: 1 ciclo a 240 MHz = 4.166 nanosecondi
    *fallNs = (uint32_t)((cyclesFall * 1000ULL) / 240ULL);
    *riseNs = (uint32_t)((cyclesRise * 1000ULL) / 240ULL);

    return (*fallNs < 100000 && *riseNs < 100000);
}

// ====================================================================================================
//   FASE 3: TEST PACCHETTO TWAI IN SELF-TEST MODE (LOOPBACK INTERNO DRIVER)
// ====================================================================================================
bool runTwaiSpeedTest(twai_timing_config_t timing, uint32_t* txErr, uint32_t* rxErr, uint32_t* busErr) {
    cleanResetPin(CAN_TX_PIN);
    cleanResetPin(CAN_RX_PIN);

    twai_general_config_t g_config = TWAI_GENERAL_CONFIG_DEFAULT(CAN_TX_PIN, CAN_RX_PIN, TWAI_MODE_NO_ACK);
    twai_filter_config_t  f_config = TWAI_FILTER_CONFIG_ACCEPT_ALL();

    if (twai_driver_install(&g_config, &timing, &f_config) != ESP_OK) return false;
    gpio_pullup_en(CAN_RX_PIN);
    if (twai_start() != ESP_OK) {
        twai_driver_uninstall();
        return false;
    }

    twai_message_t txMsg = {};
    txMsg.extd = 1;
    txMsg.identifier = 0x10343440;
    txMsg.data_length_code = 8;
    for (int i = 0; i < 8; i++) txMsg.data[i] = 0xAA;

    esp_err_t res = twai_transmit(&txMsg, pdMS_TO_TICKS(50));
    delay(10);

    twai_status_info_t stat;
    twai_get_status_info(&stat);

    twai_message_t rxMsg;
    bool rxOk = (twai_receive(&rxMsg, pdMS_TO_TICKS(50)) == ESP_OK);

    if (txErr)  *txErr  = stat.tx_error_counter;
    if (rxErr)  *rxErr  = stat.rx_error_counter;
    if (busErr) *busErr = stat.bus_error_count;

    twai_stop();
    twai_driver_uninstall();

    return (res == ESP_OK && rxOk && stat.tx_error_counter == 0);
}

// Inizializza il driver CAN TWAI in modalità NORMAL per comunicare con l'ESC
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
    g_config.tx_queue_len = 16;
    twai_filter_config_t f_config = TWAI_FILTER_CONFIG_ACCEPT_ALL();

    if (twai_driver_install(&g_config, &activeTiming250k, &f_config) != ESP_OK) {
        Serial.println("[ERRORE] Installazione driver TWAI fallita!");
        return false;
    }
    gpio_pullup_en(CAN_RX_PIN);
    if (twai_start() != ESP_OK) {
        Serial.println("[ERRORE] Avvio driver TWAI fallito!");
        return false;
    }
    twaiInstalled = true;
    return true;
}

// Esegue l'autotest hardware approfondito
void runHardwareSelfTest() {
    Serial.println("\n======================================================================");
    Serial.println("   AVVIO AUTOTEST HARDWARE: XIAO ESP32-S3 (D1/D2) <-> MODULO MCU-230  ");
    Serial.println("======================================================================");

    if (twaiInstalled) {
        twai_stop();
        twai_driver_uninstall();
        twaiInstalled = false;
    }

    // FASE 1: Verifica livelli logici a riposo (3.3V)
    cleanResetPin(CAN_TX_PIN);
    gpio_reset_pin(CAN_RX_PIN);
    pinMode((int)CAN_RX_PIN, INPUT);
    delay(5);
    int rxIdleNoPull = digitalRead((int)CAN_RX_PIN);
    pinMode((int)CAN_RX_PIN, INPUT_PULLUP);
    int txIdle = digitalRead((int)CAN_TX_PIN);

    Serial.printf("[FASE 1] Livelli logici a riposo -> D1/CTX (GPIO2): %s | D2/CRX (GPIO3): %s\n",
                  txIdle ? "✅ HIGH (3.3V OK)" : "❌ LOW (0V ANOMALO!)",
                  rxIdleNoPull ? "✅ HIGH (3.3V OK)" : "⚠️ Solo con PullUp (CRX aperto)");

    // FASE 2: Test loopback impulsi
    int pulses = testTransceiverPulses(CAN_TX_PIN, CAN_RX_PIN);
    Serial.printf("[FASE 2] Test loopback elettrico (10 impulsi D1/CTX -> MCU-230 -> D2/CRX): %d/10 ricevuti\n",
                  pulses < 0 ? 0 : pulses);

    // FASE 2B: Misura nanosecondi pendenza
    uint32_t tFall = 0, tRise = 0;
    measureTransceiverEdgeNanoseconds(CAN_TX_PIN, CAN_RX_PIN, &tFall, &tRise);
    Serial.printf("   ⏱️ [TIMING SOTTO CARICO] Discesa (0): ~%u ns | Salita (1): ~%u ns | Tenuta 60 Ohm: %s\n",
                  tFall, tRise, (tRise < 4000) ? "✅ PERFETTA (Rs bypassato)" : "⚠️ Rallentata da R2 10k");

    // FASE 3: Test frame TWAI 250 kbps
    uint32_t txE = 0, rxE = 0, busE = 0;
    twai_timing_config_t stdTiming = TWAI_TIMING_CONFIG_250KBITS();
    bool passStd = runTwaiSpeedTest(stdTiming, &txE, &rxE, &busE);

    if (passStd) {
        Serial.println("[FASE 3] Test frame CAN 29-bit a 250 kbps (Self-Test Mode): ✅ SUPERATO AL 100%!");
        Serial.println("   🎉 Chip SN65HVD230 con Pin 8 Rs a massa: Timing ideale per Boosted ESC!");
    } else {
        Serial.printf("[FASE 3] Test frame a 250 kbps fallito (TX_Err=%u, Bus_Err=%u)!\n", txE, busE);
    }
    Serial.println("======================================================================\n");

    startNormalTWAI();
}

// Invia un frame CAN in formato Boosted
bool sendBoostedFrame(uint32_t header20bit, uint8_t len, const uint8_t* payload) {
    if (!twaiInstalled) return false;
    twai_message_t txMsg = {};
    txMsg.extd = 1;
    txMsg.identifier = 0x10000000UL | ((header20bit & 0xFFFFFUL) << 4) | (rollingCounter & 0x0F);
    txMsg.data_length_code = len;
    for (uint8_t i = 0; i < len && i < 8; i++) txMsg.data[i] = payload[i];
    rollingCounter = (rollingCounter + 1) & 0x0F;
    esp_err_t res = twai_transmit(&txMsg, pdMS_TO_TICKS(15));
    return (res == ESP_OK);
}

// Invia Probe di risveglio verso l'ESC
void sendWakeUpProbe() {
    const uint8_t xrbStandby[2] = {0x01, 0x0A};
    sendBoostedFrame(0x33417, 2, xrbStandby);

    const uint8_t xrbRegReq[7] = {0x00, 0x7D, 0x00, 0x64, 0x00, 0x64, 0x00};
    sendBoostedFrame(0x33417, 7, xrbRegReq);

    const uint8_t xrbId[8]   = {0x81, 0x10, 0xC4, 0x09, 0x0D, 0x00, 0x00, 0x00};
    const uint8_t xrbPing[8] = {0x00, 0x00, 0xA2, 0x0F, 0x00, 0x00, 0x00, 0x00};
    sendBoostedFrame(0x33443, 8, xrbId);
    sendBoostedFrame(0x33442, 8, xrbPing);
}

// Decodifica trasparente dei pacchetti ricevuti
void decodeBoostedPacket(uint32_t canId, uint8_t len, const uint8_t* data) {
    uint32_t header = (canId >> 4) & 0xFFFFF;
    uint8_t counter = canId & 0x0F;

    Serial.printf("\n>>> [RX CAN 29b] ID: 0x%08X | Hdr: 0x%05X | Ctr: %X | Len: %d | Data: ", 
                  canId, header, counter, len);
    for (int i = 0; i < len; i++) Serial.printf("%02X ", data[i]);
    Serial.println();

    switch (header) {
        case 0x34344:
            Serial.printf("   └─> [ESC IDENTIFICATO] FW: v%d.%d.%d | Seriale: BoostedBoard%02X%02X%02X%02X%02X\n",
                          data[2], data[1], data[0], data[7], data[6], data[5], data[4], data[3]);
            break;
        case 0x34316:
            Serial.print("   └─> [ESC REGISTRAZIONE] ");
            if (len >= 3 && data[0] == 0x01 && data[1] == 0x0C) Serial.println("Richiesta Batteria (01 0C 00)");
            else if (len >= 3 && data[0] == 0x02 && data[1] == 0x06) Serial.println("Batteria Accettata (02 06 00)!");
            break;
        case 0x3434B:
            Serial.printf("   └─> [ESC HEARTBEAT PING] Codice: 0x%02X\n", data[0]);
            break;
        case 0x3B31A:
            Serial.printf("   └─> [ESC MODALITA'] Codice: 0x%02X\n", data[1]);
            break;
        default:
            break;
    }
}

// Test lettura porta seriale BMS JBD via Optoisolatori PC817
void testBmsOptoSerial() {
    Serial.println("\n======================================================================");
    Serial.println("   TEST TELEMETRIA BMS JBD VIA OPTOISOLATORI PC817 (D6/D7)            ");
    Serial.println("======================================================================");

    while (Serial1.available()) Serial1.read();

    const uint8_t jbdCmd[7] = {0xDD, 0xA5, 0x03, 0x00, 0xFF, 0xFD, 0x77};
    Serial1.write(jbdCmd, sizeof(jbdCmd));
    Serial1.flush();

    uint8_t rxBuf[64];
    int rxLen = 0;
    uint32_t tStart = millis();
    while ((millis() - tStart < 120) && rxLen < 64) {
        if (Serial1.available()) rxBuf[rxLen++] = Serial1.read();
    }

    if (rxLen >= 31 && rxBuf[0] == 0xDD && rxBuf[1] == 0x03) {
        uint16_t rawVolt = ((uint16_t)rxBuf[4] << 8) | rxBuf[5];
        int16_t  rawCurr = (int16_t)(((uint16_t)rxBuf[6] << 8) | rxBuf[7]);
        uint8_t  soc     = rxBuf[23];
        uint8_t  fetStat = rxBuf[24];
        Serial.printf("🎉 [BMS TELEMETRIA OK!] Tensione: %.2f V | Corrente: %.2f A | SoC: %u%% | CHG: %s | DSG: %s\n",
                      rawVolt * 0.01f, rawCurr * 0.01f, soc,
                      (fetStat & 0x01) ? "ON" : "OFF", (fetStat & 0x02) ? "ON" : "OFF");
    } else {
        Serial.printf("⚠️ [ERRORE BMS] Byte ricevuti: %d (Attesi 43 con intestazione 0xDD 0x03)\n", rxLen);
    }
    Serial.println("======================================================================\n");
}

// Test statico U2 per multimetro
void testU2StaticMultimeter() {
    Serial.println("\n======================================================================");
    Serial.println("   TEST STATICO U2: LED ACCESO FISSO PER 6 SECONDI (D6 = LOW)          ");
    Serial.println("   Misura con multimetro su U2 Pin 4 (BMS_RX): atteso ~0.15V          ");
    Serial.println("======================================================================");
    Serial1.end();
    pinMode(BMS_TX_PIN, OUTPUT);
    digitalWrite(BMS_TX_PIN, LOW); // Accende il LED di U2
    for (int i = 6; i >= 1; i--) {
        Serial.printf("   ... %d secondi rimanenti\n", i);
        delay(1000);
    }
    digitalWrite(BMS_TX_PIN, HIGH); // Spegne
    Serial1.begin(9600, SERIAL_8N1, BMS_RX_PIN, BMS_TX_PIN);
    gpio_pullup_dis(GPIO_NUM_44);
    gpio_pulldown_dis(GPIO_NUM_44);
    Serial.println("🟢 [U2 SPENTO]: U2 Pin 4 torna al valore di riposo (~2.1V / 3.3V)");
    Serial.println("======================================================================\n");
}

// Test dinamico U3 (pull-up BMS su D3 / GPIO4): commuta D3 per 6 secondi a 1 Hz
void testU3Blink() {
    Serial.println("\n======================================================================");
    Serial.println("   TEST U3 SU D3 (GPIO4): COMMUTAZIONE PULL-UP BMS_RX (1 Hz, 6 s)     ");
    Serial.println("   Verifica con multimetro su U3 Pin 3 / Zener 3.3V (rispetto a B-)   ");
    Serial.println("======================================================================");
    for (int i = 0; i < 6; i++) {
        digitalWrite((int)U3_CTRL_PIN, LOW);
        Serial.printf("   [%d/6] D3 = LOW  -> U3 APERTO (Zero-Drain)\n", i + 1);
        delay(500);
        digitalWrite((int)U3_CTRL_PIN, HIGH);
        Serial.printf("   [%d/6] D3 = HIGH -> U3 CHIUSO (Clamp Zener ~3.3V)\n", i + 1);
        delay(500);
    }
    digitalWrite((int)U3_CTRL_PIN, HIGH);
    Serial.println("🟢 [U3 RIPRISTINATO]: D3 = HIGH (pull-up BMS_RX attivo)");
    Serial.println("======================================================================\n");
}

// Simulazione non-bloccante degli stati di LED1 verde su D4 (GPIO5)
void updateLedSimulation() {
    static uint32_t lastToggle = 0;
    static bool     pinHigh    = false;
    uint32_t now = millis();

    switch (ledSimMode) {
        case 0:
        case 1: // SPENTO (solo USB / attesa ESC)
            pinHigh = false;
            digitalWrite((int)STATUS_LED_PIN, LOW);
            break;
        case 2:
        case 5: // VERDE FISSO (ESC registrato / 100% bilanciata)
            pinHigh = true;
            digitalWrite((int)STATUS_LED_PIN, HIGH);
            break;
        case 3: // LAMPEGGIO LENTO 1 Hz (500/500 ms — carica < 100%)
            if (now - lastToggle >= 500) {
                lastToggle = now;
                pinHigh = !pinHigh;
                digitalWrite((int)STATUS_LED_PIN, pinHigh ? HIGH : LOW);
            }
            break;
        case 4: // LAMPEGGIO RAPIDO ~3.3 Hz (150/150 ms — 100% in bilanciamento)
            if (now - lastToggle >= 150) {
                lastToggle = now;
                pinHigh = !pinHigh;
                digitalWrite((int)STATUS_LED_PIN, pinHigh ? HIGH : LOW);
            }
            break;
    }
}

void printDiagHelp() {
    Serial.println("   Comandi Monitor Seriale (115200 baud):");
    Serial.println("     't' = Autotest CAN (D1/D2 <-> MCU-230, loopback, ns, TWAI 250k)");
    Serial.println("     'b' = Test telemetria BMS JBD via PC817 (D6/D7)");
    Serial.println("     'u' = Test statico U2 (D6=LOW fisso 6s per misura multimetro)");
    Serial.println("     'l' = Test commutazione U3 su D3 (6s per misura su Zener 3.3V)");
    Serial.println("     'p' = Attiva/Disattiva Probe risveglio ESC | 'r' = Reset TWAI");
    Serial.println("     --- SIMULAZIONE STATI LED1 SU D4 (GPIO5) ---");
    Serial.println("     '0' / '1' = LED1 SPENTO (solo USB / attesa ESC)");
    Serial.println("     '2'       = LED1 VERDE FISSO (ESC registrato / marcia)");
    Serial.println("     '3'       = LED1 LAMPEGGIO LENTO 1Hz (carica < 100%)");
    Serial.println("     '4'       = LED1 LAMPEGGIO RAPIDO (100% in bilanciamento)");
    Serial.println("     '5'       = LED1 VERDE FISSO (100% e bilanciata)");
    Serial.println("     'h'       = Mostra nuovamente questa legenda");
}

void setup() {
    pinMode(LED_BUILTIN, OUTPUT);
    digitalWrite(LED_BUILTIN, LOW);

    // D3 (GPIO4): pilota U3 fisso HIGH (pull-up BMS_RX con Zener 3.3V)
    pinMode((int)U3_CTRL_PIN, OUTPUT);
    digitalWrite((int)U3_CTRL_PIN, HIGH);

    // D4 (GPIO5): pilota LED1 verde di stato (lato C-), parte SPENTO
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
    Serial.println("   BOOSTED BOARD - TOOL DIAGNOSTICA HARDWARE & SNIFFER CAN (v0.6.4)   ");
    Serial.println("======================================================================");
    printDiagHelp();
    Serial.println("======================================================================");

    runHardwareSelfTest();
    digitalWrite(LED_BUILTIN, HIGH);
}

void loop() {
    updateLedSimulation();

    if (Serial.available()) {
        char c = Serial.read();
        if (c == 't' || c == 'T') runHardwareSelfTest();
        else if (c == 'b' || c == 'B') testBmsOptoSerial();
        else if (c == 'u' || c == 'U') testU2StaticMultimeter();
        else if (c == 'l' || c == 'L') testU3Blink();
        else if (c == 'h' || c == 'H' || c == '?') printDiagHelp();
        else if (c >= '0' && c <= '5') {
            ledSimMode = (uint8_t)(c - '0');
            const char* desc[] = {
                "SPENTO (fine simulazione)",
                "SPENTO (solo USB / attesa ESC)",
                "VERDE FISSO (ESC registrato)",
                "LAMPEGGIO LENTO 1Hz (carica < 100%)",
                "LAMPEGGIO RAPIDO (100% in bilanciamento)",
                "VERDE FISSO (100% e bilanciata)"
            };
            Serial.printf("💡 [TEST LED1 D4] Stato '%c' -> %s\n", c, desc[ledSimMode]);
        } else if (c == 'p' || c == 'P') {
            probeEnabled = !probeEnabled;
            Serial.printf("[CMD] Probe risveglio: %s\n", probeEnabled ? "ATTIVO" : "DISATTIVATO");
        } else if (c == 'r' || c == 'R') {
            startNormalTWAI();
        }
    }

    if (!twaiInstalled) return;

    twai_message_t rxMsg;
    while (twai_receive(&rxMsg, pdMS_TO_TICKS(5)) == ESP_OK) {
        totalPacketsReceived++;
        digitalWrite(LED_BUILTIN, LOW);
        if (rxMsg.extd) decodeBoostedPacket(rxMsg.identifier, rxMsg.data_length_code, rxMsg.data);
        digitalWrite(LED_BUILTIN, HIGH);
    }

    if (millis() - lastProbeTime >= 1000) {
        lastProbeTime = millis();
        twai_status_info_t stat;
        twai_get_status_info(&stat);

        if (stat.state == TWAI_STATE_BUS_OFF) {
            Serial.println("[DIAG] Bus-Off rilevato -> Auto-recovery in corso...");
            startNormalTWAI();
            return;
        }

        if (probeEnabled) {
            sendWakeUpProbe();
            delay(15);
            twai_get_status_info(&stat);
            if (stat.tx_error_counter == 0) {
                Serial.printf("[PROBE OK] Frame inviati e ACK hardware ricevuto dall'ESC! (RX tot: %u)\n", totalPacketsReceived);
            } else {
                Serial.printf("[PROBE NO-ACK] ESC non risponde (TX_Err: %u, Bus_Err: %u)\n", stat.tx_error_counter, stat.bus_error_count);
            }
        }
    }
}
