# Arduino IDE Setup for ESP32-S3

Follow these steps to configure the Arduino IDE to compile and upload the Final Project firmware ([`DiwheelTX.ino`](../esp32/DiwheelTX/DiwheelTX.ino) and [`DiwheelRX.ino`](../esp32/DiwheelRX/DiwheelRX.ino)) to the **ESP32-S3-DevKitC-1-N16R8** board.

---

## 1. Install the ESP32 Board Package

1. Open **File → Preferences** (on macOS: **Arduino IDE → Settings**).
2. In **Additional boards manager URLs**, paste:
   ```text
   https://espressif.github.io/arduino-esp32/package_esp32_index.json
   ```
   Click **OK**.
3. Open **Tools → Board → Boards Manager**, search for `esp32`, and install **esp32 by Espressif Systems** (**version 3.x**). This is a large download, so give it a few minutes to finish.

---

## 2. Install the NimBLE-Arduino Library

1. Open **Sketch → Include Library → Manage Libraries**.
2. Search for `NimBLE-Arduino` and install **NimBLE-Arduino by h2zero**, **version 2.x**.
   > **Important:** If the Library Manager offers a `3.0` beta or `1.x`, specifically select the latest **2.x** release. All sketches in [`esp32/`](../esp32/) target the NimBLE 2.x API.

---

## 3. Configure Board Settings

Under the **Tools** menu, configure the exact settings below for the **ESP32-S3-DevKitC-1-N16R8**:

| Setting | Value |
| :--- | :--- |
| **Board** | `ESP32S3 Dev Module` |
| **Flash Size** | `16MB (128Mb)` |
| **PSRAM** | `OPI PSRAM` |
| **Partition Scheme** | `16M Flash (3MB APP/9.9MB FATFS)` |
| **USB CDC On Boot** | `Disabled` |
| **Port** | Select the port that appears when you plug in the board:<br>• **Windows:** `COMx`<br>• **macOS:** `/dev/cu.usbserial-…` or `/dev/cu.wchusbserial-…`<br>• **Linux:** `/dev/ttyUSB0` or `/dev/ttyACM0` |

---

## 4. Connect the USB-C Cable

- Plug your **USB-C data cable** into the USB port on the ESP32-S3 labeled **`COM`** (UART), *not* the port labeled `USB`.
- Make sure you are using a **data-capable USB-C cable** (some USB cables are charge-only and will never show a serial port).

---

## 5. Upload Troubleshooting

### Sketch compiles, but fails to upload (or RGB LED blinks a color pattern)
Put the ESP32-S3 into download mode manually:
1. Hold down the **`BOOT`** button.
2. While holding `BOOT`, press and release **`RST`**.
3. Release **`BOOT`**.
4. Click **Upload** in the Arduino IDE.
5. Once the upload completes, press **`RST`** once to start the sketch.

### Sketch uploads, but hangs at the end without starting
Perform a manual hardware reset:
1. Press **`RST`** once (without holding `BOOT`) — the newly uploaded sketch will start.
2. Open **Tools → Serial Monitor** at **`115200` baud**. Press **`RST`** again if you want to view startup messages from the beginning.

---

## Related Links

- [Main Final Project Guide](../README.md)
- [ESP32 Firmware Guide (`esp32/`)](../esp32/README.md)
  - Remote Control Firmware: [`esp32/DiwheelTX/DiwheelTX.ino`](../esp32/DiwheelTX/DiwheelTX.ino)
  - Robot Firmware: [`esp32/DiwheelRX/DiwheelRX.ino`](../esp32/DiwheelRX/DiwheelRX.ino)
