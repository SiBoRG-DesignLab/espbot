# ESP32-S3 Firmware (`esp32/`)

This folder contains the Arduino / ESP32-S3 Bluetooth Low Energy (BLE) firmware for the **2-wheel differential-drive (diwheel)** robot and its handheld remote control.

> **Before uploading:** Complete the [Arduino IDE ESP32-S3 Setup Guide](../docs/arduino_ide_setup.md) (`esp32` core **3.x** by Espressif + `NimBLE-Arduino` **2.x** by h2zero).

---

## Sketches in This Folder

| Sketch | Target Board | Purpose |
| :--- | :--- | :--- |
| [`DiwheelTX/DiwheelTX.ino`](DiwheelTX/DiwheelTX.ino) | Remote Control (TX) | Reads the analog thumbstick (`X`, `Y`, `SEL`), two action buttons (`B1`, `B2`), and TX battery voltage; transmits 50 Hz BLE control packets and displays TX + Robot status on two LEDs. |
| [`DiwheelRX/DiwheelRX.ino`](DiwheelRX/DiwheelRX.ino) | Robot (RX) | Receives BLE control packets; runs arcade-drive mixing on the `DRV8833` dual motor driver, controls `Servo 1` (`GPIO41`) and `Servo 2` (`GPIO40`), monitors the 2S Li-ion battery with low-voltage cutoff, and sends telemetry back to TX. |

---

## 1. Set Your Assigned `CHANNEL` (Prevent BLE Crosstalk)

Each Remote Control and Robot pair **must share the same unique `CHANNEL` number (`1`–`99`)** so transmitters never connect to another robot:

1. In [`DiwheelTX/DiwheelTX.ino`](DiwheelTX/DiwheelTX.ino) (**line 44**), set:
   ```cpp
   #define CHANNEL 1   // Change 1 to your assigned channel number
   ```
2. In [`DiwheelRX/DiwheelRX.ino`](DiwheelRX/DiwheelRX.ino) (**line 44**), set the **exact same number**:
   ```cpp
   #define CHANNEL 1   // Must match DiwheelTX.ino
   ```

*(Use the unique channel number assigned to you in class. At startup, the TX amber LED and the RX onboard RGB LED blink out your `CHANNEL` count to confirm.)*

---

## 2. Tuning Servo Travel & Target Angles

In [`DiwheelRX/DiwheelRX.ino`](DiwheelRX/DiwheelRX.ino) (**lines 100–112**), configure the pulse ranges (`SERVO1`, `SERVO2`) and target positions (`SERVO1_POS_A`, `SERVO1_POS_B`, `SERVO2_POS_A`, `SERVO2_POS_B`) in degrees to match your specific servos and linkage geometry without stalling against mechanical hard stops:

- **`Button 1`** toggles `Servo 1` (`GPIO41` — Gripper) between `SERVO1_POS_A` and `SERVO1_POS_B`.
- **`Button 2`** toggles `Servo 2` (`GPIO40` — Secondary Mechanism) between `SERVO2_POS_A` and `SERVO2_POS_B`.

---

## 3. Controls & Status LED Reference

### Controls
- **Thumbstick Up / Down (`Y`):** Drive forward / reverse *(keep centered during power-on for auto-calibration)*
- **Thumbstick Left / Right (`X`):** Turn left / right (arcade drive)
- **Thumbstick Press (`SEL`):** Toggle **Slow Mode** (50% max speed for precision cube handling)
- **Button 1:** Toggle Gripper (`Servo 1`) open / closed
- **Button 2:** Toggle Secondary Mechanism (`Servo 2`) between position A and B

### Remote Control (TX) LEDs
| LED | Pattern | Meaning |
| :--- | :--- | :--- |
| **Amber (`GPIO6`)** | Blinks `N` times at boot | Indicates `CHANNEL N` |
| **Amber (`GPIO6`)** | Solid ON | TX powered and 9V battery healthy (≥ 7.0V) |
| **Amber (`GPIO6`)** | Slow / Fast blink | TX battery low (< 7.0V) / at cutoff (< 6.2V) |
| **Red (`GPIO7`)** | OFF | Not connected to robot |
| **Red (`GPIO7`)** | Solid ON | Connected to robot, robot 2S battery healthy (≥ 6.8V) |
| **Red (`GPIO7`)** | Double blink | Connected to robot, **Slow Mode** active |
| **Red (`GPIO7`)** | Slow / Fast blink | Robot 2S battery low (< 6.8V) / cutoff latched (< 6.4V) |

### Robot (RX) Onboard RGB LED
| Color / Pattern | Meaning |
| :--- | :--- |
| **White blinks at boot** | Indicates `CHANNEL N` |
| **Blinking Blue** | Advertising over BLE, waiting for TX |
| **Solid Green** | Connected to TX and receiving packets |
| **Solid Yellow** | DRV8833 motor driver fault (`FLT` asserted) |
| **Solid Red** | Battery low-voltage cutoff latched (< 6.4V for 2 s — recharge battery and power-cycle) |

---

## 4. Video Walkthroughs for Code Subsystems (`@slatorium`)

The [ESP32-S3 Wokwi Playlist (`@slatorium`)](https://www.youtube.com/playlist?list=PLfHM7HLzjmbs) walks through the exact code building blocks combined inside [`DiwheelTX.ino`](DiwheelTX/DiwheelTX.ino) and [`DiwheelRX.ino`](DiwheelRX/DiwheelRX.ino):

- **Battery Voltage Divider (`GPIO1`) & Status LEDs:**
  - [Part 7: Custom Chips / Power](https://www.youtube.com/watch?v=1wJclMyw0wU) · [Part 8: Calibrated Battery Voltage Reading](https://www.youtube.com/watch?v=E5ph6euo2lY) · [Part 9: Non-Blocking Timing](https://www.youtube.com/watch?v=lF5N88PKvrc) · [Part 10: Battery Indicator](https://www.youtube.com/watch?v=EbQLoPYmMtY)
- **Buttons (`INPUT_PULLUP`), Debouncing & Servo Toggle (`Servo 1` & `Servo 2`):**
  - [Part 11: Button/Servo Setup](https://www.youtube.com/watch?v=fUsjtoQFhvY) · [Part 12: Reading the Button](https://www.youtube.com/watch?v=55nNlUUTgyg) · [Part 13: Writing to the Servo](https://www.youtube.com/watch?v=DqyZW5ha_0E) · [Part 14: Driving Servos with Button Presses](https://www.youtube.com/watch?v=BLgp2WQtUU4) · [Part 15: Debouncing](https://www.youtube.com/watch?v=G_nQ-2u-vho)
- **Thumbstick Auto-Calibration, Motor Control & Arcade Steering Mix:**
  - [Part 16: Thumbstick / Motor Setup](https://www.youtube.com/watch?v=YgfdRZ8aBRQ) · [Part 17: Thumbstick Calibration](https://www.youtube.com/watch?v=ibp_dQX29Ws) · [Part 18: Motor Control](https://www.youtube.com/watch?v=RyTuyeSZEnE) · [Part 19: Steering](https://www.youtube.com/watch?v=Ez8A-1FjDRc)

---

## Related Links

- [Main Final Project Guide (Parts Lists & Schematics)](../README.md)
- [Arduino IDE ESP32-S3 Setup Guide](../docs/arduino_ide_setup.md)
- [Soldering & Wiring Prep Checklist](../docs/soldering_checklist.md)
- [Video Tutorials by Project Step](../docs/video_tutorials.md)
