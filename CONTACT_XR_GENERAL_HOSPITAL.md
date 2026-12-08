# Messaggio pronto per XR General Hospital / Boosted Legacy Discord

*(Sostituisci `[LINK_ALLA_TUA_REPO_GITHUB]` con l'URL della tua repository dopo averla caricata su GitHub!)*

---

**Subject / Title**: Open-Source Boosted XR Battery CAN Emulator + Custom Drop-in PCB (ESP32-S3 + JBD BMS) — Seeking a 10s XRB v2.5.1 CAN Trace!

Hi everyone / Hi David & XR General Hospital team,

I'm working on a fully open-source drop-in replacement electronics board (**BOOSTED - SORA 0.2**) to revive dead Boosted XR packs using a standard **13S2P pack + JBD Smart BMS (`SP14S004`) + Seeed XIAO ESP32-S3 + SN65HVD230 CAN transceiver**, with full 3× PC817 galvanic isolation and zero-drain standby.

All hardware files (EasyEDA PCB JSON, schematics, BOM, bench test procedure) and ESP32-S3 firmware are publicly available here under MIT license:
👉 **https://github.com/marcobruzzonesorasio/Boosted-SORA-XRB-Emulator**

### Where we are right now:
- Our custom PCB is fabricated, assembled, and installed in a **Boosted Mini X (ESC v2.3.3)**.
- JBD BMS UART telemetry and 250 kbps 29-bit CAN bus are working cleanly with **0 CAN errors / 0 EMI** even under load.
- The ESC accepts our XRB registration (`0x34316 -> 02 06 00`), pairs with the remote, updates the remote's 5 battery LEDs from our `0x33449` SoC, arms the motors on trigger pull, and spins both wheels smoothly.
- **The one remaining blocker**: after ~0.5s of gentle throttle, the ESC cuts motor power and triggers rapid remote beeps (no CAN error frames, no TWAI bus errors). Checking via **BlastOff / Ride BLE**, the ESC is still reporting **`Battery Type: Standard Range`** and **`Battery FW: v.2.228.0.0`** (while `Battery S/N` updates live from our `0x33441`!).

Because we built our XRB frames solely from the `BoostedBreak` / `BeamBREak` tables without having a working physical XRB pack here in Italy, we're clearly missing one or two exact XRB identity/runtime frames (e.g. `0x33440`, `0x33441` bytes 4–7, `0x33443`, `0x33446`, or `0x33448`).

### How you could help us cross the finish line:
If anyone has a working **XRB (`v2.5.1` or `v2.1.7`)** and a CAN sniffer (PCAN-USB / CANable / SavvyCAN), a **10–15 second raw CAN trace (`.trc` / `.csv` / `candump`)** from boot through 2–3 seconds of gentle wheel spin would let us nail the exact XRB frames and release a 100% working open-source XRB emulator for the whole community!

Thanks a ton for all the work you've done keeping Boosted Boards alive!

Best regards,
**Marco Bruzzone Sorasio**
