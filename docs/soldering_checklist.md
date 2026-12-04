# Electronics Prep & Soldering Checklist

Use this checklist to prepare and pre-solder wiring harnesses for both your **Remote Control (TX)** and **2-Wheel Robot (RX)**. Refer to the [Remote Control Schematic](../README.md#remote-control--schematic) and [Robot Schematic](../README.md#robot--schematic) in the [Main Project Guide](../README.md) while wiring.

---

## 1. Arrive to Class With Pre-Cut Materials

### Pre-Cut 6" Solid-Core Wires (22 AWG)
Cut to **6"** and strip **3/4"** of insulation from one end to form a hook:
- `(x10)` **RED**
- `(x12)` **BLACK**
- `(x4)` **WHITE**
- `(x4)` **BLUE** *(add +4 if soldering leads onto N20 motors instead of pre-wired TT motors)*
- `(x4)` **GREEN**
- `(x2)` **ORANGE**
- `(x2)` **YELLOW**

### Pre-Cut 9" Solid-Core Wires (22 AWG)
Cut to **9"** and strip **3/4"** of insulation from one end to form a hook:
- `(x2)` **BLACK**
- `(x2)` **WHITE**
- `(x4)` **BLUE**
- `(x4)` **YELLOW**

### Pre-Cut Heat Shrink Tubing
- `(x10)` **2" BLACK**
- `(x12)` **1" BLACK**
- `(x4)` **1" RED**

### Components to Bring for Soldering Prep
- `(x2)` SPST Power Switches (1 for TX, 1 for RX)
- `(x2)` 3.3V MPM3610 Buck Converters (1 for TX, 1 for RX)
- `(x1)` Green LED (RX power indicator)
- `(x1)` Amber or Green LED (TX status indicator — `GPIO6`)
- `(x1)` Red LED (TX robot link / battery indicator — `GPIO7`)
- `(x1)` 1000 µF Electrolytic Capacitor (RX 5V UBEC servo rail)
- `(x1)` 470 µF Electrolytic Capacitor (RX DRV8833 `VM`–`GND`)
- `(x3)` 470 Ω Resistors (LED current-limiting — 2 for TX, 1 for RX)
- `(x2)` 100 kΩ Resistors (battery sense dividers — 1 for TX, 1 for RX)
- `(x2)` 33 kΩ Resistors (battery sense dividers — 1 for TX, 1 for RX)
- `(x2)` Momentary Pushbuttons (TX `Button 1` & `Button 2`)
- `(x1)` Unsoldered Analog Thumbstick (TX joystick — skip if using a pre-soldered header version with jumper wires)
- `(x2)` Unsoldered ESP32-S3-DevKitC-1-N16R8 boards (1 for TX, 1 for RX)

---

## 2. Wire Color & Connector Standard

Test all completed sub-assemblies with a multimeter (continuity / resistance check) or a simple bench circuit before installing into your chassis.

![Wire colors and connectors](../assets/soldering/wire_colors_and_connectors.png)

### Splicing & Through-Hole Technique

1. **Hook, splice, and apply flux** before applying solder to wire-to-component joints:

   ![Wire splice example](../assets/soldering/wire_splice_example.jpg)

2. **Through-hole PCB pads:** Bend the stripped wire parallel to the board on the far side so it sits flat against the metal pad before soldering:

   ![Through-hole joint example](../assets/soldering/through_hole_joint.jpg)

---

## 3. Sub-Assemblies Safe to Pre-Solder

- **Drive Motors (RX — 2x):**
  - If using TT motors with pre-soldered leads, verify strain relief. Otherwise solder motor leads cleanly.
- **Power Switches (`x2` — 1 TX, 1 RX):**
  - **Standard:** Solder **6" RED** wires to both switch terminals.
  - **With battery pigtail:** Solder the battery connector's **3" RED pigtail** (with heat shrink) to Lead 1, and a **6" RED** wire to Lead 2.
- **3.3V MPM3610 Buck Converters (`x2` — 1 TX, 1 RX):**
  - Solder **6" BLACK** to `GND`, **6" WHITE** to `3V3` (`OUT`), and **6" RED** to `VIN`.
- **Robot Power LED (`x1` — RX):**
  - Solder a **470 Ω** resistor to the LED **anode (+, longer leg)**.
  - Solder a **6" WHITE** wire to the other side of the resistor (`3.3V` rail).
  - Solder a **6" BLACK** wire to the LED **cathode (-, shorter leg / flat side)**.
- **Remote Control Status LEDs (`x2` unique colors — TX):**
  - For each LED (Amber on `GPIO6`, Red on `GPIO7`):
    - Solder a **470 Ω** resistor to the LED **anode (+)**.
    - Solder a **6" ORANGE** wire to the resistor.
    - Solder a **6" BLACK** wire to the LED **cathode (-)**.
- **Battery Voltage Divider Sensors (`x2` — 1 TX, 1 RX):**
  - Solder **100 kΩ** resistor to a **6" RED** wire (`VBAT`, switched).
  - Solder **33 kΩ** resistor to a **6" BLACK** wire (`GND`).
  - Join the free ends of the `100 kΩ` and `33 kΩ` resistors together with a **6" BLUE** sense wire (`Vout` → `GPIO1`).
- **Momentary Pushbuttons (`x2` — TX):**
  - Solder a **6" GREEN** wire to one terminal (`GPIO16` / `GPIO17`).
  - Solder a **6" BLACK** wire to the other terminal (`GND`).
- **Thumbstick (`x1` — TX, unsoldered breakout only):**
  - *(If pins came pre-soldered, use Female/Male wires instead.)*
  - `VCC` / `VIN` → **6" RED** (connects to `3.3V` rail on TX!)
  - `Xout` → **6" BLUE** (`GPIO10`)
  - `Yout` → **6" YELLOW** (`GPIO9`)
  - `SEL` → **6" GREEN** (`GPIO46`)
  - `GND` → **6" BLACK** (`GND`)
- **ESP32-S3 (Robot / RX — matches [`DiwheelRX.ino`](../esp32/DiwheelRX/DiwheelRX.ino)):**
  - `GND` → **9" BLACK**
  - `3V3` → **9" WHITE** *(leave `5V` pin open)*
  - `GPIO9`, `GPIO10`, `GPIO40`, `GPIO41` → **9" YELLOW** (`SLP`, `FLT`, `Servo 2`, `Servo 1`)
  - `GPIO4`, `GPIO5`, `GPIO6`, `GPIO7` → **9" BLUE** (`DRV8833` `AIN1`, `AIN2`, `BIN1`, `BIN2`)
- **ESP32-S3 (Remote Control / TX — matches [`DiwheelTX.ino`](../esp32/DiwheelTX/DiwheelTX.ino)):**
  - `GND` → **9" BLACK**
  - `3V3` → **9" WHITE**

---

## 4. Wait Until Your Mechanical Design Is Finalized

Hold off on final wire lengths and soldering for:
- **DRV8833 Motor Driver** (`VM`, `GND`, motor output terminals, and control inputs)
- **Remaining ESP32-S3 pins** on TX (`GPIO1`, `GPIO6`, `GPIO7`, `GPIO9`, `GPIO10`, `GPIO16`, `GPIO17`, `GPIO46`) and RX (`GPIO1`) until component placement inside your enclosure/chassis is locked in.

---

## Related Links

- [Main Final Project Guide](../README.md)
- [Consolidated Final Project BOM](bom.md)
- [ESP32 Firmware Guide (`esp32/`)](../esp32/README.md)
