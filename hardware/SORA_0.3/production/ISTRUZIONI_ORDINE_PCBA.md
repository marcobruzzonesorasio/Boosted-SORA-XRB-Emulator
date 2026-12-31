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
3. **Compila esattamente tutti i parametri della scheda PCB** (verificati 1:1 sui Gerber `rev 0.3.5` — `519` via `≥ 0.30/0.60 mm`, piste `≥ 0.20 mm`, `4` slot passanti PTH su `J3` USB-C):

| Parametro JLCPCB | Valore Esatto da Selezionare | Motivazione Tecnica (`SORA 0.3 rev 0.3.5`) |
| :--- | :--- | :--- |
| **Base Material** | **`FR-4`** | Vetronite standard multi-layer (mai Aluminum/Flex/Rogers). |
| **Layers** | **`4`** | 4 layer rame (`F.Cu`, `In1.Cu`, `In2.Cu`, `B.Cu`) — rilevato in automatico dallo ZIP. |
| **High Precision PCB** | **`No`** *(Standard)* | Piste `≥ 0.20 mm`, fori `≥ 0.30 mm`: nessun requisito `3 mil` / alta precisione. |
| **Dimensions** | **`74 × 154 mm`** *(auto-rilevato `74.15 × 154.15 mm`)* | Compilato in automatico dal file `Edge_Cuts.gm1` (mezzeria taglio esattamente `74.0 × 154.0 mm`). |
| **PCB Qty** | **`5`** | Quantità minima standard PCB (in `PCB Assembly` puoi poi scegliere di assemblare `2` o `5` schede). |
| **Product Type** | **`Industrial/Consumer electronics`** | Standard per prototipi/elettronica consumer (**non** selezionare Automotive/Medical/Aerospace, che aggiunge costi IATF/Class 3). |
| **Different Design** | **`1`** | Una sola scheda nell'archivio Gerber. |
| **Delivery Format** | **`Single PCB`** | Scheda singola (non pannellizzata). |
| **PCB Thickness** | **`1.6`** (`1.6 mm`) | Spessore standard su cui sono calcolati stackup, connettori e rigidità. |
| **PCB Color** | **`Green`** *(consigliato)* | Zero sovrapprezzo, consegna più rapida e miglior contrasto AOI con `2 oz` + `ENIG`. *(Black/Blue ok solo per estetica, possono aggiungere 1–2 giorni.)* |
| **Silkscreen** | **`White`** | Automatico su Green / Black / Blue. |
| **Material Type** | **`FR4-Standard TG 135-140`** *(oppure **`FR-4 TG155`**)* | Standard già idoneo (`Tj = 68–74 °C` @ `35 A` con pad); `TG155` è un ottimo upgrade opzionale in linea col core `NP-155F` dello stackup KiCad. |
| **Surface Finish** | **`ENIG-RoHS`** | **Raccomandato/obbligatorio** per la planarità di `U4 BQ76952` (TQFP-48 passo `0.5 mm`), `U5 ESP32-S3-MINI-1` (LGA) e MOSFET TOLL. |
| **Gold Thickness** | **`1 U"`** | Spessore oro chimico standard (`1 µin`) gratuito per ENIG (`2 U"` serve solo per contatti striscianti). |
| **High-spec Options** | **`No`** *(Standard)* | Non abbiamo micro-piste (`min = 0.20 mm`), micro-via (`min = 0.30 mm`) né BGA fine-pitch. |
| **Outer Copper Weight** | **`2 oz`** | **OBBLIGATORIO — mai `1 oz`!** Necessario per correnti `35–50 A` e dissipazione MOSFET/shunt. |
| **Inner Copper Weight** | **`2 oz`** *(ideale)* oppure **`1 oz`** *(economico)* | Con pad termico @ `35 A`: **`68.3 °C`** (`2 oz`) vs **`74.1 °C`** (`1 oz`). **Mai `0.5 oz`!** |
| **Specify Layer Sequence** | **`No`** *(oppure `Yes` con ordine sotto)* | I file usano estensioni Protel standard + `.gbrjob`. Se selezioni `Yes`: **`L1 = F_Cu.gtl` → `L2 = In1_Cu.g1` → `L3 = In2_Cu.g2` → `L4 = B_Cu.gbl`**. |
| **Specify Stackup** | **`No`** *(con `1 oz` inner: opzionale `JLC04161H-7628`)* | Nessuna linea RF/DDR a impedenza stretta (antenna `ESP32` integrata nel modulo, CAN `250 kbps`, USB-FS `12 Mbps` cortissima). Non serve usare l'**Impedance calculator**. Con `2 oz` inner JLCPCB applica automaticamente il proprio stackup 4L `2 oz`. |
| **Via Covering** | **`Plugged`** *(se disponibile/conveniente)* oppure **`Tented`** *(standard gratuito)* | **NON serve `Epoxy Filled & Capped` (POFV)**: i 4 MOSFET `PG-HSOF-8-1` hanno già `42` bollini `F.Paste` sfalsati a scacchiera tra i via da `0.30 mm` e `B.Mask` chiusa sul retro! |
| **Via Plating Method** | **`Standard`** | Placcatura elettrolitica standard `≥ 20 µm` (IPC-6012 Class 2); aspect ratio `1.6 / 0.3 = 5.3:1`, non serve Pulse Plating né Class 3. |
| **Min via hole size/diameter** | **`0.3mm/(0.4/0.45mm)`** | Il via più piccolo dell'intera scheda è **`0.30 mm` foro / `0.60 mm` pad** (`519` via + thermal via MOSFET/`U3`) → fascia standard gratuita! |
| **Board Outline Tolerance** | **`±0.2mm (Regular)`** | Tolleranza fresatura CNC standard gratuita, pienamente compatibile col vano batteria XR. |
| **Confirm Production file** | **`Yes`** *(consigliato)* | Gli ingegneri CAM JLCPCB ti inviano l'anteprima dei file di produzione finali prima di incidere il rame (utile con `2 oz` e slot USB-C). |
| **Mark on PCB** | **`Order Number`** | Gratuito. **NON** selezionare *Specify a location* (non c'è il segnaposto `JLCJLCJLCJLC` in serigrafia). Usa *Remove Order Number* solo se vuoi pagare per estetica. |
| **Electrical Test** | **`Flying Probe Test Fully Test`** | Standard gratuito: verifica continuità e isolamento al 100% su tutte le `131` reti. |
| **Gold Fingers** | **`No`** | Nessun connettore a pettine sul bordo scheda. |
| **Castellated Holes** | **`No`** | Nessun mezzo-foro metallizzato sul perimetro. |
| **Press-Fit Hole** | **`No`** | Nessun connettore a pressione (`H1..H4` sono semplici fori M4 da `4.3 mm`). |
| **Edge Plating** | **`No`** | Nessuna metallizzazione laterale del bordo PCB. |
| **Blind Slots** | **`No`** | Gli unici 4 slot ovali (`0.6×1.4 mm` e `0.6×1.7 mm`) sono i piedini schermatura **passanti** della USB-C `J3` in `PTH.drl`, non ciechi. |
| **UL Marking** | **`No`** | Non richiesto per prototipi open-hardware. |
| **Backdrill** | **`No`** | Usato solo su backplane GHz >10 Gbps. |
| **Humidity Indicator Card** | **`No`** | Non necessario per prototipi assemblati subito da JLCPCB. |
| **Advanced Options** | **`No` / Default su tutto** | Nessuna opzione speciale (no Peelable Mask, no Carbon Ink, no Countersink/Counterbore, no 4-Wire Kelvin, no Impedance Control). |
| **PCB Remark** | *(incolla la nota qui sotto)* | Nota sintetica in inglese per il team CAM (zero ambiguità su stackup e thermal via). |

   Testo consigliato per il campo **`PCB Remark`**:
   ```text
   4-layer BMS PCB (rev 0.3.5). Layer order: F_Cu.gtl (L1), In1_Cu.g1 (L2), In2_Cu.g2 (L3), B_Cu.gbl (L4). Separate PTH/NPTH drill files included. Thermal vias under Q2/Q3/Q6/Q7/U3 are 0.30mm with staggered checkerboard paste openings on F.Paste — standard tented/plugged OK, POFV not required.
   ```

4. Attiva **`PCB Assembly`**:
   - **PCBA Type:** `Standard` *(si seleziona in automatico con `2 oz` / `ENIG`)*
   - **Assembly Side:** **`Top Side`** *(100% dei `173` componenti è su Top!)*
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

