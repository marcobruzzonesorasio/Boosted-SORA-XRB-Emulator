# Boosted Board XR Battery (`XRB v2.5.1`) — Verified CAN Bus Reference

This document summarizes the **Boosted Extended Range (`XRB`, 13S2P, `v2.5.1`)** CAN bus protocol as verified against:
1. A real Boosted XR (`v2.5.1`) CAN bus capture ([`xrb_trace_20261208_225830_relabeled.csv`](../xrb_trace_20261208_225830_relabeled.csv), shared by David Wang / XR General Hospital).
2. Live bench and early street testing (`~10 km`) on a **Boosted Mini X (`ESC v2.3.3`)** running [`Boosted_XRB_Battery_Emulator.ino`](../firmware/Boosted_XRB_Battery_Emulator/Boosted_XRB_Battery_Emulator.ino) (`v0.6.4`) + BlastOff BLE telemetry.
3. Cross-referencing with [`axkrysl47/BoostedBreak`](https://github.com/axkrysl47/BoostedBreak/blob/main/CAN/BoostedCANMessageTable.md) and [`rscullin/beambreak`](https://github.com/rscullin/beambreak).

---

## 1. Bus Parameters & Frame Encoding

- **Bitrate:** `250 kbps`
- **Frame Type:** 29-bit Extended CAN ID (`EXTD = 1`, `RTR = 0`)
- **CAN ID Layout:**
  ```text
  0x10 [Header : 20 bits] [Counter : 4 bits]
  can_id = 0x10000000 | ((header20 & 0xFFFFF) << 4) | (rolling_counter & 0x0F)
  ```
  - `Counter` increments `0x0 → 0xF` (wrapping) on each transmitted frame from a node.
- **Byte Order:** Multi-byte telemetry values are **Little-Endian** (`[D1:0]`, `[D3:0]`, etc.), unless noted otherwise.

---

## 2. Key Corrections & Additions vs. `BoostedBreak`

The table in [`BoostedBreak`](https://github.com/axkrysl47/BoostedBreak/blob/main/CAN/BoostedCANMessageTable.md) was the starting point for this work, but several XRB `v2.5.1` frames were still listed as *Unknown* or had different DLCs/rates. On `ESC v2.3.3`, missing or misformatted power-limit frames cause the ESC to cut throttle after ~0.5 s.

| Header | Previously in `BoostedBreak` | Verified Meaning (`XRB v2.5.1` trace + Mini X `ESC v2.3.3`) |
| :---: | :--- | :--- |
| **`0x33448`** | `Unknown (Counter?)` (`0xB888` = "Active"?) | **Max Discharge & Regen Current Limits (`mA`)**: `[D3:0]` = `uint32_t` LE max discharge current (e.g. `B8 88 00 00` = **`35,000 mA`**); `[D7:4]` = `uint32_t` LE max regen current (e.g. `D8 59 00 00` = **`23,000 mA`**, reduced to `7,156 mA` at `100%` SoC). |
| **`0x23417` + `0x13417`** | `Debug Code (Start/End)` (`8B` + `8B`) | **Max Discharge & Regen Power Limits (`mW`, multi-frame, `20 ms`)**: `0x23417` (`8B`) = `{0x02, maxDisMw[0..3], maxRegMw[0..2]}` + `0x13417` (**`1B`**) = `{maxRegMw[3]}`. Example from trace: `02 70 99 14 00 74 AF 05` + `00` → **`1,350,000 mW`** discharge / **`372,596 mW`** regen (`7.156 A × ~52 V`). **Required** to prevent ESC throttle cutout. |
| **`0x33446`** | `Unknown (Calibration?)`, `20 ms` | **Battery NTC Temperatures (`0.01 °C`)**, sent every **`2000 ms`** (`0.5 Hz`): four `int16_t` LE values (`[D1:0]`, `[D3:2]` = min temp; `[D5:4]`, `[D7:6]` = max temp). Trace example: `9B 08 9B 08 E7 08 E7 08` = `22.03 °C` / `22.79 °C`. |
| **`0x25415` → `0x05415` → `0x15415`** | Listed separately (no order note) | **Extended Identity Response** to ESC `0x34316` (`01 0C 00`). Must be sent in exact order **`0x25415` (8B) → `0x05415` (8B) → `0x15415` (3B)** spaced ~`2 ms` apart so the ESC confirms with `0x34316` (`02 06 00`) and reports `Extended Range v.2.5.1.0` over BLE. |
| **`0x33441`** | 4-byte serial | Carries the **6-byte serial** in `[D0:5]` followed by the 2-byte XRB hardware suffix **`0x01 0x41`** in `[D6:7]`. |
| **`0x3B41A`** | `Len = 8` | **`Len = 3`** in both the real `v2.5.1` trace (`00 07 04`, `00 0E 04`) and working remote pairing (`00 0D 04` = 5 clicks). |

---

## 3. Complete `XRB v2.5.1` ↔ `ESC v2.3.3` Message Table

### A. Boot & Registration Handshake

1. On boot (or upon receiving ESC `0x34344`), the battery sends the boot announcement burst every **`25 ms`** until the ESC confirms registration (`0x34316` with `02 06 00`):

| Header | Dir | DLC | Period | Payload Example (Real Trace) | Meaning |
| :---: | :---: | :---: | :---: | :--- | :--- |
| **`0x33440`** | BTY→ESC | `8` | `25 ms` (boot) | `02 05 01 39 30 38 34 30` | Firmware version `v2.5.1` (`D0..D2`) + ASCII build tag `"90840"` (`D3..D7`). |
| **`0x33441`** | BTY→ESC | `8` | `25 ms` (boot) | `49 54 E3 12 57 8D 01 41` | 6-byte battery serial (`D0..D5`) + XRB HW suffix `0x01 0x41` (`D6..D7`). |
| **`0x33442`** | BTY→ESC | `8` | `25 ms` (boot) / `250 ms` | `00 00 A2 0F 00 00 00 00` | Battery keep-alive / type ping (`[D2:3]` = `A2 0F` → `0x0FA2` = `4002` XRB code). |
| **`0x33443`** | BTY→ESC | `8` | `25 ms` (boot) | `81 10 C4 09 0D 00 00 00` | XRB hardware identifier (`D4 = 0x0D` = 13S; SRB uses `D2 0F CA 08 0C ...`). |
| **`0x33417`** | BTY→ESC | `7` | `25 ms` (boot) | `00 7D 00 64 00 64 00` | XRB Registration Request. |
| **`0x33417`** | BTY→ESC | `2` | `25 ms` (boot) | `01 0A` | XRB Ready / Standby state. |

2. The ESC queries extended identity (`0x34316` = `01 0C 00`). Battery replies immediately (~`2 ms` spacing):

| Header | Dir | DLC | Context | Payload Example (Real Trace) | Meaning |
| :---: | :---: | :---: | :---: | :--- | :--- |
| **`0x34316`** | ESC→BTY | `3` | Event | `01 0C 00` | ESC requests extended battery identity. |
| **`0x25415`** | BTY→ESC | `8` | Event (1st) | `00 00 49 54 E3 12 57 8D` | `00 00` + 6-byte battery serial (`D2..D7`). |
| **`0x05415`** | BTY→ESC | `8` | Event (2nd) | `01 41 02 05 01 00 A2 0F` | HW suffix `01 41` + FW `v2.5.1.0` (`02 05 01 00`) + XRB code `A2 0F`. |
| **`0x15415`** | BTY→ESC | `3` | Event (3rd) | `00 00 02` | Release / completion frame (`D2 = 0x02`). |
| **`0x34316`** | ESC→BTY | `3` | Event | `02 06 00` | **ESC Registration Accepted** (stop `25 ms` boot burst). |

---

### B. Periodic Telemetry & Limits (Operating)

| Header | Dir | DLC | Period | Payload Layout & Example | Status |
| :---: | :---: | :---: | :---: | :--- | :---: |
| **`0x33448`** | BTY→ESC | `8` | **`20 ms`** | `[D3:0]` = `uint32_t` LE max discharge current (`mA`)<br>`[D7:4]` = `uint32_t` LE max regen current (`mA`)<br>*Ex:* `B8 88 00 00 F4 1B 00 00` → `35,000 mA` / `7,156 mA` | **Verified** |
| **`0x23417`** | BTY→ESC | `8` | **`20 ms`** | `D0 = 0x02`<br>`[D4:1]` = `uint32_t` LE max discharge power (`mW`)<br>`[D7:5]` = low 24 bits of `uint32_t` LE max regen power (`mW`)<br>*Ex:* `02 70 99 14 00 74 AF 05` → `1,350,000 mW` / `372,596 mW` | **Verified** |
| **`0x13417`** | BTY→ESC | `1` | **`20 ms`** | `D0` = MSB (byte 3) of max regen power (`mW`, typically `0x00`). Sent immediately after `0x23417`. | **Verified** |
| **`0x33445`** | BTY→ESC | `8` | **`20 ms`** | `[D1:0]` = `uint16_t` LE lowest cell (`mV`)<br>`[D3:2]` = `uint16_t` LE highest cell (`mV`)<br>`[D7:4]` = `uint32_t` LE total pack voltage (`mV`)<br>*Ex:* `00 00 00 00 31 C7 00 00` → `50,993 mV` | **Verified** |
| **`0x3344A`** | BTY→ESC | `8` | **`100 ms`** | `D0` = charger state (`0x00` normal, `0x01` charger connected*)<br>`[D3:2]` = `int16_t` LE state/idle countdown timer (`ms`)<br>`D4` = power/shutdown reason (`0x00` ON, `0x02` ESC shutdown, `0x03` charger disc., `0x05` button held)<br>`D6` = timestamp `ms` LSB | **Verified** *(D0=0x01 unverified)* |
| **`0x33442`** | BTY→ESC | `8` | **`250 ms`** | `00 00 A2 0F 00 00 00 00` — XRB keep-alive ping. | **Verified** |
| **`0x33447`** | BTY→ESC | `8` | **`250 ms`** | `[D3:0]` = `int32_t` LE 10 s avg current (`mA`)<br>`[D7:4]` = `int32_t` LE instantaneous current (`mA`)<br>*(negative = discharging, positive = charging)* | **Verified** |
| **`0x33449`** | BTY→ESC | `8` | **`250 ms`** | `[D1:0]` = `uint16_t` LE remaining cap (`mAh`/scaled)<br>`[D3:2]` = `uint16_t` LE full cap (`0x0FA2` = `4002` or learned `3642`)<br>`D4` = SoC `%` (`0..100`)<br>`D6` = state (`0x05` normal, `0x03` was charging*, `0x06` error*) | **Verified** *(D6=0x03 unverified)* |
| **`0x3344E`** | BTY→ESC | `8` | **`1000 ms`** | RTC timestamp: `D0`=sec, `D1`=min, `D2`=hr, `D3`=day, `D4`=DoW, `D5`=month, `D6`=year-2000, `D7`=0x00. | **Verified** |
| **`0x33446`** | BTY→ESC | `8` | **`2000 ms`** | 4× `int16_t` LE NTC temperatures in `0.01 °C` (`[D1:0]`, `[D3:2]` = min; `[D5:4]`, `[D7:6]` = max). | **Verified** |

---

### C. Events, Modes & Commands (`ESC ↔ BTY`)

| Header | Dir | DLC | Context | Payload & Interpretation | Status |
| :---: | :---: | :---: | :---: | :--- | :---: |
| **`0x34344`** | ESC→BTY | `8` | Boot | ESC version `v[D2].[D1].[D0]` (e.g. `02 03 03` = `v2.3.3`) + 5-byte board serial (`D7..D3`). | **Verified** |
| **`0x3434B`** | ESC→BTY | `8` | `100 ms` | `D0 = 0x00`: ESC keep-alive ping.<br>`D0 = 0x02`: **Remote power-off command** (ESC requests battery shutdown). | **Verified (RX)** *(actuation planned in `SORA 0.3`)* |
| **`0x3B31A`** | ESC→BTY | `3` | Event | `00 [Mode] 04` — ESC ride/pairing mode (`0x00` Beginner .. `0x04` Hyper, `0x15` Pairing active, `0x16` Pairing exited). | **Verified** |
| **`0x3B41A`** | BTY→ESC | `3` | Event | `00 [Event] 04` — Battery button & charge events:<br>• `0x0D` = **5 clicks** (triggers ESC remote pairing mode — **Verified!**)<br>• `0x05` = **Charging active** *(from `BoostedBreak`, to be tested on `SORA 0.3`)*<br>• `0x06` = Shutting down, `0x07` = Button pressed, `0x09..0x0C` = 1..4 clicks, `0x0E..0x14` = hold durations. | **Partially verified** (`0x0D` verified; `0x05` pending) |

---

## 4. Open / Pending Verification Items (Targeted for `SORA 0.3`)

- **CAN Charging Indication (`BlastOff` / ESC motor inhibit while charging):** `BoostedBreak` documents three charging-related fields (`0x3344A D0 = 0x01`, `0x3B41A = 00 05 04`, and `0x33449 D6 = 0x03`). Because `SORA 0.2 + JBD` had no dedicated hardware charger-sense line, these flags have **not yet been validated live** against `ESC v2.3.3` + BlastOff. On `SORA 0.3`, `/CHG_DETECT` (`GPIO1`) provides a clean hardware signal to test and verify these frames safely.
- **OEM Ship-Mode & Auto-Shutdown Timings** *(from [`lle/boostedBattery`](https://github.com/lle/boostedBattery) UART debug logs of stock `Pacman v2.1.7`)*:
  - Button hold thresholds: `200 ms` (wake/turn on), `500 ms` (short), `1000 ms` (med), `2000 ms` (long hold → shutdown + AFE Ship Mode).
  - Auto-shutdown timeout without ESC (`MDI_SHUTDOWN_EXPIRED`): `60 s` → AFE Ship Mode.
  - Stock XR full-charge stop voltage: `51.4–51.6 V` (`~3.97 V/cell`, leaving regen headroom).
