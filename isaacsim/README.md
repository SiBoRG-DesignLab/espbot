# Isaac Sim Digital Twin & USB Receiver Add-On (`isaacsim/`)

This self-contained add-on lets you import your Fusion 360 robot CAD into **NVIDIA Isaac Sim 6.2** and drive the simulated robot either with your **keyboard** or wirelessly from your physical **ESP32-S3 Remote Control** (using [`SimRX/SimRX.ino`](SimRX/SimRX.ino) on a spare USB-connected ESP32-S3 as a BLE-to-Serial receiver bridge).

---

## Files in This Folder

| File | Target | Purpose |
| :--- | :--- | :--- |
| [`SimRX/SimRX.ino`](SimRX/SimRX.ino) | Spare ESP32-S3 (USB) | **BLE-to-USB Receiver Bridge.** Impersonates a physical `DiwheelRX` robot over BLE (`6c1e20NN-...`), sends healthy 7.4V telemetry back to your handheld [`DiwheelTX`](../esp32/DiwheelTX/DiwheelTX.ino) controller, and streams 50 Hz `ControlPacket` lines (`P,<ch>,<connected>,<age_ms>,...`) over USB Serial at `115200` baud to Isaac Sim. Requires **no external wiring**. |
| [`isaac_sim_robot_setup.py`](isaac_sim_robot_setup.py) | Isaac Sim Script Editor | Run **once per fresh URDF import** (while the timeline is **Stopped**). Selects the `physx` variant, configures wheel velocity drives and servo position drives, applies grippy wheel friction and low-friction caster materials, creates a ground plane, and lifts the robot 2 mm above the floor. |
| [`isaac_sim_diwheel_control.py`](isaac_sim_diwheel_control.py) | Isaac Sim Script Editor | Real-time simulation controller translating [`DiwheelRX.ino`](../esp32/DiwheelRX/DiwheelRX.ino)'s exact arcade-drive, ramp, slow-mode, and servo behavior into Python. Supports `"keyboard"` mode (no hardware) or `"tx"` mode (live BLE transmitter via [`SimRX/SimRX.ino`](SimRX/SimRX.ino)). |
| [`sample_diwheel.urdf`](sample_diwheel.urdf) | Isaac Sim (`File → Import`) | Ready-to-import 2-wheel + rear ball caster + `servo1_arm` URDF built from primitive shapes for testing the pipeline before your Fusion 360 model is ready. |

---

## Video Walkthrough Series (`@slatorium`)

The [IsaacSim Digital Twinning Playlist](https://www.youtube.com/playlist?list=PLV1Jndusvrb0) walks through the complete CAD → URDF → Isaac Sim → Keyboard → Hardware Serial pipeline *(demonstrated on the SO101 arm; your robot uses the same steps with **`Base Type = Mobile`**)*:

1. [Part 1: Fusion 360 Add-In & Script Setup](https://www.youtube.com/watch?v=r9ZQK3S9YcU) — Installing the Fusion 360 joint cleanup, diagnostics, and URDF exporter scripts
2. [Part 2: Preparing Model & Physical Materials](https://www.youtube.com/watch?v=CFWOdOWWr5I) — Assigning physical materials and home poses in Fusion 360
3. [Part 3: Export URDF](https://www.youtube.com/watch?v=_1ieCtFriN8) — Generating the Isaac-ready `.urdf` file
4. [Part 4: Import URDF to Isaac Sim](https://www.youtube.com/watch?v=g7HR5pz1sZk) — Importing into Isaac Sim 6.2 and running the stage setup script
5. [Part 5: Keyboard Joint Test](https://www.youtube.com/watch?v=J2Ju9WdaVjA) — Driving joints from the keyboard (`INPUT_SOURCE = "keyboard"`)
6. [Part 6: Microcontroller Serial Interface](https://www.youtube.com/watch?v=CqKY2eN0NA4) — Bridging live hardware over USB Serial (`INPUT_SOURCE = "tx"`)

---

## Step 1: Export & Import Your URDF into Isaac Sim 6.2

Open **File → Import** in NVIDIA Isaac Sim 6.2 (free download) and select either your **Fusion 360 exported URDF** or [`sample_diwheel.urdf`](sample_diwheel.urdf). Configure the import dialog with **`Base Type = Mobile`**:

| Section | Setting | Fusion 360 URDF | [`sample_diwheel.urdf`](sample_diwheel.urdf) |
| :--- | :--- | :--- | :--- |
| **Model** | Default Density | `0.0` | `0.0` |
| **Colliders** | Collision From Visuals | **On**, Collider Type: `Convex Hull` | **Off** *(has built-in collision shapes)* |
| **Colliders** | Allow Self Collision | `Off` | `Off` |
| **Options** | **Base Type** | **`Mobile`** | **`Mobile`** |
| **Options** | Add Reference to Stage | `On` | `On` |
| **Options** | Merge Mesh / Debug Mode | `Off` | `Off` |

> **Fusion 360 Joint Naming Tip:** Avoid spaces in Fusion joint names (spaces get mangled on USD import) and leave wheel revolute joint limits **unchecked** so wheels export as `continuous` joints.

---

## Step 2: Run the Setup Script (Once Per Import)

1. Make sure the simulation timeline is **Stopped** (do not press Play yet).
2. Open **Window → Script Editor** in Isaac Sim and load/paste [`isaac_sim_robot_setup.py`](isaac_sim_robot_setup.py).
3. Check the joint and link names near the top of the script (**lines 46–50**):
   - Defaults (`left_wheel_joint`, `right_wheel_joint`, `servo1_joint`, `left_wheel`, `right_wheel`, `caster`) match [`sample_diwheel.urdf`](sample_diwheel.urdf) out of the box.
   - For your own Fusion 360 robot, update `WHEEL_JOINTS`, `SERVO_JOINTS`, `WHEEL_LINKS`, and `CASTER_LINKS` to match the names in the Isaac Sim Stage tree.
4. Click **Run**. Confirm the Script Editor console prints `Setup done.`
5. Save your USD stage if desired — all physics materials and joint drives persist across Stop/Play.

---

## Step 3A: Drive With the Keyboard (No Hardware Needed)

1. Open [`isaac_sim_diwheel_control.py`](isaac_sim_diwheel_control.py) in **Window → Script Editor**.
2. Set **line 41**:
   ```python
   INPUT_SOURCE = "keyboard"
   ```
   *(If using custom joint names or a second servo, update `LEFT_WHEEL_JOINT`, `RIGHT_WHEEL_JOINT`, `SERVO1_JOINT`, or `SERVO2_JOINT` in the `SETTINGS` block.)*
3. Press **Play** on the Isaac Sim timeline, then click **Run** in the Script Editor.
4. **Click inside the 3D Viewport** so it has keyboard focus, and hold keys to drive:
   - **`I` / `K`** — Forward / Reverse
   - **`J` / `L`** — Turn Left / Turn Right
   - **`U`** — `Button 1` (Toggle `Servo 1` / Gripper)
   - **`O`** — `Button 2` (Toggle `Servo 2` / Secondary Mechanism)
   - **`P`** — Thumbstick press (Toggle **Slow Mode**)

---

## Step 3B: Drive With Your Physical Remote Control via `SimRX`

Your handheld transmitter (flashed with [`../esp32/DiwheelTX/DiwheelTX.ino`](../esp32/DiwheelTX/DiwheelTX.ino)) needs **no code changes** to drive the digital twin. You only need one spare ESP32-S3 board (such as the 3rd board from your 3-pack) connected to the Isaac Sim computer with a USB-C data cable.

### 1. Flash `SimRX.ino` Onto the USB-Connected ESP32-S3 (One-Time Setup)
1. Plug the spare ESP32-S3 (`COM` USB-C port) into your computer — **no external wiring is needed**.
2. Open [`SimRX/SimRX.ino`](SimRX/SimRX.ino) in the Arduino IDE and upload it using the standard [Arduino IDE ESP32-S3 Setup](../docs/arduino_ide_setup.md).
3. *(Optional Serial Monitor check)* Open **Tools → Serial Monitor** at **`115200` baud**:
   - You should see `# SimRX channel 1, type diwheel ...` and a 50 Hz stream of `P,1,0,9999,...` packet lines while the onboard RGB LED blinks **blue**.
   - Power on a transmitter set to the same channel: `SimRX`'s onboard LED turns **solid green**, the transmitter's red link LED turns **solid red** (`SimRX` reports a healthy `7400 mV` simulated battery), and moving the stick updates the `P,...` values in real time.
4. **Close the Arduino IDE Serial Monitor** before running Isaac Sim — only one program can hold the serial port at a time!

### 2. Connect Isaac Sim to `SimRX`
1. In [`isaac_sim_diwheel_control.py`](isaac_sim_diwheel_control.py), configure **lines 41–48**:
   ```python
   INPUT_SOURCE = "tx"
   SERIAL_PORT = "COM14"   # Windows: Device Manager > Ports; Linux: "/dev/ttyACM0" or "/dev/ttyUSB0"
   CHANNEL = 1             # Your transmitter's channel (1-99), or None to keep SimRX's saved channel
   ```
2. Press **Play** on the Isaac Sim timeline, paste the script into **Window → Script Editor**, and click **Run**:
   - On first run, the script installs `pyserial` automatically into Isaac Sim's Python environment.
   - If `CHANNEL` differs from `SimRX`'s saved channel, the script sends `CH <n>` over USB Serial; `SimRX` saves the new channel in flash and restarts in ~1 second, blinking **blue** while searching for your transmitter.
3. Switch your physical transmitter **OFF and back ON** if needed — `SimRX` turns **solid green**, your TX red LED turns **solid**, and your physical controller now drives the virtual robot!

### `SimRX` Onboard RGB LED & Serial Reference
| `SimRX` LED State | Meaning |
| :--- | :--- |
| **White blinks at boot** | Blinks out saved `CHANNEL` number |
| **Blinking Blue** | Advertising over BLE, waiting for a transmitter on `CHANNEL` |
| **Solid Green** | Transmitter connected and packets arriving (< 250 ms age) |
| **Solid Yellow** | Transmitter connected, but no packets received for ≥ 250 ms |

> **Switching between channels on a shared PC:** Change `CHANNEL` in [`isaac_sim_diwheel_control.py`](isaac_sim_diwheel_control.py) and press **Run** again. Re-running automatically closes the old serial port, stops the previous update loop, switches `SimRX` to the new channel, and reconnects.

---

[← Back to Main Final Project Guide](../README.md)
