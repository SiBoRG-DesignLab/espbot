# Video Tutorials by Project Step (`@slatorium`)

Curated video walkthroughs from the [Slatorium YouTube Channel](https://www.youtube.com/@slatorium/playlists) mapped directly to the CAD and ESP32-S3 electronics/firmware steps in this Final Project Guide.

---

## 1. CAD, Chassis, Wheels & Joints in Fusion 360

Corresponds to the [Robot & Remote Control Fabrication Requirements](../README.md#design-requirements--competition-rules) (custom chassis, fabricated press-fit wheels, rear caster/skid, and joint assembly).

- **Playlist:** [Design Your Robot! (Fusion 360)](https://www.youtube.com/playlist?list=PLWT9LHHJAjIU)
  - [Using Fusion 360 to Model a TT Motor](https://www.youtube.com/watch?v=H3pY4fVLmEI) — Modeling the Adafruit #3802 TT gearmotor for chassis packaging
  - [Fundamentals of Parameters and Configurations in Fusion 360](https://www.youtube.com/watch?v=50_93J8F49c) — Parametric dimensions for rapid iteration
  - [Roughing Out the Project in Fusion 360 with Hybrid Modeling](https://www.youtube.com/watch?v=rt5GrpDfnx4) — Top-down + bottom-up robot layout
  - [Using Fusion 360 to Refine the Frame](https://www.youtube.com/watch?v=ENkbwum_Xhk) — Structural chassis refinement
  - [Using Fusion 360 to Prepare the Deck to be Laser Cut](https://www.youtube.com/watch?v=TmNjCdxLeU0) — Exporting 2D profiles for laser cutting
  - [Using Fusion 360 to Refine the Design of Your Press-Fit Wheel](https://www.youtube.com/watch?v=MR19qjgQtwI) — Designing custom wheels for TT motor shafts
  - [Adding the Skid](https://www.youtube.com/watch?v=33ZFYwPvOcU) — Adding the rear skid / caster support for a 2-wheel diwheel robot
- **Foundational CAD & Joint Mates:** [Fusion 360 Intro Playlist](https://www.youtube.com/playlist?list=PLJfjGLdQzGIY)
  - [Fusion 360 Setup](https://www.youtube.com/watch?v=59gMqcffRTk) & [Fusion 360 Interface](https://www.youtube.com/watch?v=2q5C7uMeywk)
  - [BRS Assembly (Revolute & Rigid Joints)](https://www.youtube.com/watch?v=4Y7S5qI3E8Q) — Setting up proper revolute and rigid joints in assemblies

---

## 2. ESP32-S3 Firmware & Circuit Subsystems (`esp32/`)

Corresponds directly to the subsystems inside [`DiwheelTX.ino`](../esp32/DiwheelTX/DiwheelTX.ino) and [`DiwheelRX.ino`](../esp32/DiwheelRX/DiwheelRX.ino) — simulated step-by-step on an **ESP32-S3**.

- **Playlist:** [Wokwi (ESP32-S3 Simulation & Subsystems)](https://www.youtube.com/playlist?list=PLfHM7HLzjmbs)
  - **ESP32-S3 Basics:**
    - [Part 1: ESP32-S3 Project Setup](https://www.youtube.com/watch?v=k3t8oVe8xfs) · [Part 3: Components](https://www.youtube.com/watch?v=JyVJdp53cuM) · [Part 5: `analogRead()`](https://www.youtube.com/watch?v=gF8qoI3JGEc) · [Part 6: Functions](https://www.youtube.com/watch?v=L0TuikBiwd8)
  - **Battery Voltage Divider (`100 kΩ` / `33 kΩ` → `GPIO1`) & Status LEDs:**
    - [Part 7: Custom Chips / Power](https://www.youtube.com/watch?v=1wJclMyw0wU)
    - [Part 8: Calibrated Battery Voltage Reading](https://www.youtube.com/watch?v=E5ph6euo2lY)
    - [Part 9: Non-Blocking Timing (`millis()`)](https://www.youtube.com/watch?v=lF5N88PKvrc)
    - [Part 10: Battery Indicator LEDs](https://www.youtube.com/watch?v=EbQLoPYmMtY)
  - **Pushbuttons (`GPIO16` / `GPIO17`), Debouncing & Dual Servo Control (`GPIO41` / `GPIO40`):**
    - [Part 11: Button / Servo Setup](https://www.youtube.com/watch?v=fUsjtoQFhvY)
    - [Part 12: Reading the Button](https://www.youtube.com/watch?v=55nNlUUTgyg)
    - [Part 13: Writing to the Servo](https://www.youtube.com/watch?v=DqyZW5ha_0E)
    - [Part 14: Driving Servos with Button Presses](https://www.youtube.com/watch?v=BLgp2WQtUU4)
    - [Part 15: Button Debouncing](https://www.youtube.com/watch?v=G_nQ-2u-vho)
  - **Thumbstick Calibration (`GPIO9` / `GPIO10`), Motor Control (`DRV8833`) & Arcade Steering:**
    - [Part 16: Thumbstick / Motor Setup](https://www.youtube.com/watch?v=YgfdRZ8aBRQ)
    - [Part 17: Thumbstick Center Calibration & Deadband](https://www.youtube.com/watch?v=ibp_dQX29Ws)
    - [Part 18: Motor Speed & Direction Control](https://www.youtube.com/watch?v=RyTuyeSZEnE)
    - [Part 19: Differential / Arcade Steering Mix](https://www.youtube.com/watch?v=Ez8A-1FjDRc)

---

## 3. Electronics & Arduino Fundamentals Refresher

If you want a refresher on core electronics concepts used on the Remote Control and Robot schematics:

- **Playlist:** [Arduino 101](https://www.youtube.com/playlist?list=PLR8p87cAxbLY)
  - **Code Editor & Serial Monitor:** [Part 2: A First Look at the Code Editor](https://www.youtube.com/watch?v=iCAW9utwW2k) · [Part 7: The Serial Monitor](https://www.youtube.com/watch?v=dnOf68Bs0gY)
  - **Internal Pull-Ups (`INPUT_PULLUP` on TX Buttons):** [Part 8: Pull-Up & Pull-Down Resistors](https://www.youtube.com/watch?v=zD9Ng1nL6ds) · [Part 9: Using `INPUT_PULLUP`](https://www.youtube.com/watch?v=0wU0SDxTQHk) · [Part 10: Mastering Pull-Ups and Pull-Downs](https://www.youtube.com/watch?v=CsjfTbZuaU4)
  - **Analog Inputs & PWM:** [Part 11: The Potentiometer](https://www.youtube.com/watch?v=lJLtoRAIGUI) · [Part 12: `analogWrite()` & PWM](https://www.youtube.com/watch?v=q96sLHeQebk)
  - **Servo Wiring & Mapping:** [Part 13: Servos — Hardware Setup](https://www.youtube.com/watch?v=PQ_IiXkGFM0) · [Part 14: Servos — `int` and `map()`](https://www.youtube.com/watch?v=MvyEJBIFckw) · [Part 15: Servos!!](https://www.youtube.com/watch?v=56-ECUf6oJM)
  - **Voltage Regulation:** [Part 16: Voltage Regulators](https://www.youtube.com/watch?v=gRAZDY6FpOs)

---

[← Back to Main Final Project Guide](../README.md)
