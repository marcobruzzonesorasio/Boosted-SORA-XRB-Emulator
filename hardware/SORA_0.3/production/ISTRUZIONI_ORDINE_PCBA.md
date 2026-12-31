# Istruzioni Ordine Prototipo PCBA — BOOSTED SORA 0.3 (`rev 0.3.5` — Pre-Production Qualified)

Tutti i file in questa cartella sono verificati con:
- **KiCad 9 DRC:** `0` errori, `0` pad sconnessi, `0` errori di parità schema/PCB, `0` sovrapposizioni courtyard su **`173`** componenti SMD (`100%` Top).
- **Impedora `0.37.0`:** **`Nothing to fix or check`** (`0` fail, `0` warn su stackup fisico 4L `2 oz` ENIG e sui profili JLCPCB `7628`/`3313`, PCBWay 4L, AISLER 4L).
- **Qualifica Elettrica `ngspice` (6/6 scenari PASS) & Datasheet PDF ufficiali:**
  - `C27, C29, C32, C33, C35, C38, C53` (`100 pF`, incluso `C29` su `54.6 V BAT`) portati a **`100 V` C0G** (`TCC0603COG101J101CT`, `C282495`).
  - Aggiunto bleed **`R79 = 2.2 kΩ`** (`C4190`) su `/USB_3V3` → azzera il backfeed su `/USB_VBUS` (`0.0001 V`) e rispetta `VOUT − VIN ≤ +0.30 V` di `U6` anche a `75 °C`.
  - `Q2, Q3, Q6, Q7` aggiornati a Infineon **`IPT015N10N5` (`100 V`, `1.5 mΩ`, `C108964`)** → `+17..+21 V` di margine sul picco SCD `100–150 A`.
  - `D26` su `/CHG_DETECT` aggiornato a **`MMSZ4685T1G`** (`3.6 V` sharp `50 µA`, `C66886`) → `2.65 V` lineari a `54.6 V` (`> V_IH`).
  - `LED1` (`S6-3528RGBTA`) riallineato al pinout reale datasheet (`Pin 6=BLU/100 Ω/GPIO10`, `Pin 5=ROSSO/330 Ω/GPIO11`, `Pin 4=VERDE/100 Ω/GPIO12` → `3.5–4.1 mA` bilanciati).
- **DFM `2 oz` & Stock LCSC Live:** piste `≥ 0.20 mm` (limite JLCPCB `2 oz`: `0.16 mm`), fori `≥ 0.30 mm`, annular ring `≥ 0.15 mm`, gap HV power pad `≥ 8.7 mm`, **`63/63` codici LCSC verificati 100% IN STOCK** (`0` esauriti; costo puro componenti **`~$22.86/scheda`**).

---

## 1. File in questa cartella

| File | Quando usarlo |
| :--- | :--- |
| **`SORA_0.3_rev0.3.5_Gerbers_Drill.zip`** | **Carica per primo** su JLCPCB, PCBWay o NextPCB (10 layer Protel + foratura separata `PTH.drl` / `NPTH.drl` + `.gbrjob`). |
| **`SORA_0.3_rev0.3.5_ODB++.zip`** | **Archivio industriale ODB++** — ideale per verifica DFM indipendente su **Siemens PCBflow (`pcbflow.com` / motore Valor NPI)** ed **Eurocircuits Visualizer**. |
| **`SORA_0.3_rev0.3.5_IPC2581.zip`** | **Formato unificato IPC-2581** (fabbricazione + assemblaggio) per service industriali e tool DFM avanzati. |
| **`SORA_0.3_rev0.3.5_BOM_JLCPCB.csv`** | **BOM per JLCPCB** (`63` righe uniche, `173` parti SMD, **`100%` in stock**; costo puro componenti **`~$22.86/scheda`**). |
| **`SORA_0.3_rev0.3.5_CPL_JLCPCB.csv`** | **Pick & Place per JLCPCB** (`173` componenti solo lato `Top`, con correzioni di rotazione standard KiCad→JLCPCB). |
| **`SORA_0.3_rev0.3.5_BOM_Full_Turnkey.csv`** | BOM estesa con `Manufacturer`, `MPN`, `LCSC`, stock live e prezzi unitari — ideale per **PCBWay / NextPCB / Siemens PCBflow** o archivio. |
| **`SORA_0.3_rev0.3.5_CPL_Standard_KiCad.csv`** | Coordinate Pick & Place native KiCad (senza offset JLCPCB) — ideale per **PCBWay / Eurocircuits**. |

---

## 2. Configurazione passo-passo su JLCPCB

1. Vai su **[jlcpcb.com](https://jlcpcb.com)** → trascina **`SORA_0.3_rev0.3.5_Gerbers_Drill.zip`** (*Add Gerber file*).
2. Verifica che rilevi **`4 Layers`** e dimensioni **`74 × 154 mm`**.
3. Imposta i parametri PCB:
   - **PCB Qty:** `5` *(minimo)*
   - **PCB Thickness:** `1.6 mm`
   - **Outer Copper Weight:** **`2 oz`** *(OBBLIGATORIO — mai `1 oz`!)*
   - **Inner Copper Weight:** **`2 oz`** *(ideale: `Tj = 68.3 °C` @ 35 A con pad)* oppure **`1 oz`** *(più economico: `Tj = 74.1 °C` @ 35 A con pad termico verso il guscio esterno!)*
   - **Via Covering:** **`Plugged`** *(preferito)* oppure **`Tented`** *(standard/gratuito)*.
     > **Nota importante:** il footprint dei 4 MOSFET (`Infineon_PG-HSOF-8-1_ThermalVias`) ha già i `42` bollini di pasta saldante (`F.Paste`) sfalsati a scacchiera tra i fori da `0.30 mm` e `B.Mask` chiusa sul retro → **non serve `Epoxy Filled & Capped` (POFV)** su 4-layer! Tutti i fori sulla scheda sono **`≥ 0.30 mm`** e le piste **`≥ 0.20 mm`** → nessun sovrapprezzo micro-drill!
   - **Surface Finish:** **`ENIG-RoHS`** *(oro chimico: planarità ottimale per `BQ76952` passo 0.5 mm e `ESP32-S3-MINI-1` LGA)*.
4. Attiva **`PCB Assembly`**:
   - **PCBA Type:** `Standard` *(si seleziona in automatico con `2 oz` / `ENIG`)*
   - **Assembly Side:** **`Top Side`** *(100% dei 173 componenti è su Top!)*
   - **PCBA Qty:** **`2`** *(o `5` se dividete i prototipi in gruppo)*
   - **Confirm Parts Placement:** **`Yes`** *(FONDAMENTALE!)*
5. Clicca **Next** e carica:
   - **BOM File:** `SORA_0.3_rev0.3.5_BOM_JLCPCB.csv`
   - **CPL File:** `SORA_0.3_rev0.3.5_CPL_JLCPCB.csv`
6. Nella schermata **Component Selection**:
   - Controlla che tutte le 63 righe siano abbinate e disponibili a stock *(nota: `D9` `C3760174` e `R63` `C4252507` hanno scorte limitate ~58–98 pz, verificare prima del checkout)*.

---

## 3. Controllo OBBLIGATORIO nella "3D / 2D Placement Preview" prima di pagare

Prima del checkout, apri la **Placement Preview** interattiva di JLCPCB e verifica visivamente il pallino **Pin 1** / banda **Catodo** su questi componenti (se uno fosse ruotato, cliccaci sopra e ruotalo di `90°/180°` direttamente nel viewer!):

1. **`U4` (`BQ76952`, TQFP-48):** Pin 1 (pallino) in **alto a destra / lato `VC15-VC16`** (allinea il pallino col marker serigrafico sul PCB!).
2. **`U5` (`ESP32-S3-MINI-1-N8`):** **antenna PCB** sporgente verso il **bordo sinistro** della scheda (sopra la zona senza rame).
3. **`U3` (`LMR38020`, SOIC-8-EP) e `U1` (`SN65HVD230`, SOIC-8):** pallino Pin 1 allineato alla tacca/pallino serigrafico.
4. **`U6` (`TPMIC5219-3.6YM5`, SOT-23-5):** lato 3 pin a sinistra (`1=VIN` in alto a sinistra, `2=GND` centro, `3=EN` in basso a sinistra), lato 2 pin a destra (`5=VOUT` in alto a destra).
5. **`Q2, Q3, Q6, Q7` (`IPT015N10N5`, HSOF-8/TOLL):** **tab grande (Drain)** verso il centro (tra le due file di MOSFET), **pin Gate (Pin 1)** sul lato esterno (sinistra per `Q2/Q3`, destra per `Q6/Q7`).
6. **`Q1` (`IRFL110`), `Q12` (`ZXMP10A17GTA`) (SOT-223):** tab grande (Pin 2/4) verso **destra**.
7. **`Q10`, `Q11`, `D8` (SOT-23):** lato singolo pin (Pin 3) verso **destra**, lato 2 pin verso **sinistra**.
8. **Diodi (`D1..D27`) e LED (`LED4..LED8`):** banda **Catodo (K)** allineata alla barra/tacca sulla serigrafia (`D12`, `D22`, `D25` catodo lato `BAT+`/`PACK+`/`CHG+`; `D27` catodo lato `+3V3`!; `D26` catodo lato `/CHG_DETECT`; su `LED4..LED8` triangolo verde verso Pad 1 `GND`!).
9. **`LED1` (`S6-3528RGBTA`, 3528 6-pin):** **ATTENZIONE** — dal datasheet ufficiale Tuozhan p. 2, lo **smusso sul riflettore** indica **Pin 6 (Anodo Blu, in alto a destra)**; i **3 catodi (Pin 1, 2, 3)** stanno tutti a **sinistra (`GND`)** e i 3 anodi (Pin 6=B, 5=R, 4=G) a **destra** verso `R72/R22/R23`!
10. **`J1` (`SM20B-SRSS-TB`, 20 pin):** apertura del connettore rivolta verso il **bordo inferiore** della scheda.
11. **`J3` (`USB4105-GF-A`, USB-C):** bocca USB-C rivolta verso il **bordo destro** della scheda.
12. **`R63` (`PWR163S-25-30R0FE`, DPAK):** tab metallico grande (Pin 2) verso **destra**.

---

## 4. Promemoria Fisici & Firmware prima del collaudo finale

- **Unico controllo meccanico fisico prima di chiudere il guscio:** verificare l'altezza utile dell'attuatore `S1` (`TL3305AF260QG` = `3.8 mm`), `R63` (`4.03 mm`) e `L2` (`PRS8040-220MT`, nom. `4.0 mm` / max `4.3 mm`) rispetto al coperchio XR *(il passo `J1 = 1.00 mm` JST SH `SM20B-SRSS-TB` e la piedinatura 20/20 sono già verificati 100%)*.
- **Montaggio meccanico nello chassis XR:**
  - Interponi un **pad termico siliconico isolante da `1.5–2.0 mm` (`k = 3–6 W/m·K`)** tra il retro del PCB (`B.Cu`, zona MOSFET/Shunt/`D25`) e il **guscio esterno/piastra inferiore** (raffreddata dall'aria esterna) — **MAI** verso le celle 18650 (verso le celle metti un foglio isolante *fishpaper*/Kapton).
  - Installa obbligatoriamente un **fusibile principale esterno da `50–60 A` (`≥ 60 V DC`) in linea su `B+`** vicino alle celle.
- **Impostazioni firmware `BQ76952` per `rev 0.3.5`:**
  - **`Vcell Mode (0x9304) = 0x8FFF`** (mappatura 13S con `VC13..15` chiusi su `/C12+` e cella 13 su `VC16`).
  - **Shunt `R45` = `200 µΩ`** (`0.20 mΩ`, `WSLP5931L2000FEA`) → tarare `CC Gain` su `0.20 mΩ` (`SCD = 20 mV → 100 A`, `OCD1 = 8–10 mV → 40–50 A`).
  - **OBBLIGATORIO:** disabilitare *SCD/OCD Load Detect (`LD`) Auto-Recovery* (perché `R30`/`LD` è collegato a `CHG_IN+` per la sveglia da caricatore, non a `PACK+`): usare **latch-off** con riarmo da pulsante/MCU.
  - **Pre-scarica `PDSG` (`R63 = 30 Ω`):** impostare timeout hardware `PDSG_Timeout ≤ 150–200 ms` (ricarica `1000 µF` ESC al 95% in `92 ms`, `1.48 J` vs limite Bourns `4.5 J`).
  - **Bilanciamento celle:** limitare `Cell Balance Max Cells = 3` o `4` e `Cell Balance Max Chip Temp = 75 °C`.
- **Sicurezza USB-C:** `J3` condivide la massa con `BAT-` → durante il debug con batteria collegata usa il portatile **a batteria** (staccato dalla presa 230 V) oppure un **isolatore USB (`ADuM3160`)**.

