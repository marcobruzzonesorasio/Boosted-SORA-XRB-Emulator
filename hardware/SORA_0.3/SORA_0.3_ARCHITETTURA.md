# BOOSTED SORA 0.3 — Specifica di Architettura (Base Libre Solar BMS C1)

## 1. Obiettivo e Filosofia di Progetto
Realizzare una scheda BMS sostitutiva **all-in-one** con la stessa forma della scheda originale Boosted XR (`101103-4`), mantenendo **intatto il core di potenza e protezione** del progetto open-hardware **[Libre Solar BMS C1](https://github.com/LibreSolar/bms-c1)** (`v0.3.3`, licenza **CERN-OHL-W-2.0**, file sorgenti **KiCad 9.0**), per potersi appoggiare ai test già svolti da Libre Solar.

> **Nota sulla licenza:** derivando da `LibreSolar/bms-c1`, gli schemi e il PCB di `SORA 0.3` andranno rilasciati sotto licenza **CERN-OHL-W-2.0** con attribuzione a Libre Solar (Martin Jäger).

> **Nota di sicurezza (fusibile principale):** esattamente come `LibreSolar/bms-c1`, `SORA 0.3` **non** integra il fusibile di potenza sul PCB. È obbligatorio installare un **fusibile esterno in linea su `B+` (`50–60 A`, `≥ 60 V DC`)** il più vicino possibile al terminale positivo del pacco celle.

---

## 2. Mappa dei 5 Fogli KiCad di `SORA 0.3` (`rev 0.3.5` — Pre-Production SPICE Qualified)
Il riferimento completo (incluse librerie Espressif e Libre Solar) è clonato in:
- `SORA_0.3/reference/bms-c1/kicad/bms-c1.kicad_pro` (da aprire con **KiCad 9**)
- `SORA_0.3/reference/bms-firmware/` (riferimento per i registri di configurazione del `BQ76952`)
- **Pacchetto pronto per preventivo PCBA:** `SORA_0.3/production/` (Gerber+Drill `.zip`, ODB++ `.zip`, IPC-2581 `.zip`, BOM JLCPCB & Turnkey, CPL JLCPCB & Standard, `ISTRUZIONI_ORDINE_PCBA.md`).

| Foglio KiCad | Stato in `SORA 0.3` (`rev 0.3.5`) | Note |
| :--- | :---: | :--- |
| **`bq76952.kicad_sch`** | **Adattato (`13S` + `C29` `100 V` C0G)** | Front-end TI `BQ76952`, filtri RC `VC0..VC16` (`13S` con `VC13..VC15` chiusi su `C12+` tramite le rispettive resistenze `20 Ω`, `Vcell Mode = 0x8FFF`), `REGIN/1/2/18`, `TS1/2/3`, `BAT/PACK/LD`, `PDSG`, `ALERT`, `WAKE`/`BTN_LOW`. **Fix `rev 0.3.5`:** tutti i 7 condensatori `100 pF` (incluso `C29` su `/BQ76952/BAT` a `54.6 V`) portati a **`100 V` C0G** (`TCC0603COG101J101CT`, `C282495`). `Q1 = IRFL110TRPBF` (`C142548`), `S1 = TL3305AF260QG` (`C2886902`, `h = 3.8 mm`). **Nota firmware obbligatoria:** disabilitare *LD Load Detect Recovery* (poiché `LD` monitora `CHG_IN+`) e limitare `Cell Balance Max Cells = 3–4` / `Max Chip Temp = 75 °C`. |
| **`power-part.kicad_sch`** | **Adattato (`4× IPT015N10N5 100 V` + Fix `13S`)** | Stesso schema high-side con **4 MOSFET Infineon `IPT015N10N5` (`100 V`, `1.5 mΩ`, `C108964`, `rev 0.3.5`)** (2 CHG + 2 DSG): `+17..+21 V` di margine sul picco SCD `100–150 A` verificato in `ngspice`! Resistenze gate `47 Ω` (`C114623`) e pull-down `10 MΩ` (`C26097`) 100% in stock. TVS `D12 = SMCJ58A` (`C357975`), banco basso profilo `2s3p` **6× `4.7 µF 100 V X7R 1812`** (`C56..C61`, `C784101`) + resistore smorzamento **`R78 = 0.1 Ω 1 W 1206`** (`C2903496`), shunt Kelvin **`R45 = 200 µΩ 10 W`** (`WSLP5931L2000FEA`, `C413492`), pre-scarica **`R63 = 30 Ω 25 W`** (`PWR163S-25-30R0FE`, `C4252507`, `1.48 J` su `1000 µF` vs limite Bourns `4.5 J`, timeout `≤ 150–200 ms`), diodo ricircolo `D22 = MURS360T3G-FS` (`C7436549`). |
| **`power_supply.kicad_sch`** | **Aggiornato (`LMR38020 2 A` + `1210` + `500 kHz`)** | Buck sincrono TI **`LMR38020SDDAR`** (`C3192337`, `80 V`, `2 A`, `RT = 52.3 kΩ` → `500 kHz` esatti, `t_ON = 121 ns > 75 ns` min) con pin `EN` per spegnimento reale (`< 1 µA`), induttore `L2 = PRS8040-220MT` (`22 µH`, `2.2 A`, `8×8×4.0–4.3 mm`, `C96163`), condensatori `C17/C18` (`47 µF`, `CL32A476KPJNNNE`) e `C22/C23` (`2.2 µF 100 V`, `CL32B225KCJSNNE`) su footprint `C_1210_3225Metric`, `D9 = VSS8D3M10-M3/H` (`100 V 3 A`). Verificato in `ngspice`: `+3V3 = 3.297 V`, droop solo `24.9 mV` su burst Wi-Fi `+320 mA`. |
| **`esp32-s3.kicad_sch`** | **Adattato (`ESP32-S3-MINI-1-N8` + LED1 fix)** | **`ESP32-S3-MINI-1-N8`** (`C2913206`, antenna BLE/Wi-Fi integrata a filo bordo sinistro con keep-out rame su tutti e 4 i layer; tutti gli strapping pin `GPIO0/3/45/46` verificati puliti). `SN65HVD230` (CAN, `C12084`) con bypass **`C36` a `3.27 mm` dal pin `+3V3`**, USB-C nativo, `S2` (`RST`) e `S3` (`BOOT`) come piazzole SMD di emergenza. `GPIO10/11/12` riallineati al pinout reale di `LED1` (`rev 0.3.5`). |
| **`sora-0.3.kicad_sch`** (Root) | **Adattato (`R79` bleed + `D26` `3.6 V` + `LED1` fix)** | Pad potenza doppia faccia (`B+`, `B-`, `P+`, `P-`, `CHG_IN+`, `CHG_IN-`) con **gap `≥ 8.7 mm`**, **3 asole fresate `1.0 mm`**. Diodo carica **`D25 = MURS320-13-F`** (`C95637`) + **Zener `D26 = MMSZ4685T1G`** (`3.6 V` sharp `50 µA`, `C66886`, `rev 0.3.5` → `2.65 V` lineari a `54.6 V`). LDO USB **`U6 = TPMIC5219-3.6YM5`** (`C18212652`) + Schottky `D27 = B5819W` (`C8598`) + **bleed `R79 = 2.2 kΩ`** (`C4190`, `rev 0.3.5` → `VBUS = 0.0001 V` a cavo scollegato anche a `75 °C`). `J4` CAN a 2 piazzole SMD, **`LED1`** RGB 3528 (`S6-3528RGBTA`, `C2843672`, canali R/G/B corretti da datasheet p. 2), 5 LED SoC rosa (`GL0603UP01`, `C51933299`), `J1` (`SM20B-SRSS-TB`, `C160415`), `J3` (`USB4105-GF-A-120`, `C5184243`). |

---

## 3. Vincoli Meccanici, Termici e Fabbricazione (`101103-4` — `B2XR P101719-A`)
- **Dimensioni:** lunghezza **`154.0 mm`**, larghezza superiore **`74.0 mm`**, larghezza inferiore **`64.0 mm`**; 4 fori vite `H1..H4` (`M4`, Ø `4.3 mm`) + 2 asole centrali rettangolari. Pulsante `S1` a `-24.1 mm` dal vertice (misura foto teardown originale `lle/boostedBattery`: `-24.0 mm`, scarto `0.1 mm`).
- **Spessore componenti:** tutti i **`173`** componenti SMD sono **100% lato TOP** e basso profilo (`S1` = `3.80 mm`, `R63` = `4.03 mm`, `L2` `PRS8040` = `4.0 mm` nom. / `4.3 mm` max).
- **Connettore balance `J1` verificato 20/20 (da teardown ad alta risoluzione [`lle/boostedBattery`](https://github.com/lle/boostedBattery)):**
  - **Passo e modello confermati:** **`1.00 mm` JST SH (`SM20B-SRSS-TB`, `C160415`)** — passo misurato su foto macro `0.991 mm`, corpo `22.55 mm` (vs datasheet `22.0–22.8 mm`), flangia spina `23.74 mm` (vs `SHR-20V-S-B` `23.6 mm`).
  - **Piedinatura 20/20 e polarità confermate:** Pin 1 (sinistra vista Top, lato `B+`) = `CELL13` (`/C13+`) fino a Pin 20 (destra, lato `B-`) = `CELL0` (`/C1-`), inclusi i 3 termistori isolati a 2 fili (`9.4 kΩ` @ `~26 °C` → `10 kΩ` NTC compatibili nativamente con `BQ76952` riferito a `GND`): `Pin 5/6 = TS3-H/L`, `Pin 11/12 = TS2-H/L`, `Pin 18/19 = TS1-H/L`.
- **Confronto diretto con la scheda originale `101103-4` (`lle/boostedBattery`):**
  - Originale: `BQ76940` + `BQ76200`, `8× BSC057N08NS3G` (`R_path = 2.85 mΩ`, `80 V`), shunt `4× 4 mΩ = 1.0 mΩ`, pre-discharge `10× 300 Ω = 30 Ω`, fusibile SMD `Dexerials SFK-1245` (`45 A`), stop carica a `51.4–51.6 V` (`3.97 V/cella`), auto-shutdown in `SHIP MODE` dopo `60 s` senza ESC (`MDI_SHUTDOWN_EXPIRED`) o pressione lunga `S1` (`2000 ms`; accensione `200 ms`).
  - `SORA 0.3 rev 0.3.5`: `BQ76952` (integrato), `4× IPT015N10N5` (`R_path = 1.50 mΩ`, **`100 V`**, metà delle perdite rispetto all'originale con `+20 V` di margine valanga!), shunt `200 µΩ` (5× meno calore), pre-discharge `30 Ω 25 W` (`R63`), fusibile esterno `50–60 A`.
- **Stackup PCB (4 layer, `1.60 mm`, `JLC04161H-7628`, `ENIG`, min pista `0.20 mm`, min foro `0.30 mm`):**
  - Target ideale: **`2 oz` (`70 µm`) su tutti e 4 i layer** (con `IPT015N10N5` a `35 A` continui in box chiuso `45 °C`: `MOSFET Tj = 92.5 °C` senza pad, **`68.3 °C`** con pad termico verso lo chassis esterno; `50 A` continui con pad: **`96.3 °C`**).
  - Opzione economica validata: **`2 oz` esterni / `1 oz` interni** + **pad termico siliconico isolante `1.5–2.0 mm` (`k = 3–6 W/m·K`)** tra `B.Cu` (zona potenza) e il guscio esterno (`MOSFET Tj = 74.1 °C` @ `35 A` continui). *Vietato lo stackup `1 oz` (`Tj = 192 °C`).*
  - **Via Covering (`Q2/Q3/Q6/Q7`):** il footprint `Infineon_PG-HSOF-8-1_ThermalVias` ha già i `42` bollini `F.Paste` sfalsati a scacchiera tra i fori da `0.30 mm` e `B.Mask` chiusa → **non è necessario POFV** su 4-layer; usare **`Plugged`** (preferito) o **`Tented`** (standard).
  - **Verifiche `rev 0.3.5`:** KiCad 9 DRC (`0` errori, `0` non connessi, `0` parità, `0` sovrapposizioni courtyard), **Impedora `0.37.0`** (`Nothing to fix or check`, `0` fail/warning su stackup fisico integrato e JLCPCB/PCBWay/AISLER), **`ngspice` 6/6 scenari PASS**, **`63/63` codici LCSC in stock**, `519` via totali, esportati anche **ODB++** (Siemens PCBflow / Eurocircuits) e **IPC-2581**.
- **Unico controllo fisico residuo prima della chiusura meccanica definitiva:**
  - Altezza attuatore pulsante `S1` (`3.8 mm`) + `R63` (`4.03 mm`) / `L2` (`4.0–4.3 mm`) rispetto al gommino/coperchio dello chassis XR.

---

## 4. Assegnazione Pin Reale — `ESP32-S3-MINI-1-N8` (verificata da netlist `rev 0.3.5`)

| Funzione | Segnale `SORA 0.3` | GPIO `ESP32-S3` | Pin Modulo | Note |
| :--- | :--- | :---: | :---: | :--- |
| **Rilevamento Caricatore** | `/CHG_DETECT` | `GPIO1` (`ADC1_CH0`) | `5` | Partitore `100k/5.1k` + Zener sharp `3.6 V` (`MMSZ4685T1G`) → `2.65 V` lineari @ `54.6 V` (`> V_IH`) |
| **Alert `BQ76952`** | `/BQ76952/ALERT` | `GPIO2` | `6` | Interrupt guasti/eventi hardware |
| **CAN TX / RX / STB** (`SN65HVD230`) | `CAN_TX` / `CAN_RX` / `CAN_STB` | `GPIO4` / `GPIO5` / `GPIO6` | `8` / `9` / `10` | TWAI 250 kbps 29-bit; `CAN_STB` `LOW` in marcia |
| **Pulsante momentaneo** (`S1`) | `/BTN_LOW` | `GPIO7` | `11` | 1 click ON/OFF, 5 click pairing, breve SoC |
| **I²C SDA / SCL** (`BQ76952`) | `/I2C_SDA` / `/I2C_SCL` | `GPIO8` / `GPIO9` | `12` / `13` | Pull-up `2.2 kΩ`, CRC-8 |
| **LED RGB Principale** (`LED1`) | **`LED_BLUE`**, **`LED_RED`**, **`LED_GREEN`** | **`GPIO10`**, **`GPIO11`**, **`GPIO12`** | `14`, `15`, `16` | **Ordine reale `S6-3528RGBTA` (`rev 0.3.5`):** `GPIO10→R72(100 Ω)→Pin6(B)`, `GPIO11→R22(330 Ω)→Pin5(R)`, `GPIO12→R23(100 Ω)→Pin4(G)` (`3.5–4.1 mA`) |
| **5 LED SoC Rosa** (`LED4..LED8`) | `SOC_LED1..5` | `GPIO13`, `GPIO14`, `GPIO17`, `GPIO18`, `GPIO21` | `17, 18, 21, 22, 25` | `R73..R77 = 100 Ω` (`~3.5 mA`, PWM) |
| **USB nativo** (`J3`) | `USB_D-` / `USB_D+` | `GPIO19` / `GPIO20` | `23` / `24` | Flash/debug diretto (massa su `BAT-`, usare laptop a batteria o isolatore USB!) |
| **UART0 Debug** | `/UART_TX` / `/UART_RX` | `GPIO43` / `GPIO44` | `39` / `40` | Riservati debug seriale |
| **Recovery di emergenza** | `NRST` / `BOOT` | `EN` / `GPIO0` | `45` / `4` | Piazzole SMD `S2` (`RST`) e `S3` (`BOOT`) |

