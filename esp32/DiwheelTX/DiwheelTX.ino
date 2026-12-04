/*
  DiwheelTX.ino  —  one-stick handheld transmitter (BLE central)
  Board : ESP32-S3-DevKitC-1-N16R8   (Arduino core "esp32" by Espressif, 3.x)
  Needs : NimBLE-Arduino by h2zero, version 2.x (Library Manager)

  Wiring (Diwheel Rev B sheet)
    Joystick    SEL GPIO46  Yout GPIO9  Xout GPIO10    VCC 3.3 V
    (all analog inputs on ADC1, so Wi-Fi can be added later)
    Button 1    GPIO16 -> GND       Button 2  GPIO17 -> GND
    LED 1 amber GPIO6  -> 470R -> LED -> GND   (transmitter running / TX battery)
    LED 2 red   GPIO7  -> 470R -> LED -> GND   (robot link / robot battery / slow mode)
    Battery     100k (VBAT, after the switch) / 33k (GND) divider -> GPIO1
    Power       9 V battery + -> SPST switch -> MPM3610 VIN
    These are the mecanum transmitter's pins with the right-hand stick removed
    (GPIO18, 8 and 3 are free).

  Controls: stick = drive/turn, Button 1 = servo 1, Button 2 = servo 2,
  stick press = slow mode.

  Leave the stick centered when you switch on: its center is measured at startup.

  Channels
    Set CHANNEL below to the same number as the robot it should drive.

  LEDs
    Both on for 0.3 s at power-up (lamp test), then the amber LED
    blinks the channel number (3 blinks = channel 3).
    On means OK, blinking means a battery needs attention.
    Amber (transmitter): solid = powered, ESP32 running, battery OK
                         slow blink = TX battery low, fast blink = TX battery at cutoff
    Red (robot):         off = not connected
                         solid = connected, robot battery OK
                         double blink = connected, battery OK, slow mode on
                         slow blink = robot battery low, fast blink = robot at cutoff
                         (battery warnings take priority over the slow-mode blink)
*/

#include <NimBLEDevice.h>

// ======================= CHANNEL =======================
// Give each transmitter/robot pair its own number (1-99) and set the
// SAME number in DiwheelTX and DiwheelRX before uploading. A transmitter
// only finds and connects to the robot on its own channel.
#define CHANNEL 1
// =======================================================
static_assert(CHANNEL >= 1 && CHANNEL <= 99, "CHANNEL must be 1-99");

// ---------------- Must match DiwheelRX ----------------
// The service ID carries the robot type and channel number (6c1e20NN-...):
// 20 = diwheel, 10 = mecanum.
const uint16_t SERVICE_BASE = 0x2000;
static NimBLEUUID SERVICE_UUID;
static const NimBLEUUID CTRL_UUID   ("6c1e0002-4f2b-4b8e-9d3a-6a2f1c7e5b10");
static const NimBLEUUID TELEM_UUID  ("6c1e0003-4f2b-4b8e-9d3a-6a2f1c7e5b10");


struct __attribute__((packed)) ControlPacket {
  uint8_t channel;          // must equal CHANNEL or the packet is ignored
  uint8_t seq;
  int8_t  lx, ly, rx, ry;   // -100..100, +x = right, +y = forward. Diwheel: stick in lx/ly, rx/ry = 0
  uint8_t buttons;          // bit0 B1, bit1 B2, bit2 stick press (bit3 unused)
};

struct __attribute__((packed)) TelemetryPacket {
  uint8_t  channel;
  uint16_t batt_mV;         // robot battery
  uint8_t  flags;           // bit0 driver fault, bit1 low-voltage cutoff, bit2 slow mode
};
// -------------------------------------------------------

// Pins
const int PIN_X = 10, PIN_Y = 9, PIN_SEL = 46;   // the joystick
const int PIN_B1 = 16, PIN_B2 = 17;
const int PIN_LED_TX = 6, PIN_LED_ROBOT = 7;
const int PIN_VBAT = 1;

// Settings
const float DIVIDER_RATIO = (100.0f + 33.0f) / 33.0f;   // 4.03
const float TX_WARN_V     = 7.0f, TX_CUT_V    = 6.2f;   // 9 V alkaline
const float ROBOT_WARN_V  = 6.8f, ROBOT_CUT_V = 6.4f;   // 2S Li-ion
const int   DEADBAND_PCT  = 6;
const uint32_t SEND_INTERVAL_MS  = 20;     // 50 packets per second
const uint32_t TELEM_TIMEOUT_MS  = 1000;

// Flip these if a stick axis works backwards.
// On most #512 joysticks pushing up lowers the Y voltage, hence Y inverted.
const bool INVERT_X = false, INVERT_Y = true;

// ---------------- Joystick axis ----------------
struct Axis {
  int  pin;
  bool invert;
  int  center = 2048, lo = 0, hi = 4095;

  void calibrate() {
    long sum = 0;
    for (int i = 0; i < 64; i++) { sum += analogRead(pin); delay(2); }
    center = sum / 64;
    lo = max(center - 1500, 0);        // widened automatically as the stick
    hi = min(center + 1500, 4095);     // reaches its real end stops
  }

  int8_t read() {
    int raw = (analogRead(pin) + analogRead(pin) + analogRead(pin) + analogRead(pin)) / 4;
    if (raw < lo) lo = raw;
    if (raw > hi) hi = raw;
    float v = (raw >= center) ? (raw - center) * 100.0f / max(hi - center, 1)
                              : (raw - center) * 100.0f / max(center - lo, 1);
    float mag = fabsf(v);
    if (mag < DEADBAND_PCT) return 0;
    mag = (mag - DEADBAND_PCT) * 100.0f / (100 - DEADBAND_PCT);
    v = constrain(v > 0 ? mag : -mag, -100.0f, 100.0f);
    if (invert) v = -v;
    return (int8_t)lroundf(v);
  }
};

Axis axX{PIN_X, INVERT_X}, axY{PIN_Y, INVERT_Y};

// ---------------- Buttons (active low, 20 ms debounce) ----------------
struct Button {
  int pin;
  bool state = false, lastRaw = false;
  uint32_t changedAt = 0;
  void begin() { pinMode(pin, INPUT_PULLUP); }
  bool update() {
    bool raw = digitalRead(pin) == LOW;
    if (raw != lastRaw) { lastRaw = raw; changedAt = millis(); }
    if (millis() - changedAt > 20) state = raw;
    return state;
  }
};

Button btn1{PIN_B1}, btn2{PIN_B2}, btnSel{PIN_SEL};

// ---------------- LEDs ----------------
enum LedMode { LED_OFF, LED_SLOW, LED_SOLID, LED_FAST, LED_DOUBLE };

void driveLed(int pin, LedMode m) {
  uint32_t t = millis();
  bool on = false;
  switch (m) {
    case LED_OFF:   on = false; break;
    case LED_SOLID: on = true; break;
    case LED_SLOW:  on = (t % 1000) < 500; break;
    case LED_FAST:  on = (t % 200) < 100; break;
    case LED_DOUBLE: {                    // two quick flashes, then a pause
      uint32_t c = t % 1200;
      on = c < 120 || (c >= 240 && c < 360);
      break;
    }
  }
  digitalWrite(pin, on ? HIGH : LOW);
}

LedMode batteryMode(float v, float warn, float cut) {
  if (v < 3.0f) return LED_SOLID;        // no battery (USB power on the bench): show running
  if (v < cut)  return LED_FAST;
  if (v < warn) return LED_SLOW;
  return LED_SOLID;
}

float readBatteryV() {
  uint32_t mv = 0;
  for (int i = 0; i < 8; i++) mv += analogReadMilliVolts(PIN_VBAT);
  return (mv / 8.0f) / 1000.0f * DIVIDER_RATIO;
}

// ---------------- BLE ----------------
static NimBLEClient* client = nullptr;
static NimBLERemoteCharacteristic* ctrlChr = nullptr;
static NimBLEAddress targetAddr;
static volatile bool doConnect = false;
static volatile bool linkUp = false;

static volatile uint16_t robotmV = 0;
static volatile uint8_t  robotFlags = 0;
static volatile uint32_t lastTelemMs = 0;
static volatile bool wrongRobot = false;

class ScanCB : public NimBLEScanCallbacks {
  void onResult(const NimBLEAdvertisedDevice* dev) override {
    if (!doConnect && dev->isAdvertisingService(SERVICE_UUID)) {
      targetAddr = dev->getAddress();
      doConnect = true;
      NimBLEDevice::getScan()->stop();
    }
  }
} scanCB;

class ClientCB : public NimBLEClientCallbacks {
  void onDisconnect(NimBLEClient* c, int reason) override {
    linkUp = false;
    ctrlChr = nullptr;
    Serial.printf("Disconnected (reason %d)\n", reason);
  }
} clientCB;

void onTelemetry(NimBLERemoteCharacteristic*, uint8_t* data, size_t len, bool) {
  if (len < sizeof(TelemetryPacket)) return;
  TelemetryPacket t;
  memcpy(&t, data, sizeof t);
  if (t.channel != CHANNEL) { wrongRobot = true; return; }
  robotmV = t.batt_mV;
  robotFlags = t.flags;
  lastTelemMs = millis();
}

void startScan() {
  NimBLEScan* scan = NimBLEDevice::getScan();
  scan->setScanCallbacks(&scanCB, false);
  scan->setActiveScan(true);
  scan->setInterval(45);
  scan->setWindow(45);
  scan->start(0, false);          // 0 = scan until stopped
  Serial.println("Scanning for robot...");
}

bool connectToRobot() {
  if (!client) {
    client = NimBLEDevice::createClient();
    client->setClientCallbacks(&clientCB, false);
    client->setConnectionParams(6, 12, 0, 200);   // 7.5-15 ms interval, 2 s timeout
    client->setConnectTimeout(5000);
  }
  if (!client->connect(targetAddr)) return false;

  NimBLERemoteService* svc = client->getService(SERVICE_UUID);
  if (!svc) { client->disconnect(); return false; }
  ctrlChr = svc->getCharacteristic(CTRL_UUID);
  NimBLERemoteCharacteristic* tel = svc->getCharacteristic(TELEM_UUID);
  if (!ctrlChr || !tel || !tel->canNotify() || !tel->subscribe(true, onTelemetry)) {
    client->disconnect();
    return false;
  }
  lastTelemMs = millis();
  linkUp = true;
  return true;
}

// ---------------- Main ----------------
float txBattV = 0;

void setup() {
  Serial.begin(115200);
  pinMode(PIN_LED_TX, OUTPUT);
  pinMode(PIN_LED_ROBOT, OUTPUT);
  btn1.begin(); btn2.begin(); btnSel.begin();
  analogReadResolution(12);

  digitalWrite(PIN_LED_TX, HIGH);           // lamp test
  digitalWrite(PIN_LED_ROBOT, HIGH);
  delay(300);
  axX.calibrate(); axY.calibrate();
  digitalWrite(PIN_LED_TX, LOW);
  digitalWrite(PIN_LED_ROBOT, LOW);
  delay(400);
  for (int i = 0; i < CHANNEL; i++) {       // blink the channel number
    digitalWrite(PIN_LED_TX, HIGH); delay(200);
    digitalWrite(PIN_LED_TX, LOW);  delay(200);
  }

  txBattV = readBatteryV();

  char name[20];
  snprintf(name, sizeof name, "DiwheelTX-%02d", CHANNEL);
  char uuid[40];
  snprintf(uuid, sizeof uuid, "6c1e%04x-4f2b-4b8e-9d3a-6a2f1c7e5b10", SERVICE_BASE + CHANNEL);
  SERVICE_UUID = NimBLEUUID(uuid);
  NimBLEDevice::init(name);
  Serial.printf("Diwheel transmitter on channel %d\n", CHANNEL);
  startScan();
}

void loop() {
  uint32_t now = millis();

  // Connection management
  if (doConnect) {
    Serial.println(connectToRobot() ? "Connected to robot" : "Connect failed");
    doConnect = false;
  }
  if (wrongRobot) {                         // safety net: never drive another pair's robot
    wrongRobot = false;
    Serial.println("Robot reported a different channel, disconnecting");
    if (client) client->disconnect();
  }
  if (!linkUp && !doConnect && !NimBLEDevice::getScan()->isScanning()) startScan();

  // Inputs
  bool b1 = btn1.update(), b2 = btn2.update();
  bool sel = btnSel.update();
  uint8_t buttons = (b1 ? 1 : 0) | (b2 ? 2 : 0) | (sel ? 4 : 0);

  static uint32_t lastSend = 0;
  static uint8_t seq = 0;
  if (now - lastSend >= SEND_INTERVAL_MS) {
    lastSend = now;
    ControlPacket p;
    p.channel = CHANNEL;
    p.seq = seq++;
    p.lx = axX.read(); p.ly = axY.read();
    p.rx = 0; p.ry = 0;                     // no second stick
    p.buttons = buttons;
    if (linkUp && ctrlChr) ctrlChr->writeValue((uint8_t*)&p, sizeof p, false);
  }

  // TX battery, smoothed
  static uint32_t lastBatt = 0;
  if (now - lastBatt >= 100) {
    lastBatt = now;
    txBattV = txBattV * 0.9f + readBatteryV() * 0.1f;
  }

  // LEDs
  driveLed(PIN_LED_TX, batteryMode(txBattV, TX_WARN_V, TX_CUT_V));

  bool telemFresh = linkUp && (millis() - lastTelemMs < TELEM_TIMEOUT_MS);
  if (!telemFresh)              driveLed(PIN_LED_ROBOT, LED_OFF);    // not connected
  else if (robotFlags & 0x02)   driveLed(PIN_LED_ROBOT, LED_FAST);   // robot cut its motors
  else {
    LedMode m = batteryMode(robotmV / 1000.0f, ROBOT_WARN_V, ROBOT_CUT_V);
    if (m == LED_SOLID && (robotFlags & 0x04)) m = LED_DOUBLE;    // slow mode on
    driveLed(PIN_LED_ROBOT, m);
  }

  // Debug once a second
  static uint32_t lastPrint = 0;
  if (now - lastPrint >= 1000) {
    lastPrint = now;
    Serial.printf("TX %.2f V | robot %.2f V flags 0x%02X | link %s | stick %d,%d btn 0x%X\n",
                  txBattV, robotmV / 1000.0f, robotFlags, linkUp ? "up" : "down",
                  axX.read(), axY.read(), buttons);
  }

  delay(2);
}
