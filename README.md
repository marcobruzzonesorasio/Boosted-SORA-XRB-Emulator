# BOOSTED SORA — DIY Boosted Board XR Battery Emulator & Open-Hardware BMS

[![GitHub Repository](https://img.shields.io/badge/GitHub-Repository-181717?logo=github)](https://github.com/marcobruzzonesorasio/Boosted-SORA-XRB-Emulator)
[![Release v0.6.4](https://img.shields.io/badge/Release-v0.6.4%20(SORA%200.2)-brightgreen?logo=github)](https://github.com/marcobruzzonesorasio/Boosted-SORA-XRB-Emulator/releases)
[![License: MIT (SORA 0.2 & Firmware)](https://img.shields.io/badge/SORA%200.2%20%26%20FW-MIT-green.svg)](LICENSE)
[![License: CERN-OHL-W-2.0 (SORA 0.3 Hardware)](https://img.shields.io/badge/SORA%200.3%20HW-CERN--OHL--W--2.0-orange.svg)](hardware/SORA_0.3/LICENSE-CERN-OHL-W-2.0)
[![Status: Experimental / Work in Progress](https://img.shields.io/badge/Status-Experimental%20(Work%20in%20Progress)-blue.svg)]()

> **GitHub:** [marcobruzzonesorasio/Boosted-SORA-XRB-Emulator](https://github.com/marcobruzzonesorasio/Boosted-SORA-XRB-Emulator) · **Release:** [v0.6.4 (`SORA 0.2`)](https://github.com/marcobruzzonesorasio/Boosted-SORA-XRB-Emulator/releases) · **Feedback:** [GitHub Issues](https://github.com/marcobruzzonesorasio/Boosted-SORA-XRB-Emulator/issues)

Amateur open-hardware restoration project for a dead **Boosted Board Extended Range (XR / XRB)** 13S2P battery pack (`101103-4`, Boosted Mini X / V2 / Plus / Stealth CAN protocol).

| `SORA 0.3` (`rev 0.3.4`) — 4-Layer `2 oz` Replacement BMS *(Pre-Prototype CAD)* | 2D Electro-Thermal Simulation *(Sealed XR Cavity, `35 A` / `50 A` / Charge)* |
| :---: | :---: |
| <img src="docs/images/sora03_pcb_3d_iso.png" width="420" alt="BOOSTED SORA 0.3 rev 0.3.4 low-profile 3D isometric PCB view with BQ76952 and ESP32-S3-MINI-1"/> | <img src="docs/images/sora03_thermal_map.png" width="420" alt="2D electro-thermal simulation of BOOSTED SORA 0.3 BMS at 35A, 50A, and 2.2A charging in sealed enclosure"/> |

The repository keeps **two parallel tracks**:

1. **`BOOSTED SORA 0.2` (JBD Smart BMS + Isolated Carrier PCB + ESP32-S3)** — *Built and early road-tested (~10 km on a Mini X).* Bridges an off-the-shelf JBD `SP14S004` BMS to the Boosted ESC via CAN bus (`250 kbps`, 29-bit extended frames).
2. **`BOOSTED SORA 0.3` (`rev 0.3.4` — Single-Board Replacement BMS, `TI BQ76952` + `ESP32-S3-MINI-1`)** — *CAD-complete and virtually simulated only (NOT yet manufactured or tested).* A 4-layer `2 oz` KiCad 9 board matching the stock `101103-4` outline (`154 × 74/64 mm`), derived from [Libre Solar BMS C1](https://github.com/LibreSolar/bms-c1) (`CERN-OHL-W-2.0`). *(Previous snapshot preserved at tag [`v0.3.3-cad`](https://github.com/marcobruzzonesorasio/Boosted-SORA-XRB-Emulator/tree/v0.3.3-cad).)*

> **Disclaimer:** Everything here is **experimental and work-in-progress**. `SORA 0.2` only has ~10 km of early riding so far; `SORA 0.3` has never been fabricated or powered on. Working with 13S lithium-ion packs (54.6 V, high short-circuit current) carries serious fire and electrical hazards — use these files strictly at your own risk.

---

## Track 1 — `BOOSTED SORA 0.2` (JBD Smart BMS + ESP32-S3 Carrier)

Pairs the original 13S2P cell pack with a common-port **JBD `SP14S004`** Smart BMS, a **Seeed XIAO ESP32-S3**, an **SN65HVD230** CAN transceiver, and a `65 × 56 mm` carrier PCB using **3× `PC817` optocouplers** to keep galvanic isolation between `B-` (JBD UART) and `C-` (ESP32 / CAN).

- **Current state (`v0.6.4`):** On a Boosted Mini X (`ESC v2.3.3`), the pack registers as **`Extended Range` (`v.2.5.1.0`)**, pairs with the remote, reports real per-cell voltages and NTC temperatures, and completed ~10 km of early road riding. Status LED (`D4`) indicates ESC registration and charging/balancing state.
- **Known limitations (which motivated `SORA 0.3`):**
  - The JBD physical `SW` port behaved inconsistently, so power switching is currently done via the Xiaoxiang app.
  - Combined bulk required removing the inner bottom battery cover, shaving enclosure ribs, and adding a rubber gasket.
  - External series diodes on the charger are used to keep a ~52 V (~4.0 V/cell) ceiling for regenerative braking margin.
  - Missing OEM conveniences: CAN charging flag, remote shutdown, physical power button, and the 5 chassis SoC LEDs.

### Bench Test & Build Photos

| BlastOff Status (`v0.6.x` — Extended Range `v.2.5.1.0`) | Bench Wheel-Spin Test ([Full 33 s MP4](docs/media/mini_x_working_demo.mp4)) |
| :---: | :---: |
| <img src="docs/images/blastoff_xrb_v251_working.png" alt="BlastOff BLE screenshot showing Boosted Extended Range XR battery v2.5.1.0" width="250"/> | <img src="docs/images/mini_x_bench_demo.gif" alt="Bench test preview: Boosted Mini X wheels spinning with SORA 0.2 ESP32-S3 XRB emulator" width="260"/> |

| JBD Cell Check | Bench Load Test | Breadboard Prototype |
| :---: | :---: | :---: |
| <img src="docs/images/build_photo_01.jpg" width="230" alt="Boosted XR 13S2P cell voltages on JBD Smart BMS"/> | <img src="docs/images/build_photo_02.jpg" width="230" alt="13S2P battery pack bench discharge test"/> | <img src="docs/images/build_photo_03.jpg" width="230" alt="ESP32-S3 CAN breadboard prototyping on Boosted Mini X"/> |

| Assembled `SORA 0.2` PCB | Mounted in XR Tray | Trimmed Enclosure Ribs |
| :---: | :---: | :---: |
| <img src="docs/images/build_photo_04.jpg" width="230" alt="Assembled BOOSTED SORA 0.2 isolated carrier PCB"/> | <img src="docs/images/build_photo_05.jpg" width="230" alt="JBD Smart BMS and SORA 0.2 mounted inside Boosted XR battery tray"/> | <img src="docs/images/build_photo_06.jpg" width="230" alt="Trimmed internal plastic ribs inside Boosted XR battery enclosure"/> |

---

## Track 2 — `BOOSTED SORA 0.3` (`rev 0.3.4` — Single-Board Replacement BMS, KiCad 9)

A single-board replacement BMS shaped like the stock `101103-4` (`154 × 74/64 mm`, 172 SMD parts on Top only, height `≤ 4.0 mm`), derived from **[Libre Solar BMS C1](https://github.com/LibreSolar/bms-c1)** (`v0.3.3`, `CERN-OHL-W-2.0`) and adapted for 13S + **`ESP32-S3-MINI-1-N8`**. Shared here before prototype fabrication for open review.

- **BMS & Power Stage (4-layer `2 oz` ENIG):** TI **`BQ76952`** (13S sensing, hardware OCD/SCD/OV/UV/OT, 17× `20 Ω` `2010` balancing row, 2 on-board NTCs + 3 pack NTCs on `J1`), 4× Infineon **`IPT012N08N5`** high-side MOSFETs, **`200 µΩ`** Vishay Kelvin shunt (`R45`), `30 Ω 25 W` pre-discharge (`R63`/`Q12`), low-profile `2s3p` `4.7 µF 100 V` `1812` bank (`C56..C61`), `SMCJ58A` TVS (`D12`), `MURS360` (`D22`), `MURS320` charge diode (`D25`). **External `50–60 A` (`≥ 60 V DC`) in-line main fuse on `B+` is mandatory.**
- **MCU, CAN & UI:** `ESP32-S3-MINI-1-N8` (4-layer antenna keep-out), `SN65HVD230` CAN transceiver (`C36` decoupling at `3.27 mm`, split termination, `PESD2CANFD` ESD, 2 SMD pads `J4`), native USB-C (`J3`) with `3.6 V` LDO + Schottky (`U6`/`D27`), push button (`S1`), RGB status LED (`LED1`), 5× pink SoC LEDs (`LED4..LED8`), SMD `RST`/`BOOT` pads (`S2`/`S3`).
- **Pre-Prototype Checks (`rev 0.3.4`):**
  - **KiCad 9 DRC:** `0` errors, `0` unconnected pads, `0` schematic-parity issues, `0` courtyard overlaps.
  - **Impedora `0.37.0`:** **`Nothing to fix or check`** (`0` fails/warnings across the embedded `2 oz` ENIG stackup and JLCPCB/PCBWay/AISLER 4-layer stackups).
  - **2 oz DFM & IPC-2221B:** min track `0.20 mm` (`> 0.16 mm` JLCPCB `2 oz` limit), min drill `0.30 mm`, fine-pitch pad gaps `≥ 0.175 mm`, HV power pads `P1..P6` spaced `≥ 8.7 mm` with 3 milled `1.0 mm` slots.
  - **2D Electro-Thermal Simulation (sealed `45 °C` cavity):** estimates `MOSFET Tj ≈ 86 °C` @ `35 A` continuous without pad, dropping to **`~65 °C`** (`~70 °C` on `2/1/1/2 oz`) with an insulating `1.5–2.0 mm` silicone thermal pad against the outer shell (never against the cells).
  - **Balance header `J1` verified:** `1.00 mm` pitch JST SH (`SM20B-SRSS-TB`), 20/20 pinout and 3× isolated `10 kΩ` pack NTCs confirmed against high-resolution [`lle/boostedBattery`](https://github.com/lle/boostedBattery) teardown photos *(only `S1` `3.8 mm` button actuator height vs. enclosure rubber boot remains to be verified physically)*.

| Top View (172 SMD parts, `≤ 4.0 mm`) | Bottom View (`B.Cu` GND plane, stitching & isolation slots) |
| :---: | :---: |
| <img src="docs/images/sora03_pcb_3d_top.png" width="340" alt="BOOSTED SORA 0.3 rev 0.3.4 4-layer BMS PCB 3D top view with BQ76952 and ESP32-S3-MINI-1"/> | <img src="docs/images/sora03_pcb_3d_bottom.png" width="340" alt="BOOSTED SORA 0.3 rev 0.3.4 PCB 3D bottom view with power pad slots and GND stitching vias"/> |

---

## Available Files

### CAN Protocol & `SORA 0.2` (`firmware/`, `hardware/`, `docs/` — MIT License)
- [`docs/Boosted_XRB_v251_CAN_Reference.md`](docs/Boosted_XRB_v251_CAN_Reference.md) — **Updated Boosted XRB `v2.5.1` CAN Message Table** (decoded power/current limits `0x23417`/`0x13417`/`0x33448`, NTC temp `0x33446`, identity order, and diff vs. `BoostedBreak`).
- [`firmware/Boosted_XRB_Battery_Emulator/Boosted_XRB_Battery_Emulator.ino`](firmware/Boosted_XRB_Battery_Emulator/Boosted_XRB_Battery_Emulator.ino) — ESP32-S3 XRB `v2.5.1` CAN emulator (`v0.6.4`).
- [`firmware/Boosted_Hardware_Diagnostics_Sniffer/Boosted_Hardware_Diagnostics_Sniffer.ino`](firmware/Boosted_Hardware_Diagnostics_Sniffer/Boosted_Hardware_Diagnostics_Sniffer.ino) — Bench diagnostics sketch (`v0.6.4`).
- [`xrb_trace_20261208_225830_relabeled.csv`](xrb_trace_20261208_225830_relabeled.csv) — Real Boosted XR (`v2.5.1`) CAN trace.
- [`hardware/EasyEDA/BOOSTED_SORA_0.2_PCB_65x56mm_EasyEDA.json`](hardware/EasyEDA/BOOSTED_SORA_0.2_PCB_65x56mm_EasyEDA.json) · [`hardware/schema_elettrico_grafico.html`](hardware/schema_elettrico_grafico.html) · [`hardware/schema_elettrico_isolato_PC817.md`](hardware/schema_elettrico_isolato_PC817.md) · [`docs/PROCEDURA_COLLAUDO_HARDWARE.md`](docs/PROCEDURA_COLLAUDO_HARDWARE.md)

### `SORA 0.3` (`rev 0.3.4`, `hardware/SORA_0.3/` — `CERN-OHL-W-2.0`)
- **KiCad 9 Project:** [`hardware/SORA_0.3/kicad/sora-0.3.kicad_pro`](hardware/SORA_0.3/kicad/sora-0.3.kicad_pro) (self-contained 5 schematics + 4-layer PCB + local libraries).
- **Docs & Drawings:** [`SORA_0.3_ARCHITETTURA.md`](hardware/SORA_0.3/SORA_0.3_ARCHITETTURA.md) · [`SORA_0.3_ANALISI_TERMICA_SICUREZZA.md`](hardware/SORA_0.3/SORA_0.3_ANALISI_TERMICA_SICUREZZA.md) · [`SORA_0.3_schematic.pdf`](hardware/SORA_0.3/SORA_0.3_schematic.pdf) · [`SORA_0.3_pcb_layers.pdf`](hardware/SORA_0.3/SORA_0.3_pcb_layers.pdf) · [`SORA_0.3_pcb_layout.pdf`](hardware/SORA_0.3/SORA_0.3_pcb_layout.pdf) · [`SORA_0.3_outline_101103-4.dxf`](hardware/SORA_0.3/SORA_0.3_outline_101103-4.dxf) · [`SORA_0.3_dima_1a1.svg`](hardware/SORA_0.3/SORA_0.3_dima_1a1.svg)
- **Production & DFM (`hardware/SORA_0.3/production/`):**
  - [`SORA_0.3_rev0.3.4_Gerbers_Drill.zip`](hardware/SORA_0.3/production/SORA_0.3_rev0.3.4_Gerbers_Drill.zip) (Gerbers + separated `PTH`/`NPTH` drills) · [`SORA_0.3_rev0.3.4_ODB++.zip`](hardware/SORA_0.3/production/SORA_0.3_rev0.3.4_ODB++.zip) (Siemens PCBflow / Eurocircuits) · [`SORA_0.3_rev0.3.4_IPC2581.zip`](hardware/SORA_0.3/production/SORA_0.3_rev0.3.4_IPC2581.zip)
  - [`SORA_0.3_rev0.3.4_BOM_JLCPCB.csv`](hardware/SORA_0.3/production/SORA_0.3_rev0.3.4_BOM_JLCPCB.csv) · [`SORA_0.3_rev0.3.4_CPL_JLCPCB.csv`](hardware/SORA_0.3/production/SORA_0.3_rev0.3.4_CPL_JLCPCB.csv) · [`SORA_0.3_rev0.3.4_BOM_Full_Turnkey.csv`](hardware/SORA_0.3/production/SORA_0.3_rev0.3.4_BOM_Full_Turnkey.csv) · [`SORA_0.3_rev0.3.4_CPL_Standard_KiCad.csv`](hardware/SORA_0.3/production/SORA_0.3_rev0.3.4_CPL_Standard_KiCad.csv) · [`ISTRUZIONI_ORDINE_PCBA.md`](hardware/SORA_0.3/production/ISTRUZIONI_ORDINE_PCBA.md)

---

## Credits & Licenses

- **Martin Jäger & Libre Solar** — [`LibreSolar/bms-c1`](https://github.com/LibreSolar/bms-c1) (`v0.3.3`, `CERN-OHL-W-2.0`), base `BQ76952` BMS architecture for `SORA 0.3`.
- **David Wang (XR General Hospital)** — Real Boosted XRB `v2.5.1` CAN bus trace capture.
- **`lle`** — [`lle/boostedBattery`](https://github.com/lle/boostedBattery), stock Boosted XR PCB teardown photos, 20-pin balance connector testpoints, and debug UART logs.
- **Robert Scullin** — [`beambreak`](https://github.com/rscullin/beambreak)
- **Alexander Krysl (`axkrysl47`)** — [`BoostedBreak`](https://github.com/axkrysl47/BoostedBreak)
- **Author:** Marco Bruzzone Sorasio (`marco.sorasio@gmail.com`)
- **Licenses:** `SORA 0.2` hardware, firmware, and docs under **MIT** ([`LICENSE`](LICENSE)); `SORA 0.3` hardware (`hardware/SORA_0.3/`) under **`CERN-OHL-W-2.0`** ([`LICENSE-CERN-OHL-W-2.0`](hardware/SORA_0.3/LICENSE-CERN-OHL-W-2.0)).
