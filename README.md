# BOOSTED SORA 0.2 — Open-Source XR Battery (XRB) CAN Emulator & Custom PCB

[![License: MIT](https://img.shields.io/badge/License-MIT-green.svg)](LICENSE)
[![Platform: Seeed XIAO ESP32-S3](https://img.shields.io/badge/MCU-Seeed%20XIAO%20ESP32--S3-blue.svg)]()
[![CAN: 250 kbps 29-bit](https://img.shields.io/badge/CAN%20Bus-250%20kbps%20Extended-orange.svg)]()
[![Status: WORKING — XRB v2.5.1 Verified](https://img.shields.io/badge/Status-WORKING%20%E2%80%94%20XRB%20v2.5.1%20Verified-brightgreen.svg)]()

**A fully working, open-source drop-in replacement electronics carrier PCB (`BOOSTED - SORA 0.2`) + ESP32-S3 firmware (`v6.0`) to restore dead Boosted Board V2/V3/Mini X XR packs using a standard 13S2P Li-Ion pack and a JBD Smart BMS (`SP14S004`).**

> **🎉 MILESTONE REACHED — HUGE THANK YOU TO DAVID WANG (XR General Hospital)!**
> Thanks to **David Wang** promptly sharing a genuine **10-second Boosted XRB `v2.5.1` CAN trace** (`BOOT` → `IDLE` → `THROTTLE`), we decoded the exact missing power-limit and extended-identity frames and released **Firmware `v6.0`**.
>
> **Result on real Boosted Mini X (`ESC v2.3.3`)**:
> - ✅ Recognized natively as **`Battery Type: Extended Range`** and **`Battery FW: v.2.5.1.0`** in BlastOff / Ride BLE!
> - ✅ Smooth continuous throttle & reverse with **zero cutouts, zero remote beeps, and zero CAN bus errors**!
> - ✅ Live SoC %, range (`13.0 mi`), 5 remote battery LEDs, real JBD NTC temperatures, and synchronized 1 Hz charging LED blink!

---

## 1. Live Progress — Working Boosted Mini X Demo & BlastOff Verification

### Video Demo (Working Mini X on `SORA 0.2` + Firmware `v6.0`)
🎥 **[Watch / Download Live Bench Test Video (`docs/media/mini_x_working_demo.mp4`)](docs/media/mini_x_working_demo.mp4)** — Boosted Mini X running continuously under remote throttle with `BOOSTED - SORA 0.2` installed inside the XR enclosure.

### BlastOff BLE App — Before (`v5.0`) vs After (`v6.0`, calibrated on David Wang's XRB Trace)

| Before (`v5.0` — Missing Power-Limit & Misordered Identity) | After (`v6.0` — Full XRB `v2.5.1` Protocol Match) |
| :---: | :---: |
| <img src="docs/images/blastoff_esc_status.png" alt="Before: Standard Range v.2.228.0.0" width="280"/> | <img src="docs/images/blastoff_xrb_v251_working.png" alt="After: Extended Range v.2.5.1.0" width="280"/> |
| ❌ Detected as `Standard Range` / `FW v.2.228.0.0`<br>❌ ESC cut out after ~0.5 s of throttle with remote beeps | ✅ Detected as **`Extended Range`** / **`FW v.2.5.1.0`**<br>✅ **`93%` Charge / `13.0 mi` Range / `EXPERT` Mode**<br>✅ Smooth continuous throttle with **0 CAN errors** |

---

## 2. Phase 1 — Battery Pack Restoration: Cell Testing, Balancing & Discharge Validation

Before replacing the stock BMS electronics, the **13S2P** pack (26× 18650 high-drain cells) underwent a full electrical validation workflow:

1. **Disassembly & Inspection**:
   - Opened the Boosted XR enclosure, removed the dead original BMS PCB, and verified mechanical integrity of the nickel busbars and cell holders.
2. **Individual Parallel-Group & Cell Diagnostics**:
   - Measured open-circuit voltage (OCV) and internal resistance (IR) across all 13 series groups to identify weak, drifting, or high-IR cells.
   - Replaced/reconditioned out-of-spec cells so all 13 groups share matched capacity and low internal resistance.
3. **Top-Balancing & Discharge Testing**:
   - Balanced all 13 series groups to within **< 10 mV delta** before connecting the new BMS.
   - Performed controlled **charge/discharge cycle tests** to verify voltage stability under load (minimal voltage sag), thermal behavior, and real usable capacity.
4. **JBD Smart BMS (`SP14S004` Common-Port) Integration**:
   - Wired the 13S balance harness and heavy-gauge `B-` / `C-` power leads to a **JBD SP14S004** Smart BMS.
   - Connected the external **latching power switch (`SW1`)** to the BMS's dedicated 2-pin `SW` port so turning off the board opens the discharge MOSFET (`DSG = OFF`) while keeping charger path management safe.
   - Verified over Bluetooth/UART that pack voltage (`~50.8V`), current (`mA`), SoC (`%`), NTC temperatures, and MOSFET states (`CHG`/`DSG`) track accurately in real time.

---

## 3. Phase 2 — Galvanically Isolated JBD BMS UART & Smart Charging LED (`U3`)

A critical design requirement when pairing a **Common-Port JBD BMS** with an MCU powered from the switched ESC side (`C-`) is **strict galvanic isolation**: the JBD UART port is referenced to **Domain 1 (`B-` / cell negative)**, whereas the ESP32-S3 and CAN transceiver are referenced to **Domain 2 (`C-` / switched ESC negative)**. Connecting `B-` and `C-` directly would bypass the BMS protection MOSFETs!

### Isolated 3× `PC817` Architecture (`5000 Vrms` barrier)
- **Channel 1 (`U1`: `BMS_TX` → `XIAO D7 / GPIO44`)**: Receives JBD UART telemetry at **9600 baud (8N1)** into a pull-down resistor (`R2 = 2.2 kΩ` to `C-`).
- **Channel 2 (`U2`: `XIAO D6 / GPIO43` → `BMS_RX`)**: Sends JBD polling commands (`0xDD 0xA5 0x03 0x00 0xFF 0xFD 0x77`) active-LOW through `R3 = 470 Ω`.
- **Channel 3 (`U3`: Zero-Drain Pull-Up Switch & Synchronized Charging LED Driver)**:
  - Driven by **`XIAO D3 (GPIO4)`** through `R5 = 470 Ω`.
  - Feeds `BMS_RX` pull-up from `BMS V+` via `R4 = 20 kΩ` **only when the MCU is powered** — guaranteeing **0 µA winter storage drain** when the board is off.
  - **Dual-Purpose Green `LED1` Clamp**: The stock Boosted green power LED clamps `BMS_RX` safely to **`~2.1V`** (protecting the 3.3V JBD UART input from the 50V `V+` rail, with an optional **3.3V Zener** in parallel on the back of the PCB as a mechanical fail-safe).
  - **Clean 1 Hz Synchronized Charging Blink (`v6.0`)**: When the charger is plugged in with `SW1` open (`DSG = OFF`, charging current `> 50 mA`), firmware toggles `D3` cleanly at **1 Hz (500 ms ON / 500 ms OFF)** and **synchronizes the JBD UART poll to the exact start of each 500 ms ON window** (the JBD responds in ~45 ms, leaving the 500 ms OFF window completely dark with zero micro-flashes). Once `SoC ≥ 99%`, `LED1` returns **solid ON**.
- **Non-Blocking UART Parser**: Reads the 31+ byte JBD `0xDD 0x03` Basic Info packet asynchronously byte-by-byte (`0 ms` CPU blocking), extracting Pack Voltage (`mV`), Signed Current (`mA`), SoC (`%`), `CHG`/`DSG` MOSFET flags, and **both NTC thermistors (`T1`/`T2`)** without ever jittering the 20 ms CAN heartbeat.

---

## 4. Phase 3 — Decoded Boosted XRB `v2.5.1` CAN Protocol (250 kbps, 29-bit)

Analyzing David Wang's genuine XRB `v2.5.1` trace revealed the exact frame structure required by Boosted ESCs (`v2.3.3` / `v2.7.2` / `v3.3.2`) — solving both the throttle cutout and the BLE identification issues:

### A. Critical 20 ms (50 Hz) Real-Time Power & Voltage Block
| Order | 20-bit Header | DLC | Payload Structure (Little-Endian) | Function |
| :---: | :---: | :---: | :--- | :--- |
| 1 | **`0x33448`** | 8 | `I_dis_max_mA` (`u32`, `35000` mA) + `I_reg_max_mA` (`u32`, `20000` mA / `7500` mA if SoC ≥ 98%) | Instantaneous discharge & regen **current limits** |
| 2 | **`0x23417`** | 8 | `0x02` + `P_dis_max_mW` (`u32`, `1350000` mW = 1350 W) + `P_reg_max_mW` (`u24`, `V_pack × I_reg_max`) | Instantaneous discharge & regen **power budget** *(missing this caused the 0.5 s throttle cutout!)* |
| 3 | **`0x13417`** | 1 | `0x00` | Multi-frame power-limit terminator / OK status flag |
| 4 | **`0x33445`** | 8 | `cellMin_mV` (`u16`) + `cellMax_mV` (`u16`) + `pack_mV` (`u16`) + `0x0000` | Real-time cell & pack voltages |

### B. Boot Handshake & Extended BLE Identity (`0x34316`)
- **Boot Burst (every 25 ms until ESC confirms `0x34316 -> 02 06 00`)**:
  - `0x33440`: `02 05 01 39 30 38 34 30` (Firmware **`v2.5.1`** + ASCII `"90840"`)
  - `0x33441`: `<6-byte Serial>` + **`01 41`** *(XRB hardware model suffix)*
  - `0x33442`: `00 00 A2 0F 00 00 00 00` (`4002` XRB ID)
  - `0x33443`: `81 10 C4 09 0D 00 00 00` (XRB hardware descriptor)
  - `0x33417`: `00 7D 00 64 00 64 00` (7B) + `01 0A` (2B)
- **Extended Identity Response to `0x34316 -> 01 0C 00`** *(exact multi-frame order required by ESC/BLE!)*:
  1. **`0x25415`** (8B): `00 00 <SN0..SN5>`
  2. **`0x05415`** (8B): **`01 41`** + **`02 05 01`** + `00` + **`A2 0F`**
  3. **`0x15415`** (3B): `00 00 02`

### C. Periodic Telemetry Frames
| Period | 20-bit Header | DLC | Content |
| :---: | :---: | :---: | :--- |
| **100 ms** | **`0x3344A`** | 8 | `00 00` + `-(uptime_ms)` (`i16`) + `00 00` + `(uptime_ms & 0xFF)` + `00` |
| **250 ms** | **`0x33442`** | 8 | `00 00 A2 0F 00 00 00 00` (XRB keep-alive ping) |
| **250 ms** | **`0x33447`** | 8 | `avgCurrent_mA` (`i32`) + `instCurrent_mA` (`i32`), negative = discharge |
| **250 ms** | **`0x33449`** | 8 | `remCap_mAh` (`u16`) + `fullCap_mAh` (`u16`, `4002`) + `SoC_%` (`u16`) + `LED_bars` (`u16`, `0–5`) |
| **1000 ms** | **`0x3344E`** | 8 | Battery RTC clock `[sec, min, hr, day, dow, month, year, 0]` |
| **2000 ms** | **`0x33446`** | 8 | Real JBD NTC temperatures `[T_min, T_min, T_max, T_max]` (`u16` LE in `0.01 °C`) |

---

## 5. Phase 4 — Custom Carrier PCB (`BOOSTED - SORA 0.1` → `SORA 0.2`) & Firmware Files

We designed a **`65.0 × 56.0 mm`** drop-in carrier PCB aligned to the exact Boosted XR enclosure mounting holes (`X = 7.5 / 57.5 mm, Y = 32.5 mm`), stock green `LED1` window (`X = 32.5, Y = 11.5 mm`), and `SW1` button (`X = 32.5, Y = 20.5 mm`).

### Evolution from `SORA 0.1` Prototype to `SORA 0.2`
- **Real `XL7015` Buck Footprint (`40.0 × 12.5 mm`)** with dedicated pockets on the left to lay flat the `C_IN` (`33 µF / 100V`), `C_OUT` (`100 µF / 50V`) capacitors and the blue multi-turn **`Baoter 3296`** trimmer.
- **Schottky Diode `D_BUCK` (`SS14` / `1N5819`)** with enlarged `9.0 mm` pitch (prevents USB back-feeding while flashing/debugging on the board).
- **Enlarged Resistor Pitches (`8.5 mm`)** for all 1/4W resistors (`R2`, `R3`, `R4`, `R5`) and strict counterclockwise DIP-4 `PC817` footprints with Pin-1 dots.
- **Face-Up `MCU-230` (`SN65HVD230`)** 6-pin inline mounting with Pin 8 `Rs` grounded (verified `< 150 ns` rise/fall times at 250 kbps via our cold bench test sketch).
- **Blue SENSE Wire (`Higo 5-pin`)**: Left disconnected (confirmed pulled to GND by the ESC for passive BMS presence detection).

### Hardware & Documentation Files
- EasyEDA Standard PCB JSON (fabricated & verified): [`hardware/EasyEDA/BOOSTED_SORA_0.2_PCB_65x56mm_EasyEDA.json`](hardware/EasyEDA/BOOSTED_SORA_0.2_PCB_65x56mm_EasyEDA.json)
- Interactive 1:1 HTML Schematic + PCB Viewer: [`hardware/schema_elettrico_grafico.html`](hardware/schema_elettrico_grafico.html)
- Full BOM & Isolation Architecture: [`hardware/schema_elettrico_isolato_PC817.md`](hardware/schema_elettrico_isolato_PC817.md)
- Cold Bench Test Protocol (5V USB): [`docs/PROCEDURA_COLLAUDO_HARDWARE.md`](docs/PROCEDURA_COLLAUDO_HARDWARE.md)

### Firmware Sketches ([`firmware/`](firmware/))
| Sketch | Purpose |
| :--- | :--- |
| [`Boosted_XRB_Battery_Emulator.ino`](firmware/Boosted_XRB_Battery_Emulator/Boosted_XRB_Battery_Emulator.ino) | **Main Working Firmware (`v6.0`)**: non-blocking JBD UART (voltage, current, SoC, NTC temps, MOSFETs) + full XRB `v2.5.1` 29-bit CAN protocol (`0x33448`/`0x23417`/`0x13417`/`0x33445`/`0x33446`/`0x33447`/`0x33449`/`0x3344A`/`0x3344E`), virtual 5-click remote pairing (`'k'`), and synchronized 1 Hz charging LED blink (`D3`). |
| [`Boosted_ESC_Fault_Analyzer.ino`](firmware/Boosted_ESC_Fault_Analyzer/Boosted_ESC_Fault_Analyzer.ino) | Black-box CAN/BMS diagnostic tool used during reverse engineering: monitors TWAI `TEC/REC/BusErr` for PWM EMI and tests XRB identity profiles. |
| [`Boosted_Hardware_Diagnostics_Sniffer.ino`](firmware/Boosted_Hardware_Diagnostics_Sniffer/Boosted_Hardware_Diagnostics_Sniffer.ino) | Cold 5V USB bench test: CAN loopback + nanosecond slew-rate test (`'t'`), U3 blink test (`'l'`), U2 static multimeter test (`'u'`). |

---

## 6. Mechanical Integration & Build Gallery

To fit the **JBD `SP14S004` Smart BMS** and the **`BOOSTED - SORA 0.2`** carrier PCB cleanly inside the stock Boosted XR plastic outer shell, the internal reinforcement ribs on the underside of the lid must be shaved flat (using a rotary tool / Dremel) while preserving the original power button/LED window and perimeter sealing lip.

| 1. JBD BMS Cell Diagnostics & Balancing | 2. Bench Discharge & Load Validation |
| :---: | :---: |
| <img src="docs/images/build_photo_01.jpg" width="280" alt="JBD BMS cell voltages and temperatures"/> | <img src="docs/images/build_photo_02.jpg" width="320" alt="Controlled bench discharge test with watt-meter"/> |
| *Live 13S cell voltage monitoring & thermal check (`MOS`, `T1`, `T2`) via JBD Smart BMS app.* | *Controlled pack discharge test with inline watt-meter and active load to verify sag and capacity.* |

| 3. Live Breadboard CAN Prototyping on Mini X | 4. Assembled `BOOSTED - SORA 0.2` Carrier PCB |
| :---: | :---: |
| <img src="docs/images/build_photo_03.jpg" width="360" alt="Breadboard prototyping on Boosted Mini X"/> | <img src="docs/images/build_photo_04.jpg" width="300" alt="Assembled BOOSTED SORA 0.2 PCB"/> |
| *Initial isolated breadboard validation connected directly to the Boosted Mini X ESC.* | *Assembled `65.0 × 56.0 mm` PCB: XIAO ESP32-S3, face-up MCU-230, 3× PC817 barrier, XL7015 with laid-flat capacitors.* |

| 5. Full Pack Integration (`JBD SP14S004` + `SORA 0.2`) | 6. Original XR Shell Internal Rib Trimming |
| :---: | :---: |
| <img src="docs/images/build_photo_05.jpg" width="300" alt="JBD BMS and SORA 0.2 mounted inside XR battery tray"/> | <img src="docs/images/build_photo_06.jpg" width="300" alt="Trimmed internal ribs inside original XR plastic housing"/> |
| *Final drop-in mounting inside the XR tray: JBD BMS wired to `SORA 0.2` (with laid-flat blue `Baoter 3296` trimmer).* | *Internal plastic ribs shaved down to create clearance for the JBD BMS heatsink and `SORA 0.2` electronics.* |

---

## Credits & Special Thanks
- **🌟 David Wang (`XR General Hospital`)** — **Massive thank you!** His prompt support and raw **XRB `v2.5.1` CAN trace** (`BOOT`/`IDLE`/`THROTTLE`) were the decisive breakthrough that allowed us to decode the exact 20 ms power-budget frames (`0x23417`/`0x13417`/`0x33448`), NTC temperatures (`0x33446`), and `0x*5415` extended identity order, bringing this open-source XRB emulator across the finish line!
- **Robert Scullin** — [`beambreak`](https://github.com/rscullin/beambreak) (SR Battery CAN reverse engineering & hardware pinouts)
- **Alexander Krysl (`axkrysl47`)** — [`BoostedBreak`](https://github.com/axkrysl47/BoostedBreak) (29-bit XRB/ESC CAN message table)
- **Author**: Marco Bruzzone Sorasio (`marco.sorasio@gmail.com`) — MIT License
