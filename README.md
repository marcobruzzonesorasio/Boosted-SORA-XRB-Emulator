# BOOSTED SORA 0.2 — Open-Source XR Battery (XRB) CAN Emulator & Custom PCB

[![License: MIT](https://img.shields.io/badge/License-MIT-green.svg)](LICENSE)
[![Platform: Seeed XIAO ESP32-S3](https://img.shields.io/badge/MCU-Seeed%20XIAO%20ESP32--S3-blue.svg)]()
[![CAN: 250 kbps 29-bit](https://img.shields.io/badge/CAN%20Bus-250%20kbps%20Extended-orange.svg)]()
[![Status: Hardware Validated / Seeking XRB CAN Trace](https://img.shields.io/badge/Status-Seeking%20XRB%20v2.5.1%20CAN%20Trace-yellow.svg)]()

**An open-source drop-in replacement electronics carrier PCB (`BOOSTED - SORA 0.2`) + ESP32-S3 firmware to restore Boosted Board V2/V3/Mini X decks using a 13S2P Li-Ion pack and a JBD Smart BMS (`SP14S004`).**

> **🙏 Call for Help (XR General Hospital / Boosted Legacy Community):**
> Our custom PCB (**BOOSTED - SORA 0.2**) is fabricated, assembled, and communicating cleanly with a **Boosted Mini X ESC (v2.3.3)** with **zero CAN bus errors**. The ESC accepts our handshake (`0x34316 -> 02 06 00`), updates the remote's 5 battery LEDs from our SoC, arms the motors, and spins both wheels — **but cuts out after ~0.5s of throttle with rapid remote beeps**, while BLE apps (Ride / BlastOff) report **`Battery Type: Standard Range`** and **`Battery FW: v.2.228.0.0`**.
>
> **All we need to finish this open-source XRB emulator is a 10-second raw CAN trace (`.trc` / `candump`) captured from a real Boosted XR Battery (`v2.5.1`) connected to an ESC from boot through gentle throttle!** (See [Section 5](#5-how-you-can-help-needed-can-trace) below.)

---

## 1. Phase 1 — Battery Pack Restoration: Cell Testing, Balancing & Discharge Validation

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
   - Connected the external **latching power switch (`SW1`)** to the BMS's dedicated 2-pin `SW` port so turning off the board opens the discharge MOSFET (`DSG = OFF`) while keeping regenerative/charger path management safe.
   - Verified over Bluetooth/UART that pack voltage (`~50.8V`), current (`mA`), SoC (`%`), and MOSFET states (`CHG`/`DSG`) track accurately in real time.

---

## 2. Phase 2 — Galvanically Isolated JBD BMS UART Communication

A critical design requirement when pairing a **Common-Port JBD BMS** with an MCU powered from the switched ESC side (`C-`) is **strict galvanic isolation**: the JBD UART port is referenced to **Domain 1 (`B-` / cell negative)**, whereas the ESP32-S3 and CAN transceiver are referenced to **Domain 2 (`C-` / switched ESC negative)**. Connecting `B-` and `C-` directly would bypass the BMS protection MOSFETs!

### Isolated 3× `PC817` Architecture (`5000 Vrms` barrier)
- **Channel 1 (`U1`: `BMS_TX` → `XIAO D7 / GPIO44`)**: Receives JBD UART telemetry at **9600 baud (8N1)** into a pull-down resistor (`R2 = 2.2 kΩ` to `C-`).
- **Channel 2 (`U2`: `XIAO D6 / GPIO43` → `BMS_RX`)**: Sends JBD polling commands (`0xDD 0xA5 0x03 0x00 0xFF 0xFD 0x77`) active-LOW through `R3 = 470 Ω`.
- **Channel 3 (`U3`: Zero-Drain Pull-Up Switch & Charging LED Driver)**:
  - Driven by **`XIAO D3 (GPIO4)`** through `R5 = 470 Ω`.
  - Feeds `BMS_RX` pull-up from `BMS V+` via `R4 = 20 kΩ` **only when the MCU is powered** — guaranteeing **0 µA winter storage drain** when the board is off.
  - **Dual-Purpose Green `LED1` Clamp**: The stock Boosted green power LED clamps `BMS_RX` safely to **`~2.1V`** (protecting the 3.3V JBD UART input from the 50V `V+` rail, with an optional **3.3V Zener** in parallel on the back of the PCB as a mechanical fail-safe).
  - **Smart Charging Blink**: When the charger is connected with `SW1` open (`DSG = OFF` and charging current `> 50 mA`), firmware toggles `D3` at **1 Hz** so `LED1` blinks during charging and turns solid ON at `SoC ≥ 99%` (briefly holding `D3 = HIGH` during the 7 ms UART poll transmission so zero packets are dropped).
- **Non-Blocking UART Parser**: Firmware reads the 31+ byte JBD `0xDD 0x03` Basic Info packet asynchronously byte-by-byte (`0 ms` CPU blocking), extracting Pack Voltage (`mV`), Signed Current (`mA`), SoC (`%`), and `CHG`/`DSG` MOSFET flags without ever jittering the 20 ms CAN heartbeat.

---

## 3. Phase 3 — Custom Carrier PCB (`BOOSTED - SORA 0.1` → `SORA 0.2`) & Bench Validation

We designed a **`65.0 × 56.0 mm`** drop-in carrier PCB aligned to the exact Boosted XR enclosure mounting holes (`X = 7.5 / 57.5 mm, Y = 32.5 mm`), stock green `LED1` window (`X = 32.5, Y = 11.5 mm`), and `SW1` button (`X = 32.5, Y = 20.5 mm`).

### Evolution from `SORA 0.1` Prototype to `SORA 0.2`
After fabricating and test-fitting the first **`SORA 0.1`** prototype, **`SORA 0.2`** resolved every physical clearance issue:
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
| [`Boosted_XRB_Battery_Emulator.ino`](firmware/Boosted_XRB_Battery_Emulator/Boosted_XRB_Battery_Emulator.ino) | Main emulator: non-blocking JBD UART + 29-bit Boosted CAN broadcaster (`20/100/250/1000 ms`), virtual 5-click remote pairing (`'k'`), and charging LED blink (`D3`). |
| [`Boosted_ESC_Fault_Analyzer.ino`](firmware/Boosted_ESC_Fault_Analyzer/Boosted_ESC_Fault_Analyzer.ino) | Black-box CAN/BMS diagnostic tool: logs unexpected ESC IDs, monitors TWAI `TEC/REC/BusErr` for PWM EMI, live voltage/SoC simulator (`'0'..'5'`), and XRB identity profiles (`'a','b','c','g'`). |
| [`Boosted_Hardware_Diagnostics_Sniffer.ino`](firmware/Boosted_Hardware_Diagnostics_Sniffer/Boosted_Hardware_Diagnostics_Sniffer.ino) | Cold 5V USB bench test: CAN loopback + nanosecond slew-rate test (`'t'`), U3 blink test (`'l'`), U2 static multimeter test (`'u'`). |

---

## 4. Phase 4 — Live Mini X Testing, What Works & Current Blocker

### What Already Works on Real Hardware
- ✅ **PCB `SORA 0.2`** fabricated, soldered, and mounted inside the Boosted XR enclosure.
- ✅ **JBD BMS UART** live telemetry verified (`50.8V`, `-1.5A to -2.3A` under spin, `SoC`, `DSG=ON`).
- ✅ **CAN Bus (250 kbps, 29-bit)** rock-solid with **ZERO EMI errors** during motor PWM (`TEC = 0`, `REC = 0`, `+0 BusErr` during throttle).
- ✅ **ESC Registration Handshake succeeds**:
  ```text
  [1381475 ms] [ESC -> BTY] 0x34316 Data: 01 0C 00  <-- Registration Request
  [1381475 ms] [TX -> ESC]  XRB Registration Sequence sent
  [1381588 ms] [ESC -> BTY] 0x34316 Data: 02 06 00  <-- Registration ACCEPTED!
  [1381685 ms] [ESC PING]   0x3434B Data: 00 00 00 00 00 00 00 00 (every 100 ms)
  ```
- ✅ **Remote Telemetry & Control**:
  - Boosted remote pairs cleanly (`'k'` virtual 5-click).
  - The 5 remote battery LEDs track our emulated `0x33449` SoC in real time.
  - Holding the deadman trigger arms the ESC (audible PWM hum, **no fault, no beeps**).
  - Gently rolling the thumbwheel spins **both wheels smoothly**.

### Current Blocker & Diagnostic Evidence
**Symptom**: After ~0.5s of gentle throttle (in both Mode 1 Beginner and Mode 3 Expert, with both motors or either motor individually), the ESC cuts motor power and triggers **rapid remote beeps for a few seconds** (5 remote LEDs stay solid, blue LED stays in normal mode blink).

**What the Black-Box Analyzer & BlastOff BLE App revealed:**
1. **No CAN fault or EMI**: `0x3434B` stays `00 00 00 00 00 00 00 00`, no extra ESC CAN IDs appear, and TWAI `TEC`/`REC`/`BusErr` stay at `+0`.
2. **The ESC still identifies the battery as `Standard Range` (`FW v.2.228.0.0`)**:

<p align="center">
  <img src="docs/images/blastoff_esc_status.png" alt="BlastOff ESC Status showing Standard Range and v.2.228.0.0" width="320"/>
</p>

- `Vehicle Type`: `Mini X` | `Firmware`: `v2.3.3` | `Max Mode`: `EXPERT`
- `Battery S/N`: `1450709556` (`0x56781234` — updates live whenever we change `0x33441` bytes 0–3!)
- **`Battery Type`: `Standard Range`** (even though we send `A2 0F` in `0x05415`/`0x33442`/`0x33449` and `81 10 C4 09 0D 00 00 00` in `0x33443`!)
- **`Battery FW`: `v.2.228.0.0`** (does not change when updating `0x33440` or `0x05415`!)

**Strong Hypothesis**: Because our emulated XRB frames were reconstructed from public message tables (`BoostedBreak` / `BeamBREak`) without a raw XRB trace, the ESC falls back to **Standard Range (12S LiFePO4, max 43.2V)** while measuring **50.8V** on its physical DC-link ADC — triggering an internal overvoltage / safety cutout as soon as the motors spin.

---

## 5. How You Can Help (Needed CAN Trace)

If you have a working **Boosted XR Battery (`v2.5.1` or `v2.1.7`)** and a CAN adapter (PCAN-USB, CANable, SavvyCAN, ESP32 sniffer):

We would be massively grateful for a **10–15 second raw CAN log** (`.trc`, `.csv`, or `candump` format at **250 kbps, 29-bit extended IDs**) capturing:
1. **Boot & Registration handshake** between XRB and ESC (`v2.3.3` / `v2.7.2`).
2. **Idle state** (2–3 seconds).
3. **Gentle free-wheel throttle** (2–3 seconds).

Feel free to open a **GitHub Issue / Pull Request** with the trace file! Once we decode the exact missing XRB identity / runtime frames, we will publish the complete, working open-source XRB emulator + `SORA 0.2` PCB for the entire Boosted community.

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

## Credits & References
- **Robert Scullin** — [`beambreak`](https://github.com/rscullin/beambreak) (SR Battery CAN reverse engineering & hardware pinouts)
- **Alexander Krysl (`axkrysl47`)** — [`BoostedBreak`](https://github.com/axkrysl47/BoostedBreak) (29-bit XRB/ESC CAN message table)
- **XR General Hospital** — Community preservation of Boosted XR hardware
- **Author**: Marco Bruzzone Sorasio (`marco.sorasio@gmail.com`) — MIT License
