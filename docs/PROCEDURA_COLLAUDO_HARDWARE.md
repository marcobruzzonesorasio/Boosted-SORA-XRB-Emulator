# PROTOCOLLO DI COLLAUDO HARDWARE A BANCO (BENCH TEST PROCEDURE)
**Progetto**: Restauro Batteria Boosted Board XR (13S2P) con Smart BMS JBD SP14S004 + Seeed Studio XIAO ESP32-S3 + Modulo CAN MCU-230  
**Target Hardware**: Breadboard di sviluppo & Scheda PCB fisica **"BOOSTED - SORA 0.2"** (65.0 × 56.0 mm)  
**Sketch di Riferimento**: [`Boosted_Hardware_Diagnostics_Sniffer.ino`](file:///Users/marco/Desktop/BOOSTED/Boosted_Hardware_Diagnostics_Sniffer/Boosted_Hardware_Diagnostics_Sniffer.ino)  
**Velocità Seriale Monitor**: `115200 baud` (Terminatore: Nessuno o Invio)

---

## 1. Obiettivo e Filosofia del Collaudo a Banco
Questo documento definisce la procedura standard e sicura per validare l'intero circuito elettronico **a freddo**, ovvero alimentato esclusivamente via **cavo USB-C (5V / 3.3V)** dal computer, **senza collegare la batteria ad alto voltaggio (50V) e senza collegare la centralina ESC Boosted**.

Il collaudo garantisce che:
1. I pin del microcontrollore siano integri e non in corto.
2. Il transceiver CAN (SN65HVD230 / MCU-230) risponda con i tempi corretti a 250 kbps con Pin 8 Rs a massa.
3. Il terzo optoisolatore (**U3**), pilotato dal pin **`D3` (GPIO4)** tramite $R_5 = 470\,\Omega$, tagli a zero la corrente del pull-up a logica spenta (Zero-Drain) e consenta il lampeggio del LED1 di stato durante la carica.
4. Il LED verde di stato (**LED1**) esegua il clamp corretto della linea `BMS_RX` a circa 2.1V.
5. Gli optoisolatori di trasmissione (**U2**) e ricezione (**U1**) commutino correttamente i livelli logici tra il dominio dello XIAO e il dominio del BMS.

---

## 2. Tabella Mappatura Pin & Comandi

### Collegamenti Principali
| Segnale | Pin XIAO ESP32-S3 | Destinazione Circuito | Funzione |
| :--- | :--- | :--- | :--- |
| **CAN TX** | `D1` (GPIO2) | Pin `CTX` modulo MCU-230 | Trasmissione frame verso ESC Boosted |
| **CAN RX** | `D2` (GPIO3) | Pin `CRX` modulo MCU-230 | Ricezione telemetria dall'ESC Boosted |
| **BMS TX** | `D6` (GPIO43) | Catodo Pin 2 optoisolatore **U2** | Trasmissione seriale attiva LOW verso BMS RX |
| **BMS RX** | `D7` (GPIO44) | Emettitore Pin 3 optoisolatore **U1** | Ricezione seriale con pull-down $R_2 = 2.2\text{ k}\Omega$ |
| **U3_CTRL**| `D3` (GPIO4) | Anodo Pin 1 **U3** (tramite $R_5 = 470\,\Omega$) | Controllo interruttore pull-up & Lampeggio Ricarica LED1 |
| **3V3 Logica**| `3V3` | VCC modulo MCU-230 + Collettore Pin 4 **U1** + R3 | Alimentazione dominio logico a 3.3V |
| **GND Logica**| `GND` (`C-`) | GND MCU-230 + Catodo Pin 2 **U3** + R2 | Riferimento di massa dominio logico |

### Comandi Interattivi Monitor Seriale (115200 baud)
| Tasto | Azione Eseguita | Risultato Atteso |
| :---: | :--- | :--- |
| **`t`** | **Autotest Completo Hardware** | Esegue Fase 1 (livelli), Fase 2 (10 impulsi loopback), Fase 2B (tempi ns), Fase 3 (frame 250k). |
| **`l`** | **Test Lampeggio LED1 / U3 (D3)** | Simula per 6 secondi il lampeggio a 1 Hz del LED verde (funzione ricarica in corso). |
| **`u`** | **Test Statico U2 per Multimetro** | Porta `D6` a LOW per 6 secondi continui. Spegne LED1 e porta `BMS_RX` a $<0.2\text{V}$. |
| **`p`** | **Pausa / Ripristino Probe ESC** | Mette in pausa l'invio ciclico dei frame verso l'ESC (silenzia il messaggio di No-ACK a banco). |
| **`b`** | **Test Lettura Seriale BMS** | Invia pacchetto di richiesta telemetria `0xDD 0xA5 0x03` a 9600 baud (usato quando il BMS è collegato). |
| **`r`** | **Reset & Recovery Driver TWAI** | Reinizializza il controller CAN interno dell'ESP32-S3 in caso di bus bloccato. |

---

## 3. Procedura Dettagliata di Collaudo

```
               SCHEMA LOGICO DI TEST A BANCO (ALIMENTAZIONE USB 5V)
   
     [ DOMINIO XIAO (C-) ]                   [ DOMINIO SIMULATO BMS (B-) ]
   
       XIAO 3V3 / GND                           Ponticello provvisorio B- -> C-
             |                                                |
   +---------+---------+                            +---------+---------+
   |   MCU-230 (CAN)   |                            | U3 (Zero-Drain)   |
   | D1/CTX <-> D2/CRX |                            | R4_test = 1 kΩ    |
   +-------------------+                            | LED1 (Verde)      |
             |                                      | U2 (D6 -> BMS_RX) |
   +-------------------+                            | U1 (BMS_TX -> D7) |
   | U1/U2/U3 Piloti   |                            +-------------------+
   +-------------------+
```

---

### FASE 1: Collaudo Transceiver CAN (SN65HVD230 / MCU-230)
*Nessun componente esterno necessario oltre allo XIAO e al modulino MCU-230 collegato su D1, D2, 3V3, GND.*

1. Collega lo XIAO al PC/Mac con il cavo USB-C.
2. Apri il Monitor Seriale a **115200 baud**.
3. Invia il tasto **`t`**.
4. **Verifica parametri a video**:
   - **Fase 1 (Livelli a riposo)**:
     - `D1/CTX`: Deve riportare `✅ HIGH (3.3V OK)`.
     - `D2/CRX`: Deve riportare `✅ HIGH (3.3V OK)`. Se riporta LOW, verificare che il pin CRX non sia in corto a massa.
   - **Fase 2 (Loopback Elettrico Impulsi)**:
     - Lo sketch spara 10 impulsi digitali su D1 e li rilegge su D2.
     - Esito richiesto: `10/10 ricevuti`.
   - **Fase 2B (Oscilloscopio Software Nanosecondi)**:
     - Tempo di discesa ($1 \to 0$): tipicamente $\approx 40 - 150\text{ ns}$.
     - Tempo di salita ($0 \to 1$): tipicamente $\approx 100 - 300\text{ ns}$.
     - Verifica: Deve riportare `✅ PERFETTA (Rs bypassato)`. Se indica valori $> 4000\text{ ns}$, il Pin 8 Rs del chip SN65HVD230 non è saldato correttamente a massa.
   - **Fase 3 (TWAI Self-Test a 250 kbps)**:
     - Lo sketch invia un frame esteso Boosted (ID `0x10343440`) in modalità `TWAI_MODE_NO_ACK`.
     - Esito richiesto: `✅ SUPERATO AL 100%!`.
5. Digita **`p`** nel monitor per disattivare il probe di sveglia continuo ed evitare i log di errore ACK a vuoto.

---

### FASE 2: Collaudo Terzo Optoisolatore U3 (Zero-Drain) & LED1 (Clamp)
*Obiettivo: Verificare che l'interruttore ottico U3 chiuda il ramo del pull-up e che LED1 stabilizzi la tensione a ~2.1V.*

> [!TIP]
> **Adattamento per test a bassa tensione (5V USB)**:  
> Nel funzionamento a bordo con la batteria a 50V, $R_4$ è da $20\text{ k}\Omega$ per erogare $2.4\text{ mA}$ al LED. A banco con soli 3.3V o 5V, una resistenza da 20 k$\Omega$ farebbe passare appena $0.06\text{ mA}$.  
> **Per la prova a banco**: collega temporaneamente in parallelo a $R_4$ una resistenza da **$1\text{ k}\Omega$** (oppure sostituisci provvisoriamente la 20k con 1k), collega l'ingresso $V+$ al pin **3V3** (o 5V) dello XIAO, e collega temporaneamente $B-$ al $GND$ dello XIAO.

1. Alimenta il circuito da USB.
2. **Controllo Visivo 1**: Il **LED verde LED1 si accende subito** con luce nitida e costante.
3. **Controllo Strumentale (Multimetro in Volt DC)**:
   - Puntale nero su $B-$ (GND).
   - Puntale rosso sull'Anodo di LED1 (nodo `BMS_RX` / Pin 4 di U2 / Pin 3 di U3).
   - **Valore letto atteso**: tra **$2.00\text{V}$ e $2.25\text{V}$** (tensione di soglia del LED verde).
   - *Significato*: Dimostra che il clamp funziona e che la porta RX del processore BMS non potrà mai ricevere più di 2.2V, garantendo totale sicurezza contro sovratensioni.
4. **Verifica Funzione Salva-Batteria Invernale (Zero-Drain)**:
   - Scollega momentaneamente il cavo USB dello XIAO (logica spenta):
   - **Il LED verde LED1 deve spegnersi istantaneamente**.
   - Con il tester in modalità $\mu\text{A}$ o Volt, la corrente/tensione sul ramo crolla a **0.00**. Nessun assorbimento dal pacco celle a circuito spento.
5. **Collaudo Lampeggio Ricarica D3 (Comando `l`)**:
   - Con lo XIAO alimentato, digita **`l`** nel Monitor Seriale e premi Invio.
   - Lo sketch esegue `testU3Blink()`: il pin `D3` commuta a 1 Hz per 6 secondi.
   - **Riscontro visivo**: il **LED verde LED1 lampeggia a 1 Hz (500 ms ON, 500 ms OFF)**, confermando che il pin D3 controlla perfettamente l'accensione/spegnimento di U3 e del LED durante la fase di carica. Al termine dei 6 secondi, il LED torna fisso acceso.

---

### FASE 3: Collaudo Optoisolatore U2 (Trasmissione D6 $\to$ BMS RX)
*Obiettivo: Verificare che quando lo XIAO spinge a livello logico 0 (trasmissione di uno start bit o di un byte UART), U2 saturi e porti la linea BMS_RX a zero volt.*

1. Con il setup della Fase 2 attivo (LED verde acceso, multimetro collegato tra `BMS_RX` e $B-$).
2. Nel Monitor Seriale digita il comando **`u`** e premi Invio.
3. Lo sketch avvia la routine `testU2StaticMultimeter()` che forza il pin `D6` a **LOW per 6 secondi continui**.
4. **Riscontri durante i 6 secondi**:
   - **Visivo**: Il **LED verde si spegne completamente** (il fototransistor di U2 satura e scarica a massa l'intero nodo).
   - **Strumentale**: Il multimetro passa da $\sim 2.1\text{V}$ a **$< 0.20\text{V}$** (tipicamente $0.10\text{V} - 0.15\text{V}$, tensione $V_{CE(sat)}$ del PC817).
5. Trascorsi i 6 secondi, il pin D6 torna a riposo (HIGH): il LED verde si riaccende immediatamente e la tensione torna a $\sim 2.1\text{V}$.

---

### FASE 4: Collaudo Optoisolatore U1 (Ricezione BMS TX $\to$ D7)
*Obiettivo: Verificare che gli impulsi inviati dal BMS sul foto-emettitore di U1 vengano letti puliti dal pin D7 dello XIAO.*

1. **Verifica a riposo (Livello LOW)**:
   - Con il Pin 1 di U1 (Anodo `BMS_TX`) scollegato o a massa $B-$, misura con il voltmetro sul pin `D7` dello XIAO rispetto a `C-` (GND):
   - Deve misurare **$0.00\text{V}$** (grazie alla resistenza di pull-down $R_2 = 2.2\text{ k}\Omega$).
2. **Verifica di conduzione (Livello HIGH)**:
   - Prendi un cavetto collegato al pin 3V3 dello XIAO (in serie a una resistenza di protezione da $330\,\Omega$ o $1\text{ k}\Omega$) e tocca brevemente il **Pin 1 di U1 (Anodo)**.
   - Misura sul pin `D7` dello XIAO: la tensione deve saltare a **$3.30\text{V} \pm 0.1\text{V}$**.
   - Appena stacchi il cavetto, D7 deve tornare istantaneamente a **$0.00\text{V}$**.

---

### FASE 5: Loopback Seriale Ottico Automatico Completo (Opzionale)
Se colleghi con un ponticello il nodo `BMS_RX` (collettore U2) al Pin 1 di U1 tramite una resistenza da $1\text{ k}\Omega$, ogni byte inviato da `Serial1` (D6) a 9600 baud viene trasmesso attraverso U2, rimbalzato sul dominio isolato, riattraversa U1 e viene riletto identico dal buffer di ricezione di D7.

---

## 4. Checklist di Collaudo per la Scheda PCB Fisica ("BOOSTED - SORA 0.2")
*Da compilare prima di installare la PCB stampata nel vano batteria dello skateboard.*

| Step | Controllo da Effettuare | Strumento / Metodo | Esito Atteso | OK? |
| :---: | :--- | :--- | :--- | :---: |
| **1** | **Controllo Visivo Saldature** | Lente / Microscopio | Nessun ponte di stagno, polarità corretta dei 3 PC817 (pallino su Pin 1), orientamento Schottky SS14 e LED1. | [ ] |
| **2** | **Test Continuità & Corti a Freddo** | Multimetro (Continuità / Ohm) | **Assenza totale di corto** tra `5V` e `GND`, tra `3V3` e `GND`, e soprattutto tra `B-` e `C-` (la barriera ottica deve avere isolamento infinito!). | [ ] |
| **3** | **Alimentazione USB 5V** | Cavo USB-C | Lo XIAO si accende, il regolatore 3.3V interno eroga $3.3\text{V} \pm 0.05\text{V}$ sul pin 3V3. | [ ] |
| **4** | **Test CAN Loopback (Comando 't')** | Monitor Seriale (115200) | Fasi 1, 2, 2B, 3 superate con riscontro `✅ SUPERATO AL 100%!`. | [ ] |
| **5** | **Test U3 & LED1 (Clamp & Lampeggio 'l')** | Multimetro & Monitor Seriale | Con resistenza a banco, LED1 acceso e clamp $2.0\text{V} - 2.2\text{V}$. Con comando `'l'`, LED1 lampeggia a 1 Hz per 6s. | [ ] |
| **6** | **Test Statico U2 (Comando 'u')** | Monitor Seriale (115200) | Durante i 6 secondi, LED1 spento e tensione $V_{CE} < 0.2\text{V}$. | [ ] |
| **7** | **Test Ingresso U1** | Multimetro su D7 | D7 a 0V a riposo, D7 a 3.3V quando stimolato l'anodo di U1. | [ ] |
| **8** | **Collaudo Buck XL7015 (Regolazione Tensione)** | Alimentatore regolabile / Batteria | Prima di collegare l'uscita allo XIAO, regolare il trimmer del modulo XL7015 finché la tensione d'uscita è esattamente **$5.10\text{V} - 5.20\text{V}$**. | [ ] |
| **9** | **Integrazione Finale con BMS e Batteria** | Sketch Emulatore Definitivo | Lettura corretta telemetria JBD a 9600 baud (`0xDD 0x03`) e trasmissione frame CAN verso ESC. | [ ] |
