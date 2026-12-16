# BOOSTED SORA 0.2 — DIY XR Battery (XRB) Emulator & Custom PCB

[![License: MIT](https://img.shields.io/badge/License-MIT-green.svg)](LICENSE)
[![Status: Early Road Test / Experimental](https://img.shields.io/badge/Status-Early%20Road%20Test%20(Work%20in%20Progress)-blue.svg)]()

This repository shares the hardware files, schematics, and ESP32-S3 firmware from an amateur restoration project of a dead **Boosted Mini X** Extended Range (XR) battery pack.

Instead of repairing the stock BMS board (which was unrecoverable), the original 13S2P pack was paired with a standard **JBD Smart BMS (`SP14S004`)**, a **Seeed Studio XIAO ESP32-S3**, an **SN65HVD230 (`MCU-230`)** CAN transceiver, and a custom **`65 × 56 mm`** carrier PCB (**`BOOSTED - SORA 0.2`**) with 3× `PC817` optocouplers to preserve galvanic isolation between `B-` and `C-`.

> **Current Status & Disclaimer (Important):**
> This project is **experimental and work-in-progress**. The `SORA 0.2 + JBD` prototype has now completed its **first ~10 km of road riding** on a Mini X without cutouts or obvious issues — however, this is still very early testing, not a validated replacement. Long-term reliability, heavy sustained loads, and harsh conditions remain untested. Use any files or code here at your own risk.

---

## Special Thanks to David Wang (XR General Hospital)

A heartfelt and sincere thank you to **David Wang** from **XR General Hospital**.

Without access to a working original XR battery here in Italy, the project had stalled: the ESC was identifying our pack as a `Standard Range` battery (`v.2.228.0.0`) and cutting power after about half a second of throttle. David kindly and promptly captured and shared a raw CAN trace from a real Boosted XR battery (`v2.5.1`). Analyzing his trace made it possible to understand the missing power-limit frames (`0x23417` / `0x13417`), the real meaning of `0x33448`, the NTC temperature frame (`0x33446`), and the exact order of the extended identity response (`0x25415` → `0x05415` → `0x15415`).

Everything that is working today is largely thanks to his help and generosity toward the community.

---

## What Has Been Done So Far

1. **Pack Recovery & JBD BMS Integration**:
   - Checked, balanced, and load-tested the 13S2P cell pack, then wired it to a common-port **JBD `SP14S004`** Smart BMS with a latching power switch connected to the BMS `SW` header.
2. **Isolated Carrier PCB (`BOOSTED - SORA 0.2`)**:
   - Designed a compact `65 × 56 mm` carrier board to fit inside the original XR housing (after trimming the internal plastic ribs on the lid).
   - Uses **3× `PC817` optocouplers** so the JBD UART side (`B-`) and the ESP32-S3 / CAN side (`C-`) never share ground:
     - `U1` / `U2`: isolated 9600-baud UART TX/RX to the JBD BMS.
     - `U3`: driven fixed `HIGH` from `D3 (GPIO4)` while the MCU is powered to enable the `BMS_RX` pull-up (through a 20 kΩ resistor clamped to ~3.3 V with a Zener diode on the `B-` side) and avoid standby drain when off.
     - Status `LED1`: moved off the `BMS_RX` node onto `D4 (GPIO5)` (on the `C-` side, via a 220–330 Ω resistor) so the JBD's internal `BMS_RX` pull-up cannot cause faint ghost glow when the board is off. It stays off until the ESC registers, turns solid green when registered, blinks slowly during charging (`< 100%`), blinks faster at `100%` while cell delta is still above 20 mV, and returns solid green once balanced.
3. **Early Road Testing on Mini X (`ESC v2.3.3`) & Known Limitations**:
   - With firmware `v0.6.4`, the ESC recognizes the pack in BlastOff as **`Extended Range` (`v.2.5.1.0`)**, pairs with the remote, reads real per-cell voltages (`0x04`) and NTC temperatures, and completed **~10 km of road riding** smoothly with normal throttle/motor response.
   - **Honest limitations of `SORA 0.2 + JBD`** (why this is still just a personal DIY workaround, not a polished drop-in replacement):
     - The JBD's physical `SW` port proved inconsistent in practice (discharge MOSFET occasionally turning on or staying on unexpectedly), so the board is currently turned on/off via the Xiaoxiang app with the physical switch function disabled.
     - The combined thickness of the JBD BMS + carrier board required removing the inner bottom battery cover, shaving the housing ribs, and adding a rubber gasket to keep moisture out.
     - To keep a ~52 V (~4.0 V/cell) charge ceiling for regenerative braking margin without fighting the JBD cutoff, external series diodes are needed on the charger.
     - Missing OEM conveniences: CAN charging flag for the app, remote-triggered shutdown, momentary power button, and the 5 yellow SoC LEDs on the chassis.
   - **Next direction (`SORA 0.3` exploration)**: We are starting to study a single-board replacement PCB based on the open-hardware [Libre Solar BMS C1](https://github.com/LibreSolar/bms-c1) (`TI BQ76952`, high-side MOSFET switching) paired with an `ESP32-S3`, shaped like the stock Boosted XR BMS (`101103-4`, `154 × 74/64 mm`) to keep the original enclosure, momentary button, and LEDs intact.

---

## Current Bench Results (Screenshots & Video)

### BlastOff BLE Status — Before vs. After David Wang's Trace

| Earlier attempt (`v5.0` — cutout after ~0.5 s) | Current bench test (`v0.6.x`) |
| :---: | :---: |
| <img src="docs/images/blastoff_esc_status.png" alt="Earlier BlastOff screenshot showing Standard Range" width="260"/> | <img src="docs/images/blastoff_xrb_v251_working.png" alt="Current BlastOff screenshot showing Extended Range v2.5.1.0" width="260"/> |

### Bench Video
<p align="center">
  <img src="docs/images/mini_x_bench_demo.gif" alt="Bench test preview: Mini X wheels spinning with SORA 0.2" width="280"/>
</p>

- [Download full 33 s video with audio (`docs/media/mini_x_working_demo.mp4`)](docs/media/mini_x_working_demo.mp4)

---

## Available Resources in This Repository

Everything created during the build is shared here under the MIT license in case it is useful to others working on Boosted boards:

### Firmware (`firmware/`)
- [`firmware/Boosted_XRB_Battery_Emulator/Boosted_XRB_Battery_Emulator.ino`](firmware/Boosted_XRB_Battery_Emulator/Boosted_XRB_Battery_Emulator.ino) — Main ESP32-S3 emulator sketch (`v0.6.4`): reads telemetry (voltage, current, SoC, MOSFET state, NTC temperatures, and real 13S cell voltages via JBD cmd `0x04`) and broadcasts the XRB `v2.5.1` CAN frames at 250 kbps. Includes serial command `'k'` for virtual 5-click remote pairing, `'s'` for status output, and status LED handling on `D4`.
- [`firmware/Boosted_Hardware_Diagnostics_Sniffer/Boosted_Hardware_Diagnostics_Sniffer.ino`](firmware/Boosted_Hardware_Diagnostics_Sniffer/Boosted_Hardware_Diagnostics_Sniffer.ino) — Bench test sketch (`v0.6.4`) to verify soldering and component orientation on the `SORA 0.2` PCB over 5 V USB before connecting the battery or ESC (`'t'` CAN transceiver test, `'b'` isolated BMS UART test, `'u'` static U2 test, `'l'` U3 toggle test on `D3`, and `'0'..'5'` LED1 pattern tests on `D4`).

### Hardware & Documentation (`hardware/`, `docs/`)
- [`hardware/EasyEDA/BOOSTED_SORA_0.2_PCB_65x56mm_EasyEDA.json`](hardware/EasyEDA/BOOSTED_SORA_0.2_PCB_65x56mm_EasyEDA.json) — EasyEDA Standard PCB layout (`65 × 56 mm`).
- [`hardware/schema_elettrico_grafico.html`](hardware/schema_elettrico_grafico.html) — Visual HTML schematic and PCB reference.
- [`hardware/schema_elettrico_isolato_PC817.md`](hardware/schema_elettrico_isolato_PC817.md) — Schematic notes, isolation details, and BOM (in Italian).
- [`docs/PROCEDURA_COLLAUDO_HARDWARE.md`](docs/PROCEDURA_COLLAUDO_HARDWARE.md) — Step-by-step cold bench test procedure for the assembled PCB (in Italian).

---

## Build Photos

| JBD BMS Cell Check | Bench Discharge Test |
| :---: | :---: |
| <img src="docs/images/build_photo_01.jpg" width="280" alt="JBD BMS cell voltages"/> | <img src="docs/images/build_photo_02.jpg" width="320" alt="Bench discharge test"/> |

| Breadboard Testing on Mini X | Assembled `SORA 0.2` PCB |
| :---: | :---: |
| <img src="docs/images/build_photo_03.jpg" width="340" alt="Breadboard prototyping"/> | <img src="docs/images/build_photo_04.jpg" width="300" alt="Assembled SORA 0.2 PCB"/> |

| Mounted in XR Tray (`JBD` + `SORA 0.2`) | Trimmed Internal Ribs on XR Lid |
| :---: | :---: |
| <img src="docs/images/build_photo_05.jpg" width="300" alt="JBD BMS and SORA 0.2 inside XR tray"/> | <img src="docs/images/build_photo_06.jpg" width="300" alt="Trimmed internal ribs inside XR lid"/> |

---

## Credits & References
- **David Wang (XR General Hospital)** — Huge thank you for sharing the real XRB `v2.5.1` CAN trace that unblocked this project.
- **Robert Scullin** — [`beambreak`](https://github.com/rscullin/beambreak)
- **Alexander Krysl (`axkrysl47`)** — [`BoostedBreak`](https://github.com/axkrysl47/BoostedBreak)
- **Author**: Marco Bruzzone Sorasio (`marco.sorasio@gmail.com`) — MIT License
