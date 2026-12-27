# BOOSTED SORA — DIY Boosted Board XR Battery (XRB) Emulator & Open-Hardware Replacement BMS

[![GitHub Repository](https://img.shields.io/badge/GitHub-Repository-181717?logo=github)](https://github.com/marcobruzzonesorasio/Boosted-SORA-XRB-Emulator)
[![Release v0.6.4](https://img.shields.io/badge/Release-v0.6.4%20(SORA%200.2)-brightgreen?logo=github)](https://github.com/marcobruzzonesorasio/Boosted-SORA-XRB-Emulator/releases)
[![License: MIT (SORA 0.2 & Firmware)](https://img.shields.io/badge/SORA%200.2%20%26%20FW-MIT-green.svg)](LICENSE)
[![License: CERN-OHL-W-2.0 (SORA 0.3 Hardware)](https://img.shields.io/badge/SORA%200.3%20HW-CERN--OHL--W--2.0-orange.svg)](hardware/SORA_0.3/LICENSE-CERN-OHL-W-2.0)
[![Status: Experimental / Work in Progress](https://img.shields.io/badge/Status-Experimental%20(Work%20in%20Progress)-blue.svg)]()

> **Source Code & Files on GitHub:** [github.com/marcobruzzonesorasio/Boosted-SORA-XRB-Emulator](https://github.com/marcobruzzonesorasio/Boosted-SORA-XRB-Emulator) · **Download Release:** [v0.6.4 (`SORA 0.2`)](https://github.com/marcobruzzonesorasio/Boosted-SORA-XRB-Emulator/releases) · **Feedback / Issues:** [GitHub Issues](https://github.com/marcobruzzonesorasio/Boosted-SORA-XRB-Emulator/issues)

This repository documents an amateur open-hardware restoration project for a dead **Boosted Board Extended Range (XR / XRB)** 13S2P battery pack (`101103-4`, originally from a **Boosted Mini X**, compatible with the Boosted V2 / Plus / Stealth / Mini X CAN bus protocol).

It contains **two parallel hardware tracks** — both kept available here so anyone dealing with a dead/RLOD Boosted XR battery can study, compare, or build on either approach:

1. **`BOOSTED SORA 0.2` (Carrier PCB + JBD Smart BMS + ESP32-S3)** — *Built and early road-tested (~10 km on a Mini X).* An isolated `65 × 56 mm` carrier board (`EasyEDA`) bridging an off-the-shelf JBD `SP14S004` BMS to the Boosted ESC via CAN bus (`250 kbps`, 29-bit extended frames).
2. **`BOOSTED SORA 0.3` (`rev 0.3.4` — Single-Board All-in-One Replacement BMS, `TI BQ76952` + `ESP32-S3-MINI-1`)** — *CAD-complete and virtually simulated only (NOT yet manufactured or tested on hardware).* A 4-layer `2 oz` KiCad 9 PCB shaped like the original `101103-4` XR BMS (`154 × 74/64 mm`), derived from [Libre Solar BMS C1](https://github.com/LibreSolar/bms-c1) under `CERN-OHL-W-2.0`, aiming to eliminate the bulk and quirks of the external JBD BMS. *(Previous snapshot preserved at git tag [`v0.3.3-cad`](https://github.com/marcobruzzonesorasio/Boosted-SORA-XRB-Emulator/tree/v0.3.3-cad).)*

> **Current Status & Disclaimer (Important):**
> Everything in this repository is **experimental, amateur, and work-in-progress**:
> - **`SORA 0.2 + JBD`** has completed its **first ~10 km of road riding** on a Boosted Mini X without cutouts, but long-term durability, sustained steep climbs, and harsh conditions remain untested.
> - **`SORA 0.3 (rev 0.3.4)`** exists **only as KiCad 9 design files, 2D thermal/transient simulations, and prototype fabrication files (Gerber/BOM/CPL)** — it has **not** been fabricated, powered on, or bench-tested yet.
> - Working with 13S lithium-ion packs (54.6 V, high short-circuit current) carries serious fire and electrical hazards. Use any files, schematics, or firmware here strictly at your own risk.

---

## Special Thanks to David Wang (XR General Hospital)

A heartfelt and sincere thank you to **David Wang** from **XR General Hospital**.

Without access to a working original XR battery here in Italy, the project had stalled: the ESC was identifying our pack as a `Standard Range` battery (`v.2.228.0.0`) and cutting power after about half a second of throttle. David kindly and promptly captured and shared a raw CAN trace from a real Boosted XR battery (`v2.5.1`). Analyzing his trace made it possible to understand the missing power-limit frames (`0x23417` / `0x13417`), the real meaning of `0x33448`, the NTC temperature frame (`0x33446`), and the exact order of the extended identity response (`0x25415` → `0x05415` → `0x15415`).

Everything working on the CAN side today is largely thanks to his help and generosity toward the community.

---

# Track 1 — `BOOSTED SORA 0.2` (JBD Smart BMS + Isolated Carrier PCB + ESP32-S3)

Instead of repairing the unrecoverable stock BMS board, the original 13S2P cell pack was paired with a standard **JBD Smart BMS (`SP14S004`)**, a **Seeed Studio XIAO ESP32-S3**, an **SN65HVD230 (`MCU-230`)** CAN transceiver, and a custom **`65 × 56 mm`** carrier PCB (**`BOOSTED - SORA 0.2`**) with 3× `PC817` optocouplers to preserve galvanic isolation between `B-` and `C-`.

### What Has Been Done on `SORA 0.2`

1. **Pack Recovery & JBD BMS Integration**:
   - Checked, balanced, and load-tested the 13S2P cell pack, then wired it to a common-port **JBD `SP14S004`** Smart BMS.
2. **Isolated Carrier PCB (`BOOSTED - SORA 0.2`)**:
   - Designed a compact `65 × 56 mm` carrier board to fit inside the original XR housing (after trimming the internal plastic ribs on the lid).
   - Uses **3× `PC817` optocouplers** so the JBD UART side (`B-`) and the ESP32-S3 / CAN side (`C-`) never share ground:
     - `U1` / `U2`: isolated 9600-baud UART TX/RX to the JBD BMS.
     - `U3`: driven fixed `HIGH` from `D3 (GPIO4)` while the MCU is powered to enable the `BMS_RX` pull-up (through a 20 kΩ resistor clamped to ~3.3 V with a Zener diode on the `B-` side) and avoid standby drain when off.
     - Status `LED1`: moved off the `BMS_RX` node onto `D4 (GPIO5)` (on the `C-` side, via a 220–330 Ω resistor) so the JBD's internal `BMS_RX` pull-up cannot cause faint ghost glow when the board is off. It stays off until the ESC registers, turns solid green when registered, blinks slowly during charging (`< 100%`), blinks faster at `100%` while cell delta is still above 20 mV, and returns solid green once balanced.
3. **Early Road Testing on Mini X (`ESC v2.3.3`) & Honest Limitations**:
   - With firmware `v0.6.4`, the ESC recognizes the pack in BlastOff as **`Extended Range` (`v.2.5.1.0`)**, pairs with the remote, reads real per-cell voltages (`0x04`) and NTC temperatures, and completed **~10 km of road riding** smoothly with normal throttle/motor response.
   - **Known limitations of `SORA 0.2 + JBD`** (the reasons that motivated starting `SORA 0.3`):
     - The JBD's physical `SW` port proved inconsistent in practice (discharge MOSFET occasionally turning on or staying on unexpectedly), so the board is currently turned on/off via the Xiaoxiang app with the physical switch function disabled.
     - The combined thickness of the JBD BMS + carrier board required removing the inner bottom battery cover, shaving the housing ribs, and adding a rubber gasket to keep moisture out.
     - To keep a ~52 V (~4.0 V/cell) charge ceiling for regenerative braking margin without fighting the JBD cutoff, external series diodes are needed on the charger.
     - Missing OEM conveniences: CAN charging flag for the app, remote-triggered shutdown, momentary power button, and the 5 SoC LEDs on the chassis.

### `SORA 0.2` Bench Results (Screenshots & Video)

| Earlier attempt (`v5.0` — cutout after ~0.5 s) | Working bench test (`v0.6.x`) |
| :---: | :---: |
| <img src="docs/images/blastoff_esc_status.png" alt="Earlier BlastOff BLE screenshot showing Standard Range Boosted battery" width="260"/> | <img src="docs/images/blastoff_xrb_v251_working.png" alt="BlastOff BLE screenshot showing Boosted Extended Range XR battery v2.5.1.0" width="260"/> |

<p align="center">
  <img src="docs/images/mini_x_bench_demo.gif" alt="Bench test preview: Boosted Mini X wheels spinning with SORA 0.2 ESP32-S3 XRB emulator" width="280"/>
</p>

- [Download full 33 s video with audio (`docs/media/mini_x_working_demo.mp4`)](docs/media/mini_x_working_demo.mp4)

### `SORA 0.2` Build Photos

| JBD BMS Cell Check | Bench Discharge Test |
| :---: | :---: |
| <img src="docs/images/build_photo_01.jpg" width="280" alt="Boosted XR 13S2P cell voltages on JBD Smart BMS"/> | <img src="docs/images/build_photo_02.jpg" width="320" alt="13S2P battery pack bench discharge test"/> |

| Breadboard Testing on Mini X | Assembled `SORA 0.2` PCB |
| :---: | :---: |
| <img src="docs/images/build_photo_03.jpg" width="340" alt="ESP32-S3 CAN breadboard prototyping on Boosted Mini X"/> | <img src="docs/images/build_photo_04.jpg" width="300" alt="Assembled BOOSTED SORA 0.2 isolated carrier PCB"/> |

| Mounted in XR Tray (`JBD` + `SORA 0.2`) | Trimmed Internal Ribs on XR Lid |
| :---: | :---: |
| <img src="docs/images/build_photo_05.jpg" width="300" alt="JBD Smart BMS and SORA 0.2 mounted inside Boosted XR battery tray"/> | <img src="docs/images/build_photo_06.jpg" width="300" alt="Trimmed internal plastic ribs inside Boosted XR battery enclosure"/> |

---

# Track 2 — `BOOSTED SORA 0.3` (`rev 0.3.4` — Single-Board Replacement BMS, KiCad 9)

> **Status: CAD Complete & Virtually Simulated Only (Pre-Prototype)**
> `SORA 0.3` has **not** been fabricated or tested on a physical board yet. It is shared here openly so others can review the KiCad 9 files, spot potential issues, or follow along before ordering the first prototype batch. *(Previous revision `rev 0.3.3` is preserved at git tag [`v0.3.3-cad`](https://github.com/marcobruzzonesorasio/Boosted-SORA-XRB-Emulator/tree/v0.3.3-cad).)*

To overcome the mechanical bulk and JBD switching quirks of `SORA 0.2`, `SORA 0.3` explores a **single-board all-in-one replacement BMS** shaped like the stock Boosted XR BMS (`101103-4`, `154 × 74/64 mm`, all components SMD on the top side, max height `≤ 4.0 mm`).

Rather than inventing a power stage from scratch, the analog front-end, high-side switching stage, gate protection, and buck regulator are derived from the open-hardware **[Libre Solar BMS C1](https://github.com/LibreSolar/bms-c1)** (`v0.3.3`, designed by Martin Jäger, `CERN-OHL-W-2.0`), adapted to the 13S Boosted XR form factor and paired with an **`ESP32-S3-MINI-1-N8`** MCU.

### Main Design Choices (`rev 0.3.4`)

- **Core BMS & Protection:** Texas Instruments **`BQ76952`** (13S cell sensing, hardware OCD/SCD/OV/UV/OT protection, internal balancing via a single aligned row of 17× `20 Ω` `2010` resistors, two on-board NTCs `RT1`/`RT2` on MOSFETs and shunt, plus 3 pack NTC channels on `J1`).
- **High-Side Power Stage (4-Layer `2 oz` Copper):** 4× Infineon **`IPT012N08N5`** MOSFETs (2 CHG + 2 DSG), **`200 µΩ`** Vishay `WSLP5931` Kelvin shunt (`R45`), **`30 Ω 25 W`** `PWR163S` pre-discharge stage (`R63`/`Q12`), low-profile `2s3p` **`4.7 µF 100 V X7R 1812`** decoupling bank (`C56..C61`) with **`0.1 Ω 1 W`** damping resistor (`R78`), **`SMCJ58A`** 13S-matched TVS (`D12`), **`MURS360`** freewheel diode (`D22`), and **`MURS320`** low-leakage silicon charge blocking diode (`D25`).
  - *External main fuse required:* just like `LibreSolar/bms-c1`, no main fuse is integrated on the PCB — an **external `50–60 A` (`≥ 60 V DC`) in-line fuse on `B+`** is mandatory.
- **MCU, CAN & UI:** **`ESP32-S3-MINI-1-N8`** (integrated antenna over a 4-layer copper keep-out), **`SN65HVD230`** CAN transceiver with local `100 nF` decoupling (`C36` at `3.27 mm` from `U1.3`), split termination (`62+62 Ω` + `100 nF`) and `PESD2CANFD` ESD protection on 2 SMD solder pads (`J4`), native **USB-C (`J3`)** with dedicated `3.6 V` LDO + Schottky (`U6`/`D27` → `+3.25 V` for battery-less flashing), momentary push button (`S1`), 3528 RGB status LED (`LED1`), 5× `0603` pink SoC LEDs (`LED4..LED8`), and emergency SMD `RST`/`BOOT` pads (`S2`/`S3`).
- **Safety, EMC, DFM & Virtual Thermal Analysis (`rev 0.3.4`):**
  - **KiCad 9 DRC:** **`0` errors**, **`0` unconnected pads**, **`0` schematic-parity issues**, and **`0` courtyard overlaps** across all 172 top-side SMD parts.
  - **Impedora `0.37.0` (`impedora/board-check`):** **`Nothing to fix or check`** (`0` fails, `0` warnings across the embedded JLCPCB `JLC04161H-7628` `2 oz` ENIG stackup as well as JLCPCB `3313`, PCBWay, and AISLER 4-layer stackups) — after relocating `C36` to `3.27 mm` from `U1.3`, upgrading `C17/C18/C22/C23` from `1206` to `1210` (`C_1210_3225Metric`) to match their Samsung `CL32` part numbers, expanding `GND` stitching to **`212`** ties (`517` total vias), and synchronizing `PartNumber`/`LCSC` metadata across both schematics and `.kicad_pcb`.
  - **2 oz DFM & IPC-2221B:** `min track = 0.20 mm` (`> 0.16 mm` JLCPCB `2 oz` limit), `min drill = 0.30 mm`, `min annular ring = 0.15 mm`, fine-pitch pad gaps `≥ 0.175 mm` (`U4 BQ76952 = 0.20 mm`, `J3 USB-C = 0.175 mm`), and double-sided power pads `P1..P6` (`B+`, `B-`, `P+`, `P-`, `CHG+`, `CHG-`) separated by **`≥ 8.7 mm`** edge-to-edge plus **3 milled `1.0 mm` isolation slots**.
  - A 2D finite-difference electro-thermal simulation mapped onto the actual 4-layer copper geometry (modelling a sealed, zero-airflow XR cavity at `T_box = 45 °C`) estimates `MOSFET Tj ≈ 86 °C` at `35 A` continuous without a thermal pad, dropping to **`~65 °C`** (or `~70 °C` on `2/1/1/2 oz` copper) when using an electrically insulating `1.5–2.0 mm` silicone thermal pad between `B.Cu` and the outer chassis shell (never against the 18650 cells).
  - *Physical checks still pending before ordering:* caliper verification of the stock `101103-4` balance header pitch (`J1`: `1.00 mm` JST SH vs `1.25 mm`) and `S1` button actuator height (`3.8 mm`) against the enclosure rubber boot.

### `SORA 0.3` (`rev 0.3.4`) 3D Renders & 2D Thermal Simulation

| Top View (172 SMD parts, `≤ 4.0 mm`) | Isometric View (`154 × 74/64 mm`) |
| :---: | :---: |
| <img src="docs/images/sora03_pcb_3d_top.png" width="380" alt="BOOSTED SORA 0.3 rev 0.3.4 4-layer BMS PCB 3D top view with BQ76952 and ESP32-S3-MINI-1"/> | <img src="docs/images/sora03_pcb_3d_iso.png" width="380" alt="BOOSTED SORA 0.3 rev 0.3.4 low-profile 3D isometric PCB view"/> |

| Bottom View (`B.Cu` GND plane, stitching & slots) | 2D Thermal Simulation (Sealed XR Cavity, Zero Airflow) |
| :---: | :---: |
| <img src="docs/images/sora03_pcb_3d_bottom.png" width="380" alt="BOOSTED SORA 0.3 rev 0.3.4 PCB 3D bottom view with power pad slots and GND stitching vias"/> | <img src="docs/images/sora03_thermal_map.png" width="380" alt="2D electro-thermal simulation of BOOSTED SORA 0.3 BMS at 35A, 50A, and 2.2A charging in sealed enclosure"/> |

---

## Repository Structure & Available Resources

### `SORA 0.2` Firmware (`firmware/`, MIT License)
- [`firmware/Boosted_XRB_Battery_Emulator/Boosted_XRB_Battery_Emulator.ino`](firmware/Boosted_XRB_Battery_Emulator/Boosted_XRB_Battery_Emulator.ino) — ESP32-S3 XRB `v2.5.1` CAN emulator sketch (`v0.6.4`) for `SORA 0.2 + JBD`.
- [`firmware/Boosted_Hardware_Diagnostics_Sniffer/Boosted_Hardware_Diagnostics_Sniffer.ino`](firmware/Boosted_Hardware_Diagnostics_Sniffer/Boosted_Hardware_Diagnostics_Sniffer.ino) — Cold bench diagnostics sketch (`v0.6.4`) for the `SORA 0.2` PCB.
- [`xrb_trace_20261208_225830_relabeled.csv`](xrb_trace_20261208_225830_relabeled.csv) — Real Boosted XR (`v2.5.1`) CAN trace captured and shared by David Wang.

### `SORA 0.2` Hardware & Docs (`hardware/`, `docs/`, MIT License)
- [`hardware/EasyEDA/BOOSTED_SORA_0.2_PCB_65x56mm_EasyEDA.json`](hardware/EasyEDA/BOOSTED_SORA_0.2_PCB_65x56mm_EasyEDA.json) — EasyEDA Standard PCB layout (`65 × 56 mm`).
- [`hardware/schema_elettrico_grafico.html`](hardware/schema_elettrico_grafico.html) — Visual HTML schematic and PCB reference.
- [`hardware/schema_elettrico_isolato_PC817.md`](hardware/schema_elettrico_isolato_PC817.md) — Schematic notes, galvanic isolation details, and BOM (Italian).
- [`docs/PROCEDURA_COLLAUDO_HARDWARE.md`](docs/PROCEDURA_COLLAUDO_HARDWARE.md) — Cold bench test procedure for `SORA 0.2` (Italian).

### `SORA 0.3` (`rev 0.3.4`) Hardware, Simulations & Prototype Production Files (`hardware/SORA_0.3/`, `CERN-OHL-W-2.0`)
- [`hardware/SORA_0.3/kicad/sora-0.3.kicad_pro`](hardware/SORA_0.3/kicad/sora-0.3.kicad_pro) — Complete self-contained **KiCad 9** project (5 schematics + 4-layer PCB + local symbol/footprint libraries).
- [`hardware/SORA_0.3/SORA_0.3_ARCHITETTURA.md`](hardware/SORA_0.3/SORA_0.3_ARCHITETTURA.md) — Architecture spec, mechanical constraints, and verified `ESP32-S3` GPIO pinout (Italian).
- [`hardware/SORA_0.3/SORA_0.3_ANALISI_TERMICA_SICUREZZA.md`](hardware/SORA_0.3/SORA_0.3_ANALISI_TERMICA_SICUREZZA.md) — Virtual electro-thermal 2D PDE simulation, transient short-circuit/leakage audit, and PCBA export guide (Italian).
- **PDFs & Mechanical Outline:** [`SORA_0.3_schematic.pdf`](hardware/SORA_0.3/SORA_0.3_schematic.pdf) · [`SORA_0.3_pcb_layers.pdf`](hardware/SORA_0.3/SORA_0.3_pcb_layers.pdf) · [`SORA_0.3_pcb_layout.pdf`](hardware/SORA_0.3/SORA_0.3_pcb_layout.pdf) · [`SORA_0.3_outline_101103-4.dxf`](hardware/SORA_0.3/SORA_0.3_outline_101103-4.dxf) · [`SORA_0.3_dima_1a1.svg`](hardware/SORA_0.3/SORA_0.3_dima_1a1.svg)
- **Prototype PCBA & Industrial DFM Package (`hardware/SORA_0.3/production/`):**
  - [`SORA_0.3_rev0.3.4_Gerbers_Drill.zip`](hardware/SORA_0.3/production/SORA_0.3_rev0.3.4_Gerbers_Drill.zip) — 4-layer Protel Gerbers + separated `PTH.drl`/`NPTH.drl` Excellon drills.
  - [`SORA_0.3_rev0.3.4_ODB++.zip`](hardware/SORA_0.3/production/SORA_0.3_rev0.3.4_ODB++.zip) & [`SORA_0.3_rev0.3.4_IPC2581.zip`](hardware/SORA_0.3/production/SORA_0.3_rev0.3.4_IPC2581.zip) — Native KiCad 9 **ODB++** (for Siemens PCBflow / Valor NPI & Eurocircuits) and **IPC-2581** packages.
  - [`SORA_0.3_rev0.3.4_BOM_JLCPCB.csv`](hardware/SORA_0.3/production/SORA_0.3_rev0.3.4_BOM_JLCPCB.csv) & [`SORA_0.3_rev0.3.4_CPL_JLCPCB.csv`](hardware/SORA_0.3/production/SORA_0.3_rev0.3.4_CPL_JLCPCB.csv) — JLCPCB-formatted BOM (64 lines, 172 top-side SMD parts) & Pick-and-Place.
  - [`SORA_0.3_rev0.3.4_BOM_Full_Turnkey.csv`](hardware/SORA_0.3/production/SORA_0.3_rev0.3.4_BOM_Full_Turnkey.csv) & [`SORA_0.3_rev0.3.4_CPL_Standard_KiCad.csv`](hardware/SORA_0.3/production/SORA_0.3_rev0.3.4_CPL_Standard_KiCad.csv) — Full turnkey BOM & native KiCad POS for PCBWay / NextPCB / Eurocircuits.
  - [`ISTRUZIONI_ORDINE_PCBA.md`](hardware/SORA_0.3/production/ISTRUZIONI_ORDINE_PCBA.md) — Order configuration checklist and 3D Placement Preview polarity guide (Italian).

---

## Credits, References & Licenses

- **David Wang (XR General Hospital)** — For capturing and sharing the real Boosted XRB `v2.5.1` CAN trace that unblocked the protocol emulation.
- **Martin Jäger & Libre Solar** — [`LibreSolar/bms-c1`](https://github.com/LibreSolar/bms-c1) (`v0.3.3`, `CERN-OHL-W-2.0`), the open-hardware `BQ76952` BMS architecture on which `SORA 0.3` is based.
- **Robert Scullin** — [`beambreak`](https://github.com/rscullin/beambreak)
- **Alexander Krysl (`axkrysl47`)** — [`BoostedBreak`](https://github.com/axkrysl47/BoostedBreak)
- **Author:** Marco Bruzzone Sorasio (`marco.sorasio@gmail.com`)
- **Licenses:**
  - `SORA 0.2` hardware files, firmware (`firmware/`), and documentation: **MIT License** ([`LICENSE`](LICENSE)).
  - `SORA 0.3` hardware files (`hardware/SORA_0.3/`): **CERN Open Hardware Licence Version 2 — Weakly Reciprocal (`CERN-OHL-W-2.0`)** ([`hardware/SORA_0.3/LICENSE-CERN-OHL-W-2.0`](hardware/SORA_0.3/LICENSE-CERN-OHL-W-2.0)).
