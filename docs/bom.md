# Consolidated Final Project Bill of Materials (BOM)

This page consolidates **only the components, hardware, and tools needed for the ID 312 Final Project** (a 2-wheel differential-drive ESP32-S3 robot + handheld ESP32-S3 BLE remote control).

For separate per-subsystem checklists, see the [Main Final Project Guide](../README.md):
- [Remote Control — Parts List](../README.md#remote-control--parts-list)
- [Robot — Parts List](../README.md#robot--parts-list)

> **Battery Safety Rule:** **LiPo batteries are strictly forbidden.** Use the specified **7.4V 2S Li-ion pack** on the robot and a **9V alkaline battery** on the remote control.

---

## 1. Core Electronics & Actuation (Per Student — TX + RX Combined)

| Item | Subsystem | Qty Needed | Approx. Unit / Pack Price | Vendor Link | Notes |
| :--- | :--- | :---: | :---: | :--- | :--- |
| **ESP32-S3-DevKitC-1-N16R8 (USB-C, Unsoldered, 3-Pack)** | TX + RX (+ spare) | 1 pack (uses 2 boards) | \$18.99 | [Amazon](https://www.amazon.com/dp/B0CGYXJB6Y) | Unsoldered pads for direct wire soldering. ([Pre-soldered 3-pack](https://www.amazon.com/dp/B0FPLSL9Z5) also works for breadboard testing.) |
| **3.3V Buck Converter (MPM3610)** | TX (x1) + RX (x1) | 2 | \$5.95 ea | [Adafruit #4683](https://www.adafruit.com/product/4683) | Powers `3V3` rail on both ESP32-S3 boards. |
| **5V 3A UBEC Buck Converter** | RX | 1 | ~\$9.95 | [Adafruit #1385](https://www.adafruit.com/product/1385) | Powers both 5V hobby servos on the robot. |
| **7.4V 2S Li-ion Battery (JST, 2-Pack) + Charger** | RX | 1 kit | \$25.00 | [Amazon](https://www.amazon.com/dp/B0CJNNMST2) | Robot main battery (**no LiPo allowed**). |
| **9V Alkaline Battery** | TX | 1–2 | \$3.00 | [Amazon](https://www.amazon.com/dp/B00MH4QM1S) | Remote control power. |
| **9V Battery Snap Connector** | TX | 1 | \$1.50 | [Amazon](https://www.amazon.com/dp/B0CR8RKQ5Q) | Pairs with 9V battery on TX. |
| **DRV8833 Dual Motor Driver Breakout** | RX | 1 | \$6.00 | [Adafruit #3297](https://www.adafruit.com/product/3297) | Drives both Left & Right DC drive motors. |
| **6V TT Gearmotor (1:90 All-Metal Gearbox)** | RX | 2 | \$6.00 ea | [Adafruit #3802](https://www.adafruit.com/product/3802) | Standard Left & Right drive motors. *(See compact N20 alternatives below.)* |
| **2-Axis Analog Thumbstick (Unsoldered)** | TX | 1 | \$5.95 | [Adafruit #512](https://www.adafruit.com/product/512) | Single stick controls arcade drive + slow-mode click. ([Pre-soldered 5-pack](https://www.amazon.com/dp/B0CPFDKWZF) also available.) |
| **Hobby Servos (3.3V PWM signal compatible)** | RX | 2 | Varies | Student-selected | `Servo 1` (Gripper) + `Servo 2` (Secondary Mechanism). Must accept a **3.3V** PWM control signal and run on **5V** power. |
| **USB-C Data Cable** | TX / RX | 1–2 | \$5.00 ea | [Adafruit #4474](https://www.adafruit.com/product/4474) | Must be a **data** cable, not charge-only. |
| **22 AWG Solid-Core Hookup Wire Spool Set** | TX + RX | 1 | \$16.00 | [Adafruit #1311](https://www.adafruit.com/product/1311) | For soldered point-to-point harnesses. |
| **Terminal Block Connectors (3-Pack)** | TX + RX | 1 pack | \$5.00 | [Adafruit #874](https://www.adafruit.com/product/874) | Power/ground distribution. |

### Optional Compact Drive Motor Substitutes (Drop-in Replacement for TT Motors)
If your robot chassis requires a smaller motor footprint than the standard TT gearmotors, you may substitute **two** 6V N20 gearmotors on the **same single DRV8833 driver**:
- **Budget N20:** `(x2)` [FingerTech 50:1 6V N20 Mini Spark Gearmotor](https://itgresa.com/product/fingertech-n20-mini-spark-gearmotor/) (\$11.50 ea)
- **Premium N20:** `(x2)` [Pololu 50:1 Micro Metal Gearmotor HP 6V (#998)](https://www.pololu.com/product/998) (\$24.00 ea)

---

## 2. Switches, Passives & Shared Class Electronics

Many passive components and switches come in multi-packs shared across the class lab stock:

| Component | Qty Used Per Student (TX + RX) | Pack Source | Purpose |
| :--- | :---: | :--- | :--- |
| **SPST Toggle Switch** | 2 (1 TX, 1 RX) | [Amazon (10 pcs)](https://www.amazon.com/dp/B0799LBFNY) *(or [Adafruit #915 LED Switch](https://www.adafruit.com/product/915))* | Master power switches (ensure RX switch is rated ≥ 5A DC). |
| **SPST Momentary Pushbutton** | 2 (TX) | [Amazon (16 pcs)](https://www.amazon.com/dp/B07YDHP3HS) | TX `Button 1` (`GPIO16`) and `Button 2` (`GPIO17`). |
| **5mm LEDs (Green / Amber / Red)** | 3 (2 TX, 1 RX) | [Adafruit #298 (25 pcs)](https://www.adafruit.com/product/298) | RX power LED (Green), TX status LED (Amber), TX link LED (Red). |
| **470 Ω Resistors** | 3 (2 TX, 1 RX) | Class stock / resistor kit | Current-limiting for the three LEDs (`x2` on TX, `x1` on RX). |
| **100 kΩ Resistors** | 2 (1 TX, 1 RX) | Class stock | Upper leg of `VBAT` → `GPIO1` battery sense divider. |
| **33 kΩ Resistors** | 2 (1 TX, 1 RX) | Class stock | Lower leg (`GPIO1` → `GND`) of battery sense divider. |
| **1000 µF Electrolytic Capacitor** | 1 (RX) | Class stock | Bulk decoupling across 5V UBEC output (`Servo V+` to `GND`). |
| **470 µF Electrolytic Capacitor** | 1 (RX) | Class stock | Bulk decoupling across `DRV8833` `VM` and `GND`. |

---

## 3. Fabrication Stock, Fasteners & Tires (Shared / Hardware)

| Item | Source | Notes |
| :--- | :--- | :--- |
| **1/8" Laser-Safe Basswood Sheets** | [Amazon (24 pcs)](https://www.amazon.com/dp/B0CX21DCXV) | Laser-cuttable structural stock (3D printing & CNC milling also permitted). |
| **Square-Profile O-Rings (Tires)** | [McMaster-Carr #4061T24](https://www.mcmaster.com/4061T24/) | Sourced rubber tires for your custom-fabricated wheels. |
| **M3 × 6mm Button-Head Screws** | [Amazon (100 pcs)](https://www.amazon.com/dp/B0CP4C1CNG) | Chassis & mount hardware. |
| **M3 × 8mm Button-Head Screws** | [Amazon (100 pcs)](https://www.amazon.com/dp/B0CP4B16KF) | Chassis & mount hardware. |
| **M3 × 22mm Button-Head Screws** | [Amazon (100 pcs)](https://www.amazon.com/dp/B08H2H6222) | Standoffs / TT motor mounting. |
| **M3 Hex Nuts** | [Amazon (200 pcs)](https://www.amazon.com/dp/B0F9FC4563) | Fasteners. |
| **M3 Nylon-Insert Locknuts** | [Amazon (100 pcs)](https://www.amazon.com/dp/B0CX16JZ6Z) | Vibration-resistant pivots & linkages. |
| **M3 Flat Washers** | [Amazon (100 pcs)](https://www.amazon.com/dp/B0BGH5Y5LQ) | Spacing & bearing preload. |
| **MR83ZZ Bearings (3×8×3mm)** | [Amazon (10 pcs)](https://www.amazon.com/dp/B00ZHSR80U) | Low-friction joints, grippers, and linkages. |
| **Electrical Tape (3/4")** | [Amazon (5 pcs)](https://www.amazon.com/dp/B009E0VBCS) | Insulation & strain relief. |

---

## 4. Recommended Bench Tools & Software

### Tools
- **Digital Multimeter:** [Amazon](https://www.amazon.com/dp/B0CXM242J1) — essential for checking continuity and verifying 3.3V / 5V rails before powering the ESP32-S3.
- **Digital Calipers:** [Amazon](https://www.amazon.com/dp/B0D2386QN9)
- **Wire Stripper (22 AWG):** [Adafruit #147](https://www.adafruit.com/product/147)
- **2mm Hex Driver (for M3 Button-Head Screws):** [Amazon](https://www.amazon.com/dp/B00365EYJO)
- **Precision Screwdriver Kit:** [Adafruit #424](https://www.adafruit.com/product/424)
- **Safety Glasses (ANSI Z87.1):** Required during soldering, fabrication, and robot matches.

### Software
- **Arduino IDE 2.x** + **Espressif ESP32 Core 3.x** + **NimBLE-Arduino 2.x** — [Setup Guide](arduino_ide_setup.md)
- **Autodesk Fusion 360 / AutoCAD** — Free with academic Autodesk license (for CAD and generative design)

---

## 5. Useful Robotics Component Vendors

- [Adafruit](https://www.adafruit.com/)
- [Pololu](https://www.pololu.com/)
- [FingerTech Robotics](https://www.fingertechrobotics.com/)
- [ITGresa Robotics](https://itgresa.com/)
- [Palm Beach Bots](https://palmbeachbots.com/)
- [RobotShop](https://www.robotshop.com/)
- [DigiKey](https://www.digikey.com/)
- [McMaster-Carr](https://www.mcmaster.com/)
- [Flite Test](https://www.flitetest.com/)
- [TAP Plastics](https://www.tapplastics.com/)
