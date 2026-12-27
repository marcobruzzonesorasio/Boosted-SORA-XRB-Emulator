# Istruzioni Ordine Prototipo PCBA — BOOSTED SORA 0.3 (`rev 0.3.4`)

Tutti i file in questa cartella sono verificati con:
- **KiCad 9 DRC:** `0` errori, `0` pad sconnessi, `0` errori di parità schema/PCB, `0` sovrapposizioni courtyard su 172 componenti SMD.
- **Impedora `0.37.0`:** **`Nothing to fix or check`** (`0` fail, `0` check su stackup fisico 4L `2 oz` ENIG e sui profili JLCPCB `7628`/`3313`, PCBWay, AISLER).
- **DFM `2 oz` & IPC-2221B:** piste `≥ 0.20 mm` (limite JLCPCB `2 oz`: `0.16 mm`), fori `≥ 0.30 mm`, annular ring `≥ 0.15 mm`, gap pad-to-pad fine-pitch `≥ 0.175 mm` (`U4` `0.20 mm`, `J3` `0.175 mm`), gap HV power pad `≥ 8.7 mm`, **100% dei 64 codici LCSC** verificati in stock e allineati ai footprint (inclusi `C17/C18/C22/C23` aggiornati a `1210`).

---

## 1. File in questa cartella

| File | Quando usarlo |
| :--- | :--- |
| **`SORA_0.3_rev0.3.4_Gerbers_Drill.zip`** | **Carica per primo** su JLCPCB, PCBWay o NextPCB (10 layer Protel + foratura separata `PTH.drl` / `NPTH.drl` + `.gbrjob`). |
| **`SORA_0.3_rev0.3.4_ODB++.zip`** | **Archivio industriale ODB++** — ideale per verifica DFM indipendente su **Siemens PCBflow (`pcbflow.com` / motore Valor NPI)** ed **Eurocircuits Visualizer**. |
| **`SORA_0.3_rev0.3.4_IPC2581.zip`** | **Formato unificato IPC-2581** (fabbricazione + assemblaggio) per service industriali e tool DFM avanzati. |
| **`SORA_0.3_rev0.3.4_BOM_JLCPCB.csv`** | **BOM per JLCPCB** (`64` righe uniche: `22` Basic `$0`, `4` Preferred `$0`, `38` Extended; costo puro componenti **`~$40.28/scheda`**). |
| **`SORA_0.3_rev0.3.4_CPL_JLCPCB.csv`** | **Pick & Place per JLCPCB** (`172` componenti solo lato `Top`, con correzioni di rotazione standard KiCad→JLCPCB). |
| **`SORA_0.3_rev0.3.4_BOM_Full_Turnkey.csv`** | BOM estesa con `Manufacturer`, `MPN`, `LCSC`, prezzi unitari — ideale per **PCBWay / NextPCB / Siemens PCBflow SupplyFrame** o archivio. |
| **`SORA_0.3_rev0.3.4_CPL_Standard_KiCad.csv`** | Coordinate Pick & Place native KiCad (senza offset JLCPCB) — ideale per **PCBWay / Eurocircuits**. |

---

## 2. Configurazione passo-passo su JLCPCB

1. Vai su **[jlcpcb.com](https://jlcpcb.com)** → trascina **`SORA_0.3_rev0.3.4_Gerbers_Drill.zip`** (*Add Gerber file*).
2. Verifica che rilevi **`4 Layers`** e dimensioni **`74 × 154 mm`**.
3. Imposta i parametri PCB:
   - **PCB Qty:** `5` *(minimo)*
   - **PCB Thickness:** `1.6 mm`
   - **Outer Copper Weight:** **`2 oz`** *(OBBLIGATORIO — mai `1 oz`!)*
   - **Inner Copper Weight:** **`2 oz`** *(ideale)* oppure **`1 oz`** *(più economico: sicuro a `70 °C` @ 35 A abbinato al pad termico siliconico verso il guscio esterno!)*
   - **Via Covering:** **`Plugged`** *(preferito)* oppure **`Tented`** *(standard/gratuito)*.
     > **Nota importante:** il footprint dei 4 MOSFET (`Infineon_PG-HSOF-8-1_ThermalVias`) ha già i `42` bollini di pasta saldante (`F.Paste`) sfalsati a scacchiera tra i fori da `0.30 mm` e `B.Mask` chiusa sul retro → **non serve `Epoxy Filled & Capped` (POFV)** su 4-layer! Tutti i fori sulla scheda sono **`≥ 0.30 mm`** e le piste **`≥ 0.20 mm`** → nessun sovrapprezzo micro-drill!
   - **Surface Finish:** **`ENIG-RoHS`** *(oro chimico: planarità ottimale per `BQ76952` passo 0.5 mm e `ESP32-S3-MINI-1` LGA)*.
4. Attiva **`PCB Assembly`**:
   - **PCBA Type:** `Standard` *(si seleziona in automatico con `2 oz` / `ENIG`)*
   - **Assembly Side:** **`Top Side`** *(100% dei 172 componenti è su Top!)*
   - **PCBA Qty:** **`2`** *(assembli 2 prototipi e tieni 3 PCB nudi di riserva)*
   - **Confirm Parts Placement:** **`Yes`** *(FONDAMENTALE!)*
5. Clicca **Next** e carica:
   - **BOM File:** `SORA_0.3_rev0.3.4_BOM_JLCPCB.csv`
   - **CPL File:** `SORA_0.3_rev0.3.4_CPL_JLCPCB.csv`
6. Nella schermata **Component Selection**:
   - Controlla che tutte le 64 righe siano abbinate e disponibili a stock (se un singolo codice fosse temporaneamente esaurito, JLCPCB ti propone subito un equivalente pin-to-pin).

---

## 3. Controllo OBBLIGATORIO nella "3D / 2D Placement Preview" prima di pagare

Prima del checkout, apri la **Placement Preview** interattiva di JLCPCB e verifica visivamente il pallino **Pin 1** / banda **Catodo** su questi componenti (se uno fosse ruotato, cliccaci sopra e ruotalo di `90°/180°` direttamente nel viewer!):

1. **`U4` (`BQ76952`, TQFP-48):** Pin 1 (pallino) in **alto a destra / lato `VC15-VC16`** (allinea il pallino col marker serigrafico sul PCB!).
2. **`U5` (`ESP32-S3-MINI-1-N8`):** **antenna PCB** sporgente verso il **bordo sinistro** della scheda (sopra la zona senza rame).
3. **`U3` (`LMR38010`, SOIC-8-EP) e `U1` (`SN65HVD230`, SOIC-8):** pallino Pin 1 allineato alla tacca/pallino serigrafico.
4. **`U6` (`TPMIC5219-3.6YM5`, SOT-23-5):** lato 3 pin a sinistra (`1=VIN` in alto a sinistra, `2=GND` centro, `3=EN` in basso a sinistra), lato 2 pin a destra (`5=VOUT` in alto a destra).
5. **`Q2, Q3, Q6, Q7` (`IPT012N08N5`, HSOF-8/TOLL):** **tab grande (Drain)** verso il centro (tra le due file di MOSFET), **pin Gate (Pin 1)** sul lato esterno (sinistra per `Q2/Q3`, destra per `Q6/Q7`).
6. **`Q1` (`IRFL110`), `Q12` (`ZXMP10A17GTA`) (SOT-223):** tab grande (Pin 2/4) verso **destra**.
7. **`Q10`, `Q11`, `D8` (SOT-23):** lato singolo pin (Pin 3) verso **destra**, lato 2 pin verso **sinistra**.
8. **Diodi (`D1..D27`) e LED (`LED4..LED8`):** banda **Catodo (K)** allineata alla barra/tacca sulla serigrafia (`D12`, `D22`, `D25` catodo lato `BAT+`/`PACK+`/`CHG+`; `D27` catodo lato `+3V3`!).
9. **`LED1` (`S6-3528RGBTA`, 3528 6-pin):** smusso Pin 1 in **alto a sinistra** (i 3 catodi sono tutti a sinistra verso `GND`).
10. **`J1` (`SM20B-SRSS-TB`, 20 pin):** apertura del connettore rivolta verso il **bordo inferiore** della scheda.
11. **`J3` (`USB4105-GF-A`, USB-C):** bocca USB-C rivolta verso il **bordo destro** della scheda.
12. **`R63` (`PWR163S-25-30R0FE`, DPAK):** tab metallico grande (Pin 2) verso **destra**.

---

## 4. Promemoria Fisici & Firmware prima del collaudo finale

- **Prima di confermare l'ordine PCB:** misura con il calibro sulla `101103-4` originale il passo del connettore balance (`J1`: `1.00 mm` JST SH vs `1.25 mm`) e l'altezza utile del pulsante `S1` (`TL3305AF260QG` è `3.8 mm`).
- **Montaggio meccanico nello chassis XR:**
  - Interponi un **pad termico siliconico isolante da `1.5–2.0 mm` (`k = 3–6 W/m·K`)** tra il retro del PCB (`B.Cu`, zona MOSFET/Shunt/`D25`) e il **guscio esterno/piastra inferiore** (raffreddata dall'aria esterna) — **MAI** verso le celle 18650 (verso le celle metti un foglio isolante *fishpaper*/Kapton).
  - Installa obbligatoriamente un **fusibile principale esterno da `50–60 A` (`≥ 60 V DC`) in linea su `B+`** vicino alle celle.
- **Impostazioni firmware `BQ76952` per `rev 0.3.3`:**
  - **Shunt `R45` = `200 µΩ`** (`0.20 mΩ`, `WSLP5931L2000FEA`) → tarare `CC Gain` su `0.20 mΩ` (`SCD = 20 mV → 100 A`, `OCD1 = 8–10 mV → 40–50 A`).
  - **OBBLIGATORIO:** disabilitare *SCD/OCD Load Detect (`LD`) Auto-Recovery* (perché `R30`/`LD` è collegato a `CHG_IN+` per la sveglia da caricatore, non a `PACK+`): usare **latch-off** con riarmo da pulsante/MCU.
  - **Pre-scarica `PDSG` (`R63 = 30 Ω`):** impostare timeout hardware `PDSG_Timeout ≤ 300 ms`.
  - **Bilanciamento celle:** limitare `Cell Balance Max Cells = 3` o `4` e `Cell Balance Max Chip Temp = 75 °C`.
- **Sicurezza USB-C:** `J3` condivide la massa con `BAT-` → durante il debug con batteria collegata usa il portatile **a batteria** (staccato dalla presa 230 V) oppure un **isolatore USB (`ADuM3160`)**.
