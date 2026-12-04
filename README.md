# ID 312 Final Project Guide — ESP32-S3 Robot & Remote Control

Design, fabricate, wire, and program a custom **handheld BLE Remote Control (TX)** and **2-wheel differential-drive Antweight Robot (RX)** to compete in two head-to-head challenges (**Block Challenge** and **Hockey Challenge**) at the final review.

> **Important:** This is an **all-new individual robot** — not a continuation of Projects 1 & 2. You may help classmates debug and brainstorm, but each student builds their own Remote Control and Robot.

---

## Quick Navigation

1. [Remote Control (TX) — Parts List](#remote-control--parts-list)
2. [Remote Control (TX) — Schematic](#remote-control--schematic)
3. [Remote Control (TX) — Code Files](#remote-control--code-files)
4. [Robot (RX) — Parts List](#robot--parts-list)
5. [Robot (RX) — Schematic](#robot--schematic)
6. [Robot (RX) — Code Files](#robot--code-files)
7. [Design Requirements & Competition Rules](#design-requirements--competition-rules)
8. [Video Tutorials (`@slatorium`) & Additional Guides](#video-tutorials--additional-guides)

---

## Remote Control — Parts List

Everything needed to build the single-stick handheld BLE transmitter (`TX`):

- **(x1) ESP32-S3-DevKitC-1-N16R8 (USB-C, Unsoldered)** — [Amazon (3-pack)](https://www.amazon.com/dp/B0CGYXJB6Y) *(one 3-pack covers your Remote Control, Robot, and a spare board)*
- **(x1) 9V Alkaline Battery** — [Amazon](https://www.amazon.com/dp/B00MH4QM1S) *(**LiPo batteries are strictly forbidden**)*
- **(x1) 9V Battery Snap Connector** — [Amazon](https://www.amazon.com/dp/B0CR8RKQ5Q)
- **(x1) 3.3V Buck Converter Breakout (MPM3610)** — [Adafruit #4683](https://www.adafruit.com/product/4683)
- **(x1) SPST Power Switch** — [Amazon (MTS-101 Toggle)](https://www.amazon.com/dp/B0799LBFNY) *(or [Illuminated Pushbutton Switch, Adafruit #915](https://www.adafruit.com/product/915))*
- **(x1) 2-Axis Analog Thumbstick with Push-Button (Unsoldered)** — [Adafruit #512](https://www.adafruit.com/product/512) *(or [Pre-soldered Thumbstick](https://www.amazon.com/dp/B0CPFDKWZF))*
- **(x2) SPST Momentary Pushbuttons** (`Button 1` = Servo 1 / Gripper, `Button 2` = Servo 2 / Secondary Mechanism) — [Amazon](https://www.amazon.com/dp/B07YDHP3HS)
- **(x1) Amber (or Green) 5mm LED** (`GPIO6` — TX power / TX battery status) — [Adafruit #298](https://www.adafruit.com/product/298)
- **(x1) Red 5mm LED** (`GPIO7` — Robot BLE link / Robot battery / slow-mode status) — [Adafruit #298](https://www.adafruit.com/product/298)
- **(x2) 470 Ω Resistors** (LED current-limiting, one per LED)
- **(x1) 100 kΩ Resistor** + **(x1) 33 kΩ Resistor** (`VBAT` → `GPIO1` → `GND` battery voltage divider)
- **Wiring & Hardware:** Terminal blocks ([Adafruit #874](https://www.adafruit.com/product/874)), [22 AWG solid-core hookup wire](https://www.adafruit.com/product/1311), heat shrink tubing, M3 fasteners, and a [USB-C data cable](https://www.adafruit.com/product/4474) for programming.

---

## Remote Control — Schematic

![Remote Control (Transmitter) Wiring Schematic](assets/schematics/remote_control_schematic.png)

### Remote Control GPIO Pin Summary
| Component | Signal | ESP32-S3 Pin | Notes |
| :--- | :--- | :---: | :--- |
| **MPM3610 3.3V Buck** | `OUT` (3.3V) | `3V3` | Powers ESP32-S3 and Thumbstick `VCC` |
| **Thumbstick** | `Xout` / `Yout` / `SEL` | `GPIO10` / `GPIO9` / `GPIO46` | Keep stick centered at power-on; press stick for Slow Mode |
| **Button 1** | Momentary to `GND` | `GPIO16` | Toggles Robot `Servo 1` (Gripper) |
| **Button 2** | Momentary to `GND` | `GPIO17` | Toggles Robot `Servo 2` (Secondary Mechanism) |
| **TX Status LED (Amber)** | `GPIO` → `470 Ω` → LED → `GND` | `GPIO6` | Blinks `CHANNEL` at boot; solid = TX battery OK |
| **Robot Link LED (Red)** | `GPIO` → `470 Ω` → LED → `GND` | `GPIO7` | Solid = linked & robot battery OK; double-blink = Slow Mode |
| **Battery Sense Divider** | `100 kΩ` (`VBAT`) / `33 kΩ` (`GND`) | `GPIO1` | Monitors switched 9V battery voltage |

---

## Remote Control — Code Files

- **Transmitter Sketch:** [`esp32/DiwheelTX/DiwheelTX.ino`](esp32/DiwheelTX/DiwheelTX.ino)
- **Firmware Configuration & Channel Assignment:** [`esp32/README.md`](esp32/README.md) *(set `#define CHANNEL` on line 44 to match your robot)*
- **IDE & Library Setup:** [Arduino IDE ESP32-S3 Setup Guide](docs/arduino_ide_setup.md)
- **Related `@slatorium` Video Walkthroughs:**
  - Battery sense & status LEDs: [Calibrated Battery Voltage Reading](https://www.youtube.com/watch?v=E5ph6euo2lY) · [Non-Blocking Timing](https://www.youtube.com/watch?v=lF5N88PKvrc) · [Battery Indicator](https://www.youtube.com/watch?v=EbQLoPYmMtY)
  - Buttons (`INPUT_PULLUP`) & debouncing: [Using `INPUT_PULLUP`](https://www.youtube.com/watch?v=0wU0SDxTQHk) · [Reading the Button](https://www.youtube.com/watch?v=55nNlUUTgyg) · [Debouncing](https://www.youtube.com/watch?v=G_nQ-2u-vho)
  - Thumbstick center calibration: [Thumbstick / Motor Setup](https://www.youtube.com/watch?v=YgfdRZ8aBRQ) · [Thumbstick Calibration](https://www.youtube.com/watch?v=ibp_dQX29Ws)

---

## Robot — Parts List

Everything needed to build the 2-wheel differential-drive robot (`RX`) with a 1" cube gripper (`Servo 1`) and a secondary servo mechanism (`Servo 2`):

- **(x1) ESP32-S3-DevKitC-1-N16R8 (USB-C, Unsoldered)** — [Amazon (3-pack)](https://www.amazon.com/dp/B0CGYXJB6Y)
- **(x1) 7.4V 2S Li-ion Battery Pack (JST, 2000mAh) with Charger** — [Amazon](https://www.amazon.com/dp/B0CJNNMST2) *(**LiPo batteries are strictly forbidden**)*
- **(x1) SPST Power Switch (rated ≥ 5A DC)** — [Amazon (MTS-101 Toggle)](https://www.amazon.com/dp/B0799LBFNY) *(or [Adafruit #915](https://www.adafruit.com/product/915))*
- **(x1) 3.3V Buck Converter Breakout (MPM3610)** — [Adafruit #4683](https://www.adafruit.com/product/4683) *(powers ESP32 `3V3`; leave ESP32 `5V` pin open)*
- **(x1) 5V 3A UBEC Buck Converter** — [Adafruit #1385](https://www.adafruit.com/product/1385) *(powers both 5V servos)*
- **(x1) DRV8833 Dual Motor Driver Breakout** — [Adafruit #3297](https://www.adafruit.com/product/3297) *(drives both Left and Right DC motors — no upgrade driver needed)*
- **(x2) 6V DC Gearmotors — TT Motor (1:90 All-Metal Gearbox)** — [Adafruit #3802](https://www.adafruit.com/product/3802) *(or compact N20 substitute: `(x2)` [FingerTech 50:1 6V N20](https://itgresa.com/product/fingertech-n20-mini-spark-gearmotor/) or [Pololu #998 50:1 6V N20](https://www.pololu.com/product/998))*
- **(x2) Hobby Servos (5V power, must accept 3.3V PWM signal)** — Student-selected (`Servo 1` = Gripper on `GPIO41`, `Servo 2` = Lifter/Flipper/Secondary Mechanism on `GPIO40`)
- **(x1) Green 5mm LED** + **(x1) 470 Ω Resistor** (Power-on indicator from `3.3V` to `GND`) — [Adafruit #298](https://www.adafruit.com/product/298)
- **(x1) 100 kΩ Resistor** + **(x1) 33 kΩ Resistor** (`VBAT` → `GPIO1` → `GND` battery voltage divider)
- **(x1) 470 µF Electrolytic Capacitor** (across `DRV8833` `VM` and `GND`)
- **(x1) 1000 µF Electrolytic Capacitor** (across 5V UBEC output and `GND`)
- **Wheels, Tires & Hardware:** Custom-fabricated wheels with sourced rubber tires (e.g., [Square-Profile O-Rings, McMaster #4061T24](https://www.mcmaster.com/4061T24/)), M3 screws/nuts/locknuts/bearings, terminal blocks ([Adafruit #874](https://www.adafruit.com/product/874)), and [22 AWG solid-core hookup wire](https://www.adafruit.com/product/1311).

*(See [Consolidated Final Project BOM](docs/bom.md) for pack sizes, shared class lab stock, fasteners, and tools.)*

---

## Robot — Schematic

![Robot (Receiver) Wiring Schematic](assets/schematics/robot_schematic.png)

### Robot GPIO Pin Summary
| Component | Signal | ESP32-S3 Pin | Notes |
| :--- | :--- | :---: | :--- |
| **MPM3610 3.3V Buck** | `OUT 3.3V` | `3V3` | Leave ESP32 `5V` pin unconnected |
| **DRV8833 Left Motor** | `AIN1` (PWM) / `AIN2` (DIR) | `GPIO4` / `GPIO5` | Drives Left wheel (`AOUT1` / `AOUT2`) |
| **DRV8833 Right Motor** | `BIN1` (PWM) / `BIN2` (DIR) | `GPIO6` / `GPIO7` | Drives Right wheel (`BOUT1` / `BOUT2`) |
| **DRV8833 Sleep / Fault** | `SLP` / `FLT` | `GPIO9` / `GPIO10` | Disables motors until BLE link is active |
| **Servo 1 (Gripper)** | `SIG` (3.3V PWM) | `GPIO41` | Powered from 5V 3A UBEC |
| **Servo 2 (Mechanism)** | `SIG` (3.3V PWM) | `GPIO40` | Powered from 5V 3A UBEC |
| **Battery Sense Divider** | `100 kΩ` (`VBAT`) / `33 kΩ` (`GND`) | `GPIO1` | Cuts motors if 2S Li-ion drops below 6.4V for 2 s |

---

## Robot — Code Files

- **Robot Receiver Sketch:** [`esp32/DiwheelRX/DiwheelRX.ino`](esp32/DiwheelRX/DiwheelRX.ino)
- **Firmware Configuration & Servo Tuning:** [`esp32/README.md`](esp32/README.md) *(set `#define CHANNEL` on line 44 to match your transmitter)*
- **IDE & Library Setup:** [Arduino IDE ESP32-S3 Setup Guide](docs/arduino_ide_setup.md)
- **Related `@slatorium` Video Walkthroughs:**
  - Servo control with buttons: [Button/Servo Setup](https://www.youtube.com/watch?v=fUsjtoQFhvY) · [Writing to the Servo](https://www.youtube.com/watch?v=DqyZW5ha_0E) · [Driving Servos with Button Presses](https://www.youtube.com/watch?v=BLgp2WQtUU4)
  - Motor control & arcade steering: [Motor Control](https://www.youtube.com/watch?v=RyTuyeSZEnE) · [Steering](https://www.youtube.com/watch?v=Ez8A-1FjDRc)
  - Full ESP32-S3 simulation series: [Wokwi ESP32-S3 Playlist](https://www.youtube.com/playlist?list=PLfHM7HLzjmbs)

---

## Design Requirements & Competition Rules

### Robot (RX) Requirements
- **Weight Class:** US Antweight — **1 lb (454 g) maximum** with a reasonable footprint.
- **Fabrication:** Chassis and body must be **3D printed, laser cut, or CNC milled**.
- **Wheels & Tires:** Wheels must be **custom fabricated**; source your own rubber tires (e.g., square-profile O-rings).
- **Generative Design:** At least **one part** must be created using generative design.
- **Actuators:**
  - Must include a **gripper** (`Servo 1`) to manipulate 1" cubes.
  - Must include a **secondary servo** (`Servo 2`) for an additional mechanism (e.g., lifter, flipper, or arm). Verify that your servos accept a **3.3V** PWM control signal and have sufficient torque for your mechanism.
- **Power & Safety:**
  - Dedicated **power switch** + **LED power indicator** required.
  - **Solder all electronics** for reliability during physical contact.
  - **Forbidden:** LiPo batteries, entanglement devices, combustion, or any released liquids.
- **CAD & Fabrication Video Walkthroughs (`@slatorium`):** [Design Your Robot! (Fusion 360 Playlist)](https://www.youtube.com/playlist?list=PLWT9LHHJAjIU)
  - [Modeling a TT Motor](https://www.youtube.com/watch?v=H3pY4fVLmEI) · [Parameters & Configurations](https://www.youtube.com/watch?v=50_93J8F49c) · [Hybrid Chassis Layout](https://www.youtube.com/watch?v=rt5GrpDfnx4) · [Refining the Frame](https://www.youtube.com/watch?v=ENkbwum_Xhk) · [Preparing a Laser-Cut Deck](https://www.youtube.com/watch?v=TmNjCdxLeU0) · [Press-Fit Wheel Design](https://www.youtube.com/watch?v=MR19qjgQtwI) · [Adding the Rear Skid](https://www.youtube.com/watch?v=33ZFYwPvOcU) · [Revolute Joint Assemblies](https://www.youtube.com/watch?v=4Y7S5qI3E8Q)

### Remote Control (TX) Requirements
- **Ergonomics & Pairing:** Design for human factors — a user should immediately recognize that your controller and robot belong together as a matched pair.
- **Fabrication:** Enclosure must be **3D printed, laser cut, or CNC milled**.
- **Controls & Power:** Thumbstick controls locomotion; two buttons control the servos; dedicated **power switch** + **LED indicator** required; solder all connections.

### Competition 1: Block Challenge
- **Field:** 4' × 8' floor arena marked with gaffer's tape, with four 12" × 12" colored corner goal zones (Red, Blue, Green, Yellow).
- **Objective:** Two to four robots compete simultaneously in **3-minute heats** to gather matching [1" × 1" colored cubes](https://www.ebay.com/itm/227153230997) scattered across the field into their assigned corner goal zone.
- **Rules:** Physical interaction and defensive play on the open field are encouraged (last robot standing wins by default), though stealing or removing blocks already inside an opponent's goal zone violates the spirit of the game. Moving all of your color's blocks into your zone ends the heat immediately.

### Competition 2: Hockey Challenge
- **Field:** 4' × 8' walled rink divided into 4' × 4' halves with goals at each end.
- **Objective:** Maneuver the puck into your goal while defending against your opponent over a **2-minute match**. Most goals (or last robot standing) wins.

---

## Video Tutorials & Additional Guides

- [Video Tutorials by Project Step (`@slatorium`)](docs/video_tutorials.md)
- [Arduino IDE & ESP32-S3 Setup Guide](docs/arduino_ide_setup.md)
- [Electronics Prep & Soldering Checklist](docs/soldering_checklist.md)
- [Consolidated Final Project BOM & Shared Supplies](docs/bom.md)
- [Antweight Precedents & Design Inspiration](docs/precedents.md)
- [ESP32 Firmware Guide (`esp32/`)](esp32/README.md)
- **Digital Twin Add-On:** [Isaac Sim Digital Twin & USB Receiver Add-On (`isaacsim/`)](isaacsim/)
