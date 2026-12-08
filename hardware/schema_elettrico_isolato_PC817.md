# SCHEMA ELETTRICO DEFINITIVO v5.0 E LAYOUT PCB CARRIER (65.0 × 56.0 mm)
**Progetto**: Restauro Batteria Boosted Board XR (13S2P) con Smart BMS JBD SP14S004 + Seeed Studio XIAO ESP32-S3 + Modulo CAN MCU-230  
**Stato**: Validato con prototipo fisico "BOOSTED - SORA 0.1" + Aggiornato a **"BOOSTED - SORA 0.2"** con Buck XL7015 reale ($40.0 \times 12.5\text{ mm}$), Diodo e Resistenze con fori allargati a passo $\ge 8.5\text{ mm}$, e serigrafia parlante su tutte le connessioni esterne.

---

## 1. Rappresentazione Grafica del Circuito Completo (v5.0 SORA 0.2)

```
========================================================================================================================
                     ARCHITETTURA A DOPPIO DOMINIO DI MASSA + ZERO AUTOSCARICA INVERNALE (3x PC817)
========================================================================================================================

                                             +-------------------------+
                                             |  PACCO CELLE 13S2P LG   |
                                             |  (40.0V - 54.6V Max)    |
                                             +-------------------------+
                                                 +                 -
                        (B+ Diretto, +50V)       |                 | (B- Diretto)
  +----------------------------------------------+                 |
  |                                                                |
  |   ========================================================     |
  |   DOMINIO 1: MASSA CELLE (B- / BMS_GND)                        |
  |   ========================================================     |
  |                                                                v
  |                                                   [ B- ]  [ JBD BMS SP14S004 ]
  |                                                               (Porta SWITCH 2-Pin)
  |                                                                     ^
  |                                                                     |
  |                                                        [ SW1: Switch a Scatto ON/OFF ]
  |                                                        (Posizione PCB: X=32.5, Y=20.5 mm)
  |                                                                     |
  |                                                       MOSFET Scarica/Carica Interni
  |                                                                     |
  |                                                               [ C- / P- ]
  |                                                                     | (Massa Commutata)
  |   ========================================================          |
  |   BARRIERA OTTICA GALVANICA (3x PC817 - 5000 Vrms)                  |
  |   ========================================================          |
  |                                                                     |
  |   [CANALE 1: BMS_TX -> XIAO D7/RX]                                  |
  |   BMS UART Pin 3 (TX) ---> (1) Anodo U1                             |
  |                                U1: PC817 (• Pin 1 su Silk)          |
  |   BMS UART Pin 4 (B-) ---> (2) Catodo U1                            |
  |                                                                     |
  |                            XIAO 3V3 ---------> (4) Collettore U1    |
  |                                                    U1: PC817        |
  |                            XIAO D7 (GPIO44) <- (3) Emettitore U1    |
  |                                                      |              |
  |                                                      +-[ R2: 2.2kΩ Passo 8.5mm ]+---> C- (XIAO GND)
  |                                                                     |
  |   [CANALE 2: XIAO D6/TX -> BMS_RX]                                  |
  |   XIAO 3V3 -----[ R3: 470Ω Passo 8.5mm ]-----> (1) Anodo U2         |
  |                                                    U2: PC817 (• Pin 1)
  |   XIAO D6 (GPIO43) --------------------------> (2) Catodo U2        |
  |                                                                     |
  |   BMS UART Pin 2 (BMS_RX) <------------------- (4) Collettore U2    |
  |      |                                             U2: PC817        |
  |      |   [CANALE 3: INTERRUTTORE OTTICO PULL-UP + LED STATO (U3)]   |
  |      |   XIAO D3 (GPIO4) -[ R5: 470Ω Passo 8.5mm ]---> (1) Anodo U3  |
  |      |                                                U3: PC817     |
  |      |   XIAO GND (C-) -----------------------------> (2) Catodo U3 |
  |      |                                                              |
  |      |   BMS UART Pin 1 (V+) -[ R4: 20kΩ Passo 8.5mm ]-> (4) Coll.  |
  |      |                                                   U3: PC817  |
  |      +<---------------------------------------------- (3) Emett. U3 |
  |      |                                                              |
  |      +--->|-- [ LED1: LED Verde Stato + Clamp ~2.1V ]               |
  |               (Posizione PCB: X=32.5, Y=11.5 mm)                    |
  |      |                                                              |
  |   BMS UART Pin 4 (B-) <---------------------------------------------+ (Catodo LED1 + Pin 3 U2 + Pin 2 U1)
  |                                                                     |
  |   ========================================================          |
  |   DOMINIO 2: MASSA COMUNE COMMUTATA (C- / ESC_GND)                  |
  |   ========================================================          |
  |                                                                     |
  |   [ALIMENTAZIONE LOGICA: BUCK XL7015 REALE (40.0 x 12.5 mm)]        |
  |   - In alto a SX: VIN- (GND / C-) a X=13.0, Y=7.0 mm                |
  |   - In alto a DX: VIN+ (+50V da B+) a X=25.5, Y=7.0 mm              |
  |   - In basso a SX: VOUT- (GND / C-) a X=13.0, Y=47.0 mm             |
  |   - In basso a DX: VOUT+ (+5V) a X=25.5, Y=47.0 mm                  |
  |         |                                                           |
  |         +--->|-- [ D_BUCK: Schottky SS14 / 1N5819 Passo 9.0 mm ]    |
  |         |        (Protezione Back-feeding USB Mac)                  |
  |         v                                                           |
  |   [ Pin 5V ]                                  [ Pin GND ]           |
  |   +-----------------------------------------------------------------+
  |   |            SEEED STUDIO XIAO ESP32-S3 (Saldato SMD Piatto)      |
  |   |                                                                 |
  |   |  3V3 (3.3V) ----> 3V3 Modulo Transceiver MCU-230 + U1/R3        |
  |   |  GND        ----> GND Modulo Transceiver MCU-230 ---------------+
  |   |  D1 (GPIO2) ----> CTX Modulo MCU-230                            |
  |   |  D2 (GPIO3) <---- CRX Modulo MCU-230                            |
  |   |  D3 (GPIO4) ----> R5 (470Ω) -> U3 Anodo (U3_CTRL / Blink)       |
  |   +-----------------------------------------------------------------+
  |               |
  |               v
  |   +-----------------------------------------------------------------+
  |   |        MODULO TRANSCEIVER CAN 3.3V (SN65HVD230 / MCU-230)       |
  |   |                                                                 |
  |   |  * Modifica Integrata su PCB: Pin 8 Rs PONTICELLATO A GND (C-)  |
  |   |  * 6 Piedini in linea 2.54 mm con serigrafia MCU-230 INLINE     |
  |   +-----------------------------------------------------------------+
  |               |                  |
  |               | CAN-H (Giallo)   | CAN-L (Bianco)
  |               v                  v
  ===================================================================
      CONNETTORE USCITA VERSO ESC ORIGINALE BOOSTED MINI X / XR
  ===================================================================
      * Alimentazione di Potenza ESC (Cavi Grossi Diretti):
        - Rosso Potenza:         B+ Diretto (+50V)
        - Nero Potenza:          C- Commutato (Massa di potenza ESC)
      * Piazzola PCB [ESC CAN] (SOLO 2 PIN — Bordo Alto-Destro Y=3.0 mm):
        - Pin 1 (CH - Giallo):   CAN-H (da SN65HVD230 Pin 5)
        - Pin 2 (CL - Bianco):   CAN-L (da SN65HVD230 Pin 6)
        - NOTA SERIGRAFATA: Il cavetto Blu sottile dell'ESC NON va collegato!
========================================================================================================================
```

---

## 2. Tabella Completa Componenti (BOM) e Funzioni SORA 0.2

| Sigla | Componente | Valore / Modello | Dominio | Funzione e Posizionamento sul PCB ($65,0 \times 56,0\text{ mm}$ - SORA 0.2) |
| :--- | :--- | :--- | :--- | :--- |
| **U2** | Optoisolatore #2 | **PC817 (DIP-4)** | Ponte `C-` $\to$ `B-` | Isola `XIAO D6 (GPIO43)` $\to$ `BMS_RX`. **Impronta validata OK sul prototipo**. Pallino rosso `• Pin 1` evidente in serigrafia. |
| **U3** | Optoisolatore #3 | **PC817 (DIP-4)** | Ponte `C-` $\to$ `B-` | **Interruttore Zero-Drain Invernale**: attiva il pull-up solo a logica accesa. **Impronta validata OK**. Pallino rosso `• Pin 1`. |
| **U1** | Optoisolatore #1 | **PC817 (DIP-4)** | Ponte `B-` $\to$ `C-` | Isola `BMS_TX` $\to$ `XIAO D7 (GPIO44)`. **Impronta validata OK**. Pallino rosso `• Pin 1`. |
| **R2** | Resistenza | **$2,2\,\text{k}\Omega$ ($1/4\text{W}$)** | Dominio 2 (`C-`) | Pull-down `D7`. **Passo allargato a $8,5\text{ mm}$** con fori $\varnothing 1.0\text{ mm}$. Serigrafia `R2 (2.2k)`. |
| **R3** | Resistenza | **$470\,\Omega$ ($1/4\text{W}$)** | Dominio 2 (`C-`) | Limitatrice LED `U2`. **Passo allargato a $8,5\text{ mm}$** con fori $\varnothing 1.0\text{ mm}$. Serigrafia `R3 (470R)`. |
| **R4** | Resistenza | **$20\,\text{k}\Omega$ ($1/4\text{W}$)** | Dominio 1 (`B-`) | Pull-up serie $V+$. **Passo allargato a $8,5\text{ mm}$** verticale a $X=31.5\text{ mm}$. Serigrafia `R4 (20k)`. |
| **R5** | Resistenza | **$470\,\Omega$ ($1/4\text{W}$)** | Dominio 2 (`C-`) | Limitatrice LED `U3`. **Passo allargato a $8,5\text{ mm}$** con fori $\varnothing 1.0\text{ mm}$. Serigrafia `R5 (470R)`. |
| **D_BUCK**| Diodo Schottky | **1N5819 / SS14 ($1\text{A}$)**| Dominio 2 (`C-`) | Protezione porta USB. **Passo allargato a $9,0\text{ mm}$** tra $X=29.5$ e $X=38.5\text{ mm}$. Serigrafia `D_BUCK (SS14)` con banda catodica `K`. |
| **LED1** | LED Verde Stato/Clamp | **LED Verde 3mm** | Dominio 1 (`B-`) | Allineato alla finestrella originale **$(X=32,5\text{ mm}; Y=11,5\text{ mm})$**. **Validato OK**. |
| **SW1** | Interruttore ON/OFF | **Switch a Scatto** | Dominio 1 (`B-`) | Allineato al pulsante originale **$(X=32,5\text{ mm}; Y=20,5\text{ mm})$**. **Validato OK**. |
| **U_XIAO**| Microcontrollore | **Seeed XIAO ESP32-S3** | Dominio 2 (`C-`) | Quadrante basso-destro con porta USB-C esposta a destra ($X=65,0\text{ mm}$). **Validato OK**. Serigrafia `--> USB-C PORT`. |
| **U_CAN** | Transceiver CAN | **MCU-230 (`SN65HVD230`)** | Dominio 2 (`C-`) | 6 piedini in fila $2,54\text{ mm}$. **Validato OK**. Serigrafia `MCU-230 (6-PIN INLINE)`. |
| **U_BUCK**| Step-Down DC-DC | **XL7015 Reale ($40.0 \times 12.5\text{ mm}$)**| Dominio 2 (`C-`) | In alto a SX `VIN-`, in alto a DX `VIN+ (50V)`, in basso a SX `VOUT-`, in basso a DX `VOUT+ (5V)`. Serigrafia parlante su tutti i 4 pin. |
| **C_IN** | Condensatore Ingresso | **$33\,\mu\text{F} / 100\text{V}$** | Dominio 2 (`C-`) | Saldato sdraiato su piazzole PCB dedicate (`CIN+` e `CIN-`) a passo $8.0\text{ mm}$. |
| **C_OUT** | Condensatore Uscita | **$100\,\mu\text{F} / 50\text{V}$** | Dominio 2 (`C-`) | Saldato sdraiato su piazzole PCB dedicate (`COUT+` e `COUT-`) a passo $8.0\text{ mm}$. |

---

## 3. Vincoli Meccanici 1:1 Definitivi (SORA 0.2)

1. **Ingombro Esterno PCB**: **$65,0\text{ mm}$ (Larghezza X) $\times$ $56,0\text{ mm}$ (Altezza Y)**.
2. **Marchio Serigrafico Top Silk**: **`BOOSTED - SORA 0.2`** posizionato a $X=41,0\text{ mm}, Y=29,0\text{ mm}$.
3. **Fori Viti di Fissaggio ($7,5\text{ mm}$ dai bordi esterni, $Y = 32,5\text{ mm}$ dal bordo alto)**:
   - **Foro SX**: **$X = 7,5\text{ mm}$, $Y = 32,5\text{ mm}$** ($\varnothing 3,6\text{ mm}$, clearance di $5.5\text{ mm}$ rispetto all'XL7015).
   - **Foro DX**: **$X = 57,5\text{ mm}$, $Y = 32,5\text{ mm}$** ($\varnothing 3,6\text{ mm}$).
4. **Posizioni Piazzole con Serigrafia Parlante**:
   - **`B+C- BUCK`**: `C- GND (NERO)` a $X=16.5\text{ mm}$ e `B+ 50V (ROSSO)` a $X=22.5\text{ mm}$.
   - **`ESC CAN`**: `CH (GIALLO)` e `CL (BIANCO)` con avviso `BLU: NON COLLEGARE!`.
   - **`BMS UART`**: Serigrafia completa `1:V+  2:RX  3:TX  4:B-`.
   - **`BMS SW`**: Serigrafia `SW1  SW2`.

---

## 4. File EasyEDA Aggiornati nel Progetto

Nella cartella [`EasyEDA/`](file:///Users/marco/Desktop/BOOSTED/EasyEDA) è disponibile:
1. **Layout PCB Definitivo v5.0 (SORA 0.2)**:
   - [`PCB_Boosted_XRB_PCB_65x55mm_EasyEDA_v5.0_SORA02.json`](file:///Users/marco/Desktop/BOOSTED/EasyEDA/PCB_Boosted_XRB_PCB_65x55mm_EasyEDA_v5.0_SORA02.json)
2. **Documentazione Interattiva & Grafica**:
   - [`schema_elettrico_grafico.html`](file:///Users/marco/Desktop/BOOSTED/schema_elettrico_grafico.html) (Visualizzatore bilingue Schema Elettrico + PCB SORA 0.2 con quote reali)

