# BOOSTED SORA 0.3 (`rev 0.3.2`) — Verifica Virtuale Sicurezza/Termica & Guida Preventivo PCBA

Report tecnico completo sui due fronti richiesti, basato su **analisi diretta della geometria rame 4-layer** di [sora-0.3.kicad_pcb](kicad/sora-0.3.kicad_pcb), della **netlist completa** di [sora-0.3.kicad_sch](kicad/sora-0.3.kicad_sch) e sui **limiti reali dello skate Boosted XR** (`35 A / 1350 W` max scarica, `20 A` regen, caricatore `54.4 V / 2.2 A`).

---

# FRONTE 1 — Verifica Virtuale di Sicurezza e Tenuta Termica (Spazio Millimetrico Senz'Aria)

## 1.1 Premessa fisica: cosa succede in un box sigillato "senz'aria"
In un'intercapedine sigillata di `1.5–3.0 mm` (come il vano batteria Boosted XR) la convezione naturale **non si innesca** (numero di Rayleigh $Ra < 1708$): il calore esce dal PCB solo per **conduzione attraverso l'aria ferma + irraggiamento** verso le pareti dello chassis (`h_eq ≈ 9–12 W/m²·K` totali sulle due facce, ovvero **~2.5× peggio** rispetto al test su banco aperto di `LibreSolar/bms-c1`!).

C'è inoltre un secondo fattore spesso ignorato: durante una salita continua a **`35 A`** (`1350 W`), il pacco celle `13S2P` stesso (`R_pack ≈ 130 mΩ`) genera **`~159 W`** interni di calore proprio, portando l'aria/vano interno da `25 °C` verso **`45–55 °C`** nell'arco di 3–5 minuti. Per questo tutte le simulazioni di marcia intensa qui sotto assumono una temperatura del vano già calda di **`T_box = 45 °C`**.

---

## 1.2 Audit diretto delle sezioni di rame, via e distanze di isolamento (PCB reale)

Estratto tramite rasterizzazione a `0.5 mm` di tutti i poligoni e piste su `F.Cu`, `In1.Cu`, `In2.Cu`, `B.Cu` di [sora-0.3.kicad_pcb](kicad/sora-0.3.kicad_pcb):

### Portata di corrente e resistenza delle dorsali di potenza

| Percorso | Stackup `2/2/2/2 oz` (`70 µm` ovunque) | Stackup `2/1/1/2 oz` (`70/35/35/70 µm`) | Stackup `1/0.5/0.5/1 oz` (standard) | Via + PTH (corrente @ `35 A`) |
| :--- | :--- | :--- | :--- | :--- |
| **`/BAT+`** (`P1 → Q2/Q3`) | `A_min = 1.29 mm²` · `R = 0.54 mΩ` · `0.66 W` | `A_min = 0.89 mm²` · `R = 0.75 mΩ` · `0.92 W` | `A_min = 0.45 mm²` · `R = 1.50 mΩ` · `1.83 W` | `51` fori → **`0.69 A/via`** (OK) |
| **`/CHG+`** (`Q2/Q3 → Q6/Q7`) | `A_min = 4.83 mm²` · `R = 0.05 mΩ` · `0.06 W` | `A_min = 3.22 mm²` · `R = 0.07 mΩ` · `0.08 W` | `A_min = 1.61 mm²` · `R = 0.14 mΩ` · `0.17 W` | `179` fori → **`0.20 A/via`** (OK) |
| **`/PACK+`** (`Q6/Q7 → P3`) | `A_min = 1.05 mm²` · `R = 0.67 mΩ` · `0.82 W` | `A_min = 0.79 mm²` · `R = 0.95 mΩ` · `1.16 W` | `A_min = 0.39 mm²` · `R = 1.89 mΩ` · `2.32 W` | `45` fori → **`0.78 A/via`** (OK) |
| **`/BAT-`** (`P2 → R45`) | `A_min = 1.54 mm²` · `R = 0.10 mΩ` · `0.12 W` | `A_min = 1.16 mm²` · `R = 0.13 mΩ` · `0.16 W` | `A_min = 0.58 mm²` · `R = 0.26 mΩ` · `0.31 W` | `49` fori → **`0.71 A/via`** (OK) |
| **`/PACK-`** (`R45 → P4/P6`) | `A_min = 1.79 mm²` · `R = 0.08 mΩ` · `0.10 W` | `A_min = 1.33 mm²` · `R = 0.12 mΩ` · `0.14 W` | `A_min = 0.67 mm²` · `R = 0.23 mΩ` · `0.28 W` | `44` fori → **`0.80 A/via`** (OK) |
| **Totale rame @ 20 °C / 35 A** | **`1.44 mΩ`** (`1.76 W` a 20 °C / `2.15 W` a caldo) | **`2.02 mΩ`** (`2.46 W` a 20 °C / `3.11 W` a caldo) | **`4.02 mΩ`** (`4.9 W` → **7.1 W a caldo!**) | Tutti **`< 0.80 A/via`** (limite IPC: `1.5–2 A`) |

- **Carica (`P5 → D25 → /CHG+`):** pista `4.20 mm` (`F.Cu`) + zona `76 mm²` verso `D25.2`, e `2.60 mm` (`F.Cu`) → `3.40 mm` (`B.Cu`) da `D25.1` al piano `/CHG+`. Ampiamente sovradimensionata per `2.2 A` (regge fino a `8–10 A`).

### Distanze di isolamento (Clearance / Creepage vs IPC-2221B e IEC 60664-1 / UL 2271)
Per un pacco `13S` (`54.6 V` max, fascia `≤ 60 V DC`):
- **Minimo pad-to-pad esposto su `F.Cu` (`HV+` ↔ `HV-/GND`):** **`1.20 mm`** (`D2.1` `/BAT+` ↔ `C38.2` `GND`), `1.32 mm` (`C34.1` ↔ `C48.2`), `1.45 mm` (`R30.2` ↔ `U6.2`).
  - Requisito **IPC-2221B** (`51–100 V` esterno non rivestito): `0.60 mm` → **margine 2×**.
  - Requisito **IEC 60664-1** (`60 V DC`, Pollution Degree 2, FR4 CTI IIIa/IIIb): clearance `0.20 mm`, creepage `1.20 mm` → **conforme** (con una spruzzata di *conformal coating* acrilico/siliconico dopo il collaudo si passa a margine >3× anche con umidità/condensa!).
- **Pad di potenza a saldare `P1..P6`:** gap uniforme **`4.00 mm`** + **3 asole fresate da `1.0 mm`** tra `B+↔P+`, `P+↔CHG+`, `P-↔B-`.
- **Zone e piste interne/sotto solder mask:** zone HV `0.50 mm`, piste HV `0.30 mm` (requisito IPC-2221B interno `0.13 mm` → **margine 2.3–3.8×**).

---

## 1.3 Simulazione Termica 2D a Elementi Finiti (su mappa rame reale)

Il solutore 2D accoppiato elettro-termico calcola la diffusione del calore sui 4 layer reali di rame includendo l'aumento di resistenza a caldo sia dei 4 MOSFET `IPT012N08N5` (`R_ds(on)` `+0.65 %/K`, caso peggiore da datasheet `1.20 mΩ @ 25 °C` con sbilanciamento 52%/48%) sia del rame (`+0.393 %/K`).

![Mappa Termica 2D SORA 0.3 — 4 scenari critici in box chiuso senz'aria](../../docs/images/sora03_thermal_map.png)

| Scenario simulato (a regime termico nel box chiuso) | `P_tot` | MOSFET `Tj` *(max 175°C)* | Shunt `R45` *(max 170°C)* | Diodo `D25` `Tj` *(max 150°C)* | `BQ76952` `Tj` *(rec. ≤85°C)* | `ESP32-S3` *(max 85°C)* | Esito |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **A. Crociera `15 A`** (`2 oz`, `T_box=35°C`, **NO pad**) | `1.42 W` | **`45.9 °C`** | `42.1 °C` | `41.8 °C` | `45.2 °C` | `48.0 °C` | **OTTIMO** |
| **B. Salita/Pro `35 A` continui** (`2 oz`, `T_box=45°C`, **NO pad**) | `5.26 W` | **`86.3 °C`** | `71.2 °C` | `71.6 °C` | `65.9 °C` | `69.4 °C` | **SICURO** |
| **C. Salita/Pro `35 A` continui** (`2/1/1/2 oz`, `T_box=45°C`, **NO pad**) | `6.36 W` | **`101.5 °C`** | `75.9 °C` | `80.9 °C` | `67.8 °C` | `72.9 °C` | **CALDO** *(margine ridotto)* |
| **D. Salita/Pro `35 A` continui** (`2 oz`, `T_box=45°C`, **CON Thermal Pad**) | `4.95 W` | **`65.1 °C`** | `57.6 °C` | `55.6 °C` | `56.1 °C` | `59.4 °C` | **ECCELLENTE** (`-21 °C`!) |
| **E. Salita/Pro `35 A` continui** (`2/1/1/2 oz`, `T_box=45°C`, **CON Thermal Pad**) | `5.84 W` | **`70.3 °C`** | `58.7 °C` | `58.8 °C` | `56.3 °C` | `60.9 °C` | **OTTIMO** *(risparmia su PCB!)* |
| **F. Ricarica `2.2 A` + bilanciamento 6 celle** (`2 oz`, `T_amb=30°C`, **NO pad**) | `3.60 W` | `50.2 °C` | `43.4 °C` | **`77.9 °C`** | **`82.9 °C`** | `63.7 °C` | **OK** *(limitare a 3–4 celle sim.)* |
| **G. Ricarica `2.2 A` + bilanciamento 6 celle** (`2 oz`, `T_amb=30°C`, **CON Pad**) | `3.64 W` | `38.7 °C` | `34.3 °C` | **`68.5 °C`** | **`75.7 °C`** | `56.6 °C` | **OTTIMO** |
| **H. Abuso estremo `50 A` continui** (`2 oz`, `T_box=45°C`, **NO pad**) | `11.47 W` | **`140.0 °C`** | `101.3 °C` | `104.9 °C` | `86.3 °C` | `91.1 °C` | **CRITICO** *(FR4 `Tg≈135°C`, ESP32 >85°C)* |
| **I. Abuso estremo `50 A` continui** (`2 oz`, `T_box=45°C`, **CON Pad**) | `10.02 W` | **`88.4 °C`** | `70.7 °C` | `67.6 °C` | `63.5 °C` | `67.7 °C` | **SICURO** (`-52 °C`!) |
| **J. PCB `1/0.5/0.5/1 oz` economico** (`35 A` continui, **NO pad**) | `10.95 W` | **`173.5 °C`** | `97.2 °C` | `127.0 °C` | `72.9 °C` | `83.0 °C` | **DISTRUTTIVO — VIETATO** |

### Le 4 conclusioni termiche fondamentali per il montaggio reale nello skate
1. **A `35 A` (limite massimo reale della Boosted XR!) la scheda `2 oz` regge anche SENZA aria e SENZA pad** (`86 °C` sui MOSFET a regime continuo infinito, che nella realtà non si raggiunge nemmeno perché una batteria XR da `267 Wh` a `1350 W` si scarica completamente in ~11 minuti, mentre la costante di tempo termica del PCB è ~6–7 minuti).
2. **Un pad termico siliconico da `1.5–2.0 mm` (`k = 3–6 W/m·K`, elettricamente isolante!) fa miracoli — MA VA MESSO DAL LATO GIUSTO:**
   - Mettilo tra il retro del PCB (`B.Cu`, zona `Q2/Q3/Q6/Q7`, `R45`, `D25`) e il **guscio esterno / piastra inferiore dello chassis** (lambita dall'aria di corsa a 20–30 km/h): abbatte i MOSFET di **`-21 °C`** a `35 A` (`86 → 65 °C`) e di **`-52 °C`** a `50 A` (`140 → 88 °C`), e ti permette perfino di usare lo stackup più economico **`2 oz` esterni / `1 oz` interni** restando a **`70 °C`**!
   - **NON** incollare termicamente il BMS contro le celle 18650: durante una salita le celle producono `~150 W` e si scaldano più del BMS; verso le celle metti invece un foglio isolante (*fishpaper* / Kapton).
3. **In ricarica + bilanciamento**, il punto più caldo non sono i MOSFET ma il **`BQ76952` (`83 °C`)** se bilancia 6 celle contemporaneamente, e `D25` (`78 °C`). Configura nel firmware del `BQ76952`:
   - `Cell Balance Max Cells` = **`3` o `4`** (porta `BQ76952 Tj` sotto `68 °C`!).
   - `Cell Balance Max Chip Temp` = **`75 °C`** (pausa automatica hardware integrata nel chip!).
4. **I due termistori a bordo `RT1` (MOSFET) e `RT2` (Shunt) tracciano perfettamente i punti caldi:** `RT1` legge entro **`1.5 °C`** rispetto alla temperatura del PCB sotto i MOSFET, quindi una soglia hardware `OTINT / OTD` a `80 °C` su `RT1` protegge la scheda con enorme margine.

---

## 1.4 Le 5 Criticità Elettriche / di Sicurezza scoperte dalla simulazione (con fix immediati!)

L'audit della netlist e la simulazione transitoria (cortocircuito `100–150 A`, reverse leakage a caldo, rail USB-C) hanno fatto emergere **5 punti reali** che **nessuna ispezione visiva avrebbe mostrato**, ma che si risolvono **quasi tutti cambiando solo 3–4 codici componente in BOM (zero modifiche al layout PCB!)**:

> [!CAUTION]
> ### Criticità #1 (ALTA — Cortocircuito / Load Dump): `R78 = 1.0 Ω` + `D12 = SMCJ70A` → picco fino a `113–139 V`!
> - **Cosa abbiamo scoperto simulando lo stacco di un cortocircuito (`L_bat = 0.5 µH`):**
>   - Quando i MOSFET aprono `100 A` (o `150 A`) in `300 ns`, la corrente induttiva del cavo batteria si scarica sul banco `C56..C61` passando per **`R78 = 1.0 Ω`**. Il salto istantaneo `I × R78` spinge `BAT+` a **`113.2 V`** (a `100 A`) e **`139.0 V`** (a `150 A`) — **oltre l'Absolute Maximum Rating di `85 V`** di `BQ76952` (`U4`) e `LMR38010` (`U3`), scaricando picchi da `3.3–6.9 kW` su un resistore `1206` da `0.25 W`!
>   - Inoltre `SMCJ70A` era dimensionato da Libre Solar per pacchi **16S (`67.2 V`)** e inizia a intervenire solo a `78–86 V`. Su un pacco **13S (`54.6 V` max)** è troppo alto.
> - **Fix drop-in (0 modifiche al PCB, stesso footprint!):**
>   1. **`R78`**: sostituire `1 Ω` con **`0.10 Ω` `1206` anti-surge / metal-strip** (oppure un semplice ponticello **`0 Ω` `1206`**).
>   2. **`D12`**: sostituire `SMCJ70A` con **`SMCJ58A`** (`V_RWM = 58 V`, `V_BR = 64.4 V`, stesso footprint `SMC`, LCSC `C357975`).
> - **Risultato simulato con il fix:**
>   - A `100 A` SCD: picco scende da **`113.2 V` → `71.9 V`** (`< 80 V`, totalmente sicuro!).
>   - Anche a `150 A` SCD: picco scende da **`139.0 V` → `79.9 V`** (`< 80 V`!).

> [!WARNING]
> ### Criticità #2 (ALTA — Falso rilevamento caricatore a caldo): `D25` (`SS510` Schottky) perde corrente inversa a `75–85 °C`
> - **Cosa succede:** uno Schottky da `100 V` come `SS510` ha una corrente inversa `I_R` fino a `500 µA` già a `25 °C` e **`1–5 mA` a `85 °C`** (quando i MOSFET vicini sono caldi!). Sul nodo `/CHG_IN+` verso massa c'è solo il partitore `R70 + R71 = 105.1 kΩ`: bastano **`25 µA`** per far salire `CHG_IN+` a `2.6 V` (svegliando il pin `LD` del `BQ76952`!) e **`500 µA`** per portare `CHG_IN+` a **`52 V`** (falso `CHG_DETECT` sull'`ESP32-S3` mentre stai andando sullo skate, e connettore di ricarica esterno in tensione a vuoto!).
> - **Fix drop-in (0 modifiche al PCB, stesso footprint `D_SMC`!):**
>   - Sostituire `D25` (`SS510`) con un **diodo al silicio ultra-veloce a bassissima corrente inversa** in package `SMC`, es. **`ES3D`** (`200 V`, `3 A`, LCSC `C212743`, `I_R < 10 µA @ 85 °C` → `V_leak < 1 V`!) oppure **`MURS320`**. Dissipa `~1.85 W` a `2.2 A` (circa `+0.4 W` rispetto a `SS510`, tranquillamente gestiti dalla pista da `4.2 mm` + pad termico, `Tj ≈ 78–85 °C`).

> [!CAUTION]
> ### Criticità #3 (OBBLIGO FIRMWARE): Pin `LD` del `BQ76952` (`R30`) è su `/CHG_IN+`, non su `/PACK+`
> - **Perché è stato fatto:** in `SORA 0.3` il pin `LD` (`R30`) è collegato a `/CHG_IN+` in modo che inserire il caricatore svegli il `BQ76952` dallo `SHUTDOWN`.
> - **Rischio nascosto:** se l'ESC va in cortocircuito su `PACK+` e nel firmware `BQ76952` è attivo il **recupero automatico basato sul pin `LD`** (*Load Detect Recovery*), il chip abilita il pull-up interno su `LD`, vede la porta caricatore scollegata (`105 kΩ` → sale sopra `1.45 V`) e **crede che il cortocircuito sia sparito**, richiudendo ripetutamente i MOSFET sul corto!
> - **Regola firmware obbligatoria:** disabilitare *SCD/OCD Load Detect Recovery* nei registri `BQ76952` e impostare **latch-off permanente** (riarmo solo da pulsante `S1` o da `ESP32-S3` dopo verifica della tensione su `PACK+` / pre-scarica `PDSG` con timeout `≤ 300 ms` per proteggere `R63`!).

> [!IMPORTANT]
> ### Criticità #4 (MEDIA — Bench flashing via USB-C): `U6` (`AP2112K-3.3`) + `D27` (`MBR0520L`) porta `+3V3` sotto `3.0 V`!
> - **Cosa succede:** quando alimenti la scheda solo da USB-C (senza batteria, per programmarla al computer), il diodo `D27` (`MBR0520L`) cade di `0.33–0.38 V` → `+3V3` scende a **`2.85–2.97 V`** sotto picco CPU/Flash/BLE, **sotto il minimo garantito di `3.00 V`** dell'`ESP32-S3-MINI-1-N8` (rischio brown-out o flash instabile).
> - **Fix drop-in (0 modifiche al PCB, stesso footprint `SOT-23-5` e stesso pinout `1=IN, 2=GND, 3=EN, 5=OUT`!):**
>   - Sostituire `U6` con un **LDO da `3.6 V`** (es. **`TLV75536PDBVR`** o **`ME6211C36M5G`** / **`MIC5219-3.6YM5`**): `3.60 V − 0.35 V = 3.25 V` stabili su tutta la gamma di carico (`> 3.15 V` anche a picco `350 mA`), mantenendo `D27` polarizzato inversamente quando c'è la batteria (`U3 = 3.30 V`).

> [!WARNING]
> ### Criticità #5 (OPERATIVA & DOCUMENTALE — Sicurezza durante test e collaudo)
> 1. **USB-C riferita a `BAT-`:** la massa del connettore USB-C `J3` è direttamente `BAT-`. Quando il pacco batterie è collegato, **non collegare mai** un PC fisso o un portatile con alimentatore a terra contemporaneamente al caricatore/alimentatore da banco (usa il Mac a batteria staccato dalla presa, o un isolatore USB `ADuM3160`).
> 2. **Fusibile principale esterno obbligatorio:** installare un fusibile veloce da **`50–60 A` (`≥ 60 V DC`, es. Littelfuse MIDI / BF1 o fusibile lama/lamellare in linea)** il più vicino possibile al polo positivo `B+` delle celle.
> 3. **Nota pinout per il futuro firmware:** la tabella GPIO in [SORA_0.3_ARCHITETTURA.md](SORA_0.3_ARCHITETTURA.md) era rimasta a una bozza precedente; il cablaggio reale sullo schema `rev 0.3.2` è: `CHG_DETECT=GPIO1`, `ALERT=GPIO2`, `CAN=GPIO4/5/6`, `SW_PWR=GPIO7`, `I2C=GPIO8/9`, `LED_RGB=GPIO10/11/12`, `SOC_LED1..5=GPIO13,14,17,18,21`, `USB=GPIO19/20`.

## 1.5 Altri strumenti gratuiti se vuoi fare verifiche virtuali indipendenti
Se vuoi incrociare i numeri con tool terzi di settore:
- **TI WEBENCH Power Designer** (web gratuito) → inserisci `LMR38010`, `Vin = 36–55 V`, `Vout = 3.3 V`, `Iout = 0.5 A`, `L = 22 µH`, `R_RT = 52.3 kΩ` per verificare stabilità di fase, ripple ed efficienza del buck.
- **Saturn PCB Design Toolkit** (gratuito) → per verificare a mano IPC-2152 (corrente piste/via) e IPC-2221B (clearance/creepage).
- **KiCad 9 Simulation (`ngspice` integrato)** → già presente nella tua installazione di KiCad 9 per eventuali analisi AC/transitorie su singoli blocchi.
- **Collaudo progressivo reale sul primo prototipo (fondamentale!):** prima di chiudere lo chassis XR, alimentatore da banco limitato in corrente (`50 V / 0.5 A`), poi test carico elettronico `15 A → 35 A` con termocoppia/termocamera su `Q2/Q3/Q6/Q7`, `R45`, `D25`, `U4`, `U3`.

---

# FRONTE 2 — Come Estrapolare da KiCad 9 i File per un Preventivo PCBA (JLCPCB e Alternative)

## 2.1 Audit della BOM attuale: cosa va sistemato PRIMA di esportare!

L'analisi automatica della BOM e del Pick & Place (`POS`) estratti da [sora-0.3.kicad_pcb](kicad/sora-0.3.kicad_pcb) ha rivelato **4 dettagli cruciali** (uno evita un errore grave d'ordine, gli altri fanno risparmiare **`~$100–150`** sul preventivo!):

1. **Ottima notizia — Assemblaggio SMD 100% SOLO LATO TOP!**
   - Tutti i **`172` componenti SMD reali** sono su **`F.Cu` (Top)** (`0` componenti elettrici su `B.Cu`: su Bottom c'è solo il logo serigrafico `LOGO2`). Questo abbatte drasticamente il costo PCBA su JLCPCB (*Single-Sided Assembly*).
2. **TRAPPOLE DA RIMUOVERE DALLA BOM (non sono componenti da montare!):**
   - **`P1, P2, P3, P4`** hanno ancora ereditato dallo schema LibreSolar l'MPN/LCSC dei vecchi morsetti a vite Würth (**`225852-E` / `C3217898`**)! Se caricassi la BOM oggi, JLCPCB proverebbe a montare 4 enormi morsetti sulle piazzole piatte!
   - Vanno marcati **`Exclude from BOM`** (o rimossi dal CSV): `P1..P6`, `FID1, FID2`, `H1..H4`, `LOGO1, LOGO2`, `NT1`, `S2, S3`, `J4`.
3. **Ottimizzazione costi JLCPCB (`Basic` vs `Extended Parts` = `$3` per ogni codice Extended!):**
   - Oggi ci sono **68 righe BOM reali**, di cui **4 sono duplicati identici** (stesso valore ma footprint/nome diverso):
     - `C53` (`100pF`) = stesso di `C27,C29,C32...` (`C296717`)
     - `C54,C55` (`1uF`) = stesso di `C30,C47` (`C5673`)
     - `R23,R72..R77` (`100R`) = stesso di `R19,R20,R38,R44`
     - `R71` (`5.1k`) = stesso di `R27,R35,R53,R54`
   - Inoltre **36 righe non hanno ancora il codice `LCSC`**: mappando tutti i resistori `0603/1206` e condensatori standard `0603` sui **JLCPCB Basic Parts** (`$0` di fee di caricamento bobina invece di `$3`/codice!), risparmi circa **`$80–105`** secchi già dal primo prototipo.
4. **2 componenti "speciali" da gestire consapevolmente (stock LCSC):**
   - **`R45` (`WSLP5931L3000FEA` — shunt Kelvin `300 µΩ`)**: di norma **non a stock standard su LCSC**. Hai 2 opzioni:
     - *Opzione economica (consigliata per prototipo):* lasciarlo **DNP** su JLCPCB e comprarlo su Mouser/DigiKey (`~€3.50`, ha 4 pad grandi facilissimi da saldare a mano con stagno/aria calda!).
     - *Opzione tutto-incluso:* usare **JLCPCB Global Sourcing** (aggiunge ~5–10 giorni e ~`$25–35` di gestione).
   - **`R63` (`PWR163S-25-40R0FE` — resistore pre-scarica `40 Ω`)**: il taglio `40 Ω` spesso manca su LCSC, ma il fratello identico **`PWR163S-25-47R0FE` (`47 Ω`, LCSC `C4164470`)** è spesso disponibile (e `47 Ω` va benissimo: limita il picco di pre-scarica a `1.15 A` invece di `1.35 A`!). In alternativa, anche `R63` è un grande D2PAK facilissimo da saldare a mano insieme a `R45`.
   - Verificare a schermo anche lo stock live di **`LMR38010SDDAR` (`C3192337`)** (se momentaneamente esaurito, il pin-to-pin **`LMR38020SDDAR`** 2 A ha lo stesso identico footprint/pinout e spesso ha molto più stock!).

---

## 2.2 Come estrarre i file da KiCad 9 (due strade)

Per chiedere un preventivo assemblato a **JLCPCB** servono esattamente **3 upload** (4 tipi di file):
1. **`Gerber + Drill` (`.zip`)** → fabbricazione del PCB nudo 4-layer.
2. **`BOM.csv`** (`Comment, Designator, Footprint, LCSC Part #`) → lista componenti da comprare/montare.
3. **`CPL.csv`** (`Designator, Mid X, Mid Y, Layer, Rotation`) → coordinate Pick & Place della macchina SMT.

### Strada A (Consigliata — 1 click, evita errori di rotazione!): Plugin KiCad 9
1. Apri KiCad 9 → finestra principale → **`Plugin and Content Manager`** (Gestore Plugin).
2. Cerca e installa **`JLCPCB Fabrication Toolkit`** (oppure **`KiCad JLCPCB Tools`** di *Bouni* — se non compare, aggiungi il repo `https://raw.githubusercontent.com/Bouni/bouni-kicad-repository/main/repository.json` nelle impostazioni del gestore).
3. Riavvia il PCB Editor di [sora-0.3.kicad_pcb](kicad/sora-0.3.kicad_pcb): apparirà l'icona del plugin nella barra in alto.
4. Clicca l'icona → il plugin:
   - genera automaticamente lo **`.zip` Gerber + Drill** con le estensioni esatte richieste da JLCPCB;
   - esporta **`bom.csv`** e **`positions.csv` (CPL)** applicando **automaticamente le correzioni di rotazione** (`+90° / 180° / -90°`) tra la libreria KiCad e l'orientamento delle bobine JLCPCB (questo è il #1 motivo per cui chi esporta a mano si ritrova integrati o diodi girati di 90°!).
   - *Alternativa immediata:* posso anche generarti io direttamente tutta la cartella `production/` pulita con `kicad-cli` + script Python verificato, pronta da trascinare su JLCPCB, appena approvi i 4 fix BOM sopra!

### Strada B (Manuale nativa KiCad 9 — valida per JLCPCB, PCBWay, NextPCB, Eurocircuits)
1. **Gerber:** nel PCB Editor → `File → Fabrication Outputs → Gerbers (.gbr)`:
   - Layer da spuntare: `F.Cu`, `In1.Cu`, `In2.Cu`, `B.Cu`, `F.Paste`, `F.Silkscreen`, `B.Silkscreen`, `F.Mask`, `B.Mask`, `Edge.Cuts`.
   - Opzioni: spunta *Use Protel filename extensions*, *Subtract soldermask from silkscreen*, *Plot footprint values/references*; format `4.6 (unit mm)`. Clicca **Plot**.
2. **Drill (Foratura):** nella stessa finestra clicca **Generate Drill Files**:
   - Format: `Excellon`, Units: `Millimeters`, Zeros: `Decimal format`, spunta *PTH and NPTH in single file* (oppure separati), *Generate Map File* non necessario. Clicca **Generate Drill File**.
   - Comprimi tutti i `.gbr`/Protel + `.drl` in un unico file **`SORA_0.3_gerbers.zip`**.
3. **CPL (Pick & Place):** `File → Fabrication Outputs → Component Placement (.pos)`:
   - Format: `CSV`, Units: `Millimeters`, Files: `Single file for board`, spunta *Exclude DNP*, *Only SMD* (attenzione: poi rimuovi `P1..P6`, `FID1/2`, `LOGO2` dal CSV e rinomina le colonne in `Designator,Val,Package,Mid X,Mid Y,Rotation,Layer` per JLCPCB).
4. **BOM:** nello Schematic Editor → `Tools → Generate BOM` (o `kicad-cli sch export bom`), poi sistema le colonne in `Comment,Designator,Footprint,LCSC Part #`.

---

## 2.3 Parametri da selezionare sul sito JLCPCB (e trucchi per non buttare soldi!)

Quando trascini `SORA_0.3_gerbers.zip` su [jlcpcb.com](https://jlcpcb.com):

| Voce sul configuratore JLCPCB | Scelta consigliata per `SORA 0.3` | Perché / Impatto sul prezzo |
| :--- | :--- | :--- |
| **Layers** | **`4`** *(ma fai una prova preventivo anche a `6`!)* | Vedi nota **POFV** sotto! |
| **Dimensions / Qty** | `74 × 154 mm` · **`5` PCB nudi** *(minimo)* | Per PCBA puoi scegliere di **assemblare solo `2` schede su `5`**! |
| **PCB Thickness** | **`1.6 mm`** | Come da progetto (`1.58–1.60 mm`). |
| **Outer Copper Weight** | **`2 oz`** (`70 µm`) | **Obbligatorio** (con `1 oz` a 35 A i MOSFET arrivano a `173 °C`!). |
| **Inner Copper Weight** | **`2 oz`** *(ideale)* **oppure `1 oz`** *(economico + thermal pad)* | Con `1 oz` interno + thermal pad verso lo chassis resti a **`70 °C` @ 35 A** risparmiando sensibilmente sul PCB nudo! |
| **Via Covering (Via-in-Pad)** | **`Epoxy Filled & Capped (POFV)`** | Necessario per i 42 via nei pad drain di `Q2/Q3/Q6/Q7`. **Trucco JLCPCB:** su **4-layer** il POFV ha un sovrapprezzo fisso (`~$40–55`), mentre su **6-layer è GRATIS**! Verifica sul carrello quale delle due opzioni costa meno a parità di rame! *(Nota: su 4L/2oz controlla se la nostra pista minima `0.20 mm` e via `0.30 mm` passano senza extra — già verificato: `0` piste `< 0.20 mm`, `0` via `< 0.30 mm`, tutto dentro la fascia standard 2oz `≥ 0.16 mm`!)* |
| **Surface Finish** | **`ENIG-RoHS`** *(consigliato)* o `LeadFree HASL` | `ENIG` (oro chimico) garantisce planarità perfetta per `BQ76952` (TQFP-48 passo `0.5 mm`), `ESP32-S3-MINI-1` (LGA), `IPT012N08N5` (TOLL) e ottima saldabilità manuale sui pad `P1..P6`. |
| **PCB Assembly** | **ON → `Top Side Only`**, **`2` pcs** | 100% dei componenti è su Top! |
| **PCBA Type** | **`Standard`** *(automatico con 2oz / ENIG / POFV)* | `Economic` è limitato a `1 oz` / HASL verde. |
| **Confirm Parts Placement** | **SÌ (gratuito o `$1.50` — FONDAMENTALE!)** | Prima di pagare, apri la **3D / 2D Placement Preview** di JLCPCB e controlla visivamente il pallino **Pin 1** su: `U4` (`BQ76952`), `U5` (`ESP32-S3-MINI-1`), `U3` (`LMR38010`), `U6` (`LDO`), `U1` (`SN65HVD230`), `Q2/Q3/Q6/Q7`, `D1..D27`, `LED1`, `LED4..LED8`, `J1`, `J3`! |

### Stima indicativa di budget (2 prototipi assemblati + 3 PCB nudi di scorta)
- **JLCPCB (BOM ottimizzata con Basic Parts + `R45` saldato a mano):**
  - 5 PCB 4-layer `2 oz` + ENIG + POFV: **`~$90–140`** *(spesso ~`$25–40` meno scegliendo `2/1/1/2 oz` o provando 6-layer con POFV incluso)*.
  - Setup + montaggio SMT 2 schede + `~20–25` Extended Parts residui (`× $3`): **`~$85–115`**.
  - Costo puro componenti per 2 schede (`BQ76952`, 4× `IPT012N08N5`, `ESP32-S3-MINI-1`, `LMR38010`, passivi): **`~$65–90`**.
  - Spedizione rapida + IVA/dogana UE (IOSS / DDP): **`~$50–75`**.
  - **Totale indicativo JLCPCB (2 schede assemblate + 3 nude):** **`~€270–380`** *(contro `~€450+` se non pulissi la BOM dai duplicati/Extended/morsetti `P1..P4`!)*.
- **Alternative valide da confrontare con gli stessi identici file:**
  - **PCBWay** (Cina): ottimo supporto su **turnkey misto** (ti compra automaticamente `WSLP5931` e `PWR163S` da DigiKey/Mouser senza che tu debba saldare nulla a mano), ma di solito leggermente più caro di JLCPCB (`~+15–30%`) su 2 pezzi.
  - **NextPCB** (Cina): spesso molto competitivo su 4-layer `2 oz` + assemblaggio chiavi in mano con componenti HQOnline/DigiKey.
  - **Aisler / Eurocircuits** (UE, niente dogana): qualità eccellente ma per 2 prototipi assemblati 4L `2 oz` con 65 linee BOM i costi di setup europei partono facilmente da `€600–1000+`.
