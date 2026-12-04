/*
  DiwheelRX.ino  —  two-wheel robot / receiver (BLE peripheral)
  Board : ESP32-S3-DevKitC-1-N16R8   (Arduino core "esp32" by Espressif, 3.x)
  Needs : NimBLE-Arduino by h2zero, version 2.x (Library Manager)

  Servos
    Servo 1 GPIO41, Servo 2 GPIO40 (powered from the 5 V UBEC)

  Wiring (Diwheel Rev B sheet)
    Adafruit #3297 DRV8833   AIN1 GPIO4 PWM  AIN2 GPIO5 DIR   -> left motor
                             BIN1 GPIO6 PWM  BIN2 GPIO7 DIR   -> right motor
                             SLP  GPIO9      FLT  GPIO10
    Motors: 2 x Adafruit #3802 TT motor, all-metal 1:90 gearbox (6 V, ~1.0 A stall)
    Battery 100k (VBAT) / 33k (GND) divider -> GPIO1
    These are the same GPIOs the mecanum robot uses for its left driver,
    SLP/FLT, servos and battery sense.

  Channels
    Set CHANNEL below to the same number as this robot's transmitter.
    At power-up the onboard RGB LED blinks white the channel number.
    Diwheel pairs use their own service IDs, so a diwheel transmitter never
    connects to a mecanum robot (and the other way round) on the same channel.

  Controls (placeholders, change freely in handleButtons)
    Stick Y = forward/back, stick X = turn (arcade drive)
    Button 1      toggle servo 1 between position A and B
    Button 2      toggle servo 2 between position A and B
    Stick press   toggle slow mode (50 % top speed); the transmitter's
                  red LED double-blinks while it is on

  Safety
    Motors are disabled (SLP low) until packets arrive, and again if none
    arrive for 250 ms. The #3297 also pulls SLP low on the board, so the
    driver sleeps while the ESP32 resets. Battery below 6.4 V for 2 s latches
    motors off until the robot is switched off and on.
*/

#include <NimBLEDevice.h>

// ======================= CHANNEL =======================
// Give each transmitter/robot pair its own number (1-99) and set the
// SAME number in DiwheelTX and DiwheelRX before uploading. A transmitter
// only finds and connects to the robot on its own channel.
#define CHANNEL 1
// =======================================================
static_assert(CHANNEL >= 1 && CHANNEL <= 99, "CHANNEL must be 1-99");

// ---------------- Must match DiwheelTX ----------------
// The service ID carries the robot type and channel number (6c1e20NN-...):
// 20 = diwheel, 10 = mecanum. Pairs on different channels or of different
// types can't see each other.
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
  uint16_t batt_mV;
  uint8_t  flags;           // bit0 driver fault, bit1 low-voltage cutoff, bit2 slow mode
};
// -------------------------------------------------------

// Pins
const int PIN_SLP = 9, PIN_FLT = 10;
const int PIN_SERVO1 = 41;
const int PIN_SERVO2 = 40;
const int PIN_VBAT = 1;             // ADC1_CH0
const int STATUS_RGB_PIN = 48;     // onboard RGB LED: 48 on DevKitC-1 v1.0, 38 on v1.1

// Motor settings
const uint32_t MOTOR_PWM_HZ   = 20000;   // above hearing range
const uint8_t  MOTOR_PWM_BITS = 10;
const uint32_t PWM_MAX        = (1 << MOTOR_PWM_BITS) - 1;
const float MOTOR_NOMINAL_V   = 6.0f;    // TT motors are rated 3-6 V: average voltage is held at 6 V
const float RAMP_PER_SEC      = 1.0f / 0.15f;   // 0 -> full speed in 150 ms
const float SLOW_MODE_SCALE   = 0.5f;
const float TURN_SCALE        = 0.7f;    // full stick X = 70 % turn rate; 1.0 = full spin on the spot

// Servo settings. Each servo has its own pulse range and travel, so angles
// in the code are real degrees for that servo.
const uint32_t SERVO_HZ = 50;
const uint8_t  SERVO_BITS = 14;

struct ServoCfg {
  int   pin;
  int   minUs, maxUs;   // pulse width at 0 deg and at full travel
  float rangeDeg;       // full travel
};
// Set these to match the servos you fit (see each servo's datasheet).
// Defaults: servo 1 a standard 180 deg servo, servo 2 a 270 deg servo.
const ServoCfg SERVO1 = {PIN_SERVO1, 600, 2400, 180.0f};
const ServoCfg SERVO2 = {PIN_SERVO2, 500, 2500, 270.0f};

// Servo 1 positions in degrees, 0 to SERVO1.rangeDeg. Button 1 toggles between them;
// it starts at A.
const float SERVO1_POS_A = 30.0f;
const float SERVO1_POS_B = 150.0f;

// Servo 2 positions in degrees, 0 to SERVO2.rangeDeg. Tune these to your
// mechanism. Servo 2 goes to A at power-up, so set A to a safe,
// resting position.
const float SERVO2_POS_A = 30.0f;
const float SERVO2_POS_B = 150.0f;

// Battery / link
const float DIVIDER_RATIO = (100.0f + 33.0f) / 33.0f;   // 4.03
const float CUTOFF_V = 6.4f;                            // 3.2 V per cell
const uint32_t CUTOFF_HOLD_MS  = 2000;
const uint32_t LINK_TIMEOUT_MS = 250;
const uint32_t TELEM_INTERVAL_MS = 200;

// LEDC channels fixed so each frequency gets its own timer:
// ch0-1 (timer 0) motors at 20 kHz, ch4-5 (timer 2) servos at 50 Hz.
// Same channels as the mecanum robot.
struct Motor {
  const char* name;
  int pwmPin, dirPin, channel;
  bool invert;          // right side is mirrored; flip either wheel if it runs backwards
  float current = 0;    // ramped command, -1..1
};

Motor motors[2] = {
  {"L", 4, 5, 0, false},
  {"R", 6, 7, 1, true},
};
enum { LEFT, RIGHT };

// PWM + DIR on the DRV8833:
//   forward: DIR low,  PWM duty = speed          (drive / coast)
//   reverse: DIR high, PWM duty = 100 % - speed  (drive / brake)
void writeMotor(const Motor& m, float cmd) {
  if (m.invert) cmd = -cmd;
  cmd = constrain(cmd, -1.0f, 1.0f);
  uint32_t d = (uint32_t)lroundf(fabsf(cmd) * PWM_MAX);
  if (cmd >= 0) {
    digitalWrite(m.dirPin, LOW);
    ledcWrite(m.pwmPin, d);
  } else {
    digitalWrite(m.dirPin, HIGH);
    ledcWrite(m.pwmPin, PWM_MAX - d);
  }
}

void stopAllMotors() {
  for (auto& m : motors) { m.current = 0; writeMotor(m, 0); }
}

void writeServo(const ServoCfg& sv, float deg) {
  deg = constrain(deg, 0.0f, sv.rangeDeg);
  float us = sv.minUs + (sv.maxUs - sv.minUs) * deg / sv.rangeDeg;
  ledcWrite(sv.pin, (uint32_t)(us / 20000.0f * (1 << SERVO_BITS)));
}

// ---------------- BLE ----------------
static portMUX_TYPE pktMux = portMUX_INITIALIZER_UNLOCKED;
static ControlPacket latest = {};
static uint32_t lastPacketMs = 0;
static bool havePacket = false;
static NimBLEServer* server = nullptr;
static NimBLECharacteristic* telemChr = nullptr;

class CtrlCB : public NimBLECharacteristicCallbacks {
  void onWrite(NimBLECharacteristic* c, NimBLEConnInfo& info) override {
    NimBLEAttValue v = c->getValue();
    if (v.length() < sizeof(ControlPacket)) return;
    if (v.data()[0] != CHANNEL) {             // a transmitter from another pair
      Serial.println("Packet from wrong channel, disconnecting it");
      server->disconnect(info.getConnHandle());
      return;
    }
    portENTER_CRITICAL(&pktMux);
    memcpy(&latest, v.data(), sizeof latest);
    lastPacketMs = millis();
    havePacket = true;
    portEXIT_CRITICAL(&pktMux);
  }
} ctrlCB;

class ServerCB : public NimBLEServerCallbacks {
  void onConnect(NimBLEServer* s, NimBLEConnInfo& info) override {
    s->updateConnParams(info.getConnHandle(), 6, 12, 0, 200);   // 7.5-15 ms, 2 s timeout
    Serial.println("Transmitter connected");
  }
  void onDisconnect(NimBLEServer* s, NimBLEConnInfo& info, int reason) override {
    Serial.printf("Transmitter disconnected (reason %d)\n", reason);
    NimBLEDevice::startAdvertising();
  }
} serverCB;

// ---------------- Status LED ----------------
void setStatus(uint8_t r, uint8_t g, uint8_t b) {
  static uint32_t last = 0xFFFFFFFF;
  uint32_t c = (r << 16) | (g << 8) | b;
  if (c == last) return;
  last = c;
  rgbLedWrite(STATUS_RGB_PIN, r, g, b);
}

// Zero readings (a failed or blocked ADC read) are dropped instead of averaged in.
// Returns -1 if every sample failed; the caller then keeps the last value.
float readBatteryV() {
  uint32_t mv = 0;
  int good = 0;
  for (int i = 0; i < 8; i++) {
    uint32_t r = analogReadMilliVolts(PIN_VBAT);
    if (r > 50) { mv += r; good++; }
  }
  if (good == 0) return -1.0f;
  return (mv / (float)good) / 1000.0f * DIVIDER_RATIO;
}

// ---------------- State ----------------
float battV = 0;
bool cutoffLatched = false;
uint32_t lowSince = 0;
bool slowMode = false;
float servo1Deg = SERVO1_POS_A, servo2Deg = SERVO2_POS_A;
bool servo1AtB = false;
bool servo2AtB = false;
uint8_t prevButtons = 0;

void setup() {
  Serial.begin(115200);

  pinMode(PIN_SLP, OUTPUT);
  digitalWrite(PIN_SLP, LOW);                 // driver asleep until the link is up
  pinMode(PIN_FLT, INPUT_PULLUP);

  for (auto& m : motors) {
    pinMode(m.dirPin, OUTPUT);
    digitalWrite(m.dirPin, LOW);
    if (!ledcAttachChannel(m.pwmPin, MOTOR_PWM_HZ, MOTOR_PWM_BITS, m.channel))
      Serial.printf("PWM setup failed on %s\n", m.name);
  }
  stopAllMotors();

  ledcAttachChannel(PIN_SERVO1, SERVO_HZ, SERVO_BITS, 4);
  writeServo(SERVO1, servo1Deg);
  ledcAttachChannel(PIN_SERVO2, SERVO_HZ, SERVO_BITS, 5);
  writeServo(SERVO2, servo2Deg);

  analogReadResolution(12);
  battV = max(0.0f, readBatteryV());

  for (int i = 0; i < CHANNEL; i++) {       // blink the channel number
    rgbLedWrite(STATUS_RGB_PIN, 20, 20, 20); delay(200);
    rgbLedWrite(STATUS_RGB_PIN, 0, 0, 0);    delay(200);
  }

  char name[20];
  snprintf(name, sizeof name, "DiwheelBot-%02d", CHANNEL);
  char uuid[40];
  snprintf(uuid, sizeof uuid, "6c1e%04x-4f2b-4b8e-9d3a-6a2f1c7e5b10", SERVICE_BASE + CHANNEL);
  SERVICE_UUID = NimBLEUUID(uuid);
  NimBLEDevice::init(name);
  server = NimBLEDevice::createServer();
  server->setCallbacks(&serverCB, false);

  NimBLEService* svc = server->createService(SERVICE_UUID);
  NimBLECharacteristic* ctrl = svc->createCharacteristic(
      CTRL_UUID, NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR);
  ctrl->setCallbacks(&ctrlCB);
  telemChr = svc->createCharacteristic(
      TELEM_UUID, NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);

  NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
  adv->addServiceUUID(SERVICE_UUID);
  adv->start();

  Serial.printf("Diwheel robot ready on channel %d, advertising\n", CHANNEL);
}

void handleButtons(uint8_t btn) {
  uint8_t pressed = btn & ~prevButtons;       // rising edges only
  prevButtons = btn;
  if (pressed & 0x01) {                      // Button 1: servo 1
    servo1AtB = !servo1AtB;
    servo1Deg = servo1AtB ? SERVO1_POS_B : SERVO1_POS_A;
  }
  if (pressed & 0x02) {                      // Button 2: servo 2
    servo2AtB = !servo2AtB;
    servo2Deg = servo2AtB ? SERVO2_POS_B : SERVO2_POS_A;
  }
  if (pressed & 0x04) {                      // Stick press: slow mode
    slowMode = !slowMode;
    Serial.printf("Slow mode %s\n", slowMode ? "on" : "off");
  }
}

void loop() {
  static uint32_t lastUs = micros();
  uint32_t nowUs = micros();
  float dt = (nowUs - lastUs) / 1e6f;
  lastUs = nowUs;
  uint32_t now = millis();

  // Latest packet
  ControlPacket p;
  uint32_t pktTime;
  bool have;
  portENTER_CRITICAL(&pktMux);
  p = latest; pktTime = lastPacketMs; have = havePacket;
  portEXIT_CRITICAL(&pktMux);
  bool linkFresh = have && (now - pktTime < LINK_TIMEOUT_MS);

  // Battery, smoothed, with latched cutoff
  static uint32_t lastBatt = 0;
  if (now - lastBatt >= 50) {
    lastBatt = now;
    float v = readBatteryV();
    if (v >= 0) battV = battV * 0.9f + v * 0.1f;
    if (battV > 3.0f && battV < CUTOFF_V) {           // below 3 V = no battery (USB only)
      if (!lowSince) lowSince = now;
      if (now - lowSince > CUTOFF_HOLD_MS && !cutoffLatched) {
        cutoffLatched = true;
        Serial.println("Battery cutoff: motors disabled until power cycle");
      }
    } else {
      lowSince = 0;
    }
  }

  bool fault = digitalRead(PIN_FLT) == LOW;
  bool driveEnabled = linkFresh && !cutoffLatched;
  digitalWrite(PIN_SLP, driveEnabled ? HIGH : LOW);

  if (!driveEnabled) {
    stopAllMotors();
    if (!linkFresh) prevButtons = 0;
  } else {
    handleButtons(p.buttons);

    // Arcade mix: stick Y drives, stick X turns
    float y = p.ly / 100.0f, x = p.lx / 100.0f * TURN_SCALE;
    float target[2];
    target[LEFT]  = y + x;
    target[RIGHT] = y - x;
    float biggest = 1.0f;
    for (float t : target) biggest = max(biggest, fabsf(t));

    // Hold the average motor voltage at 6 V whatever the battery reads
    float scale = (battV > 3.0f) ? min(1.0f, MOTOR_NOMINAL_V / battV) : 1.0f;
    if (slowMode) scale *= SLOW_MODE_SCALE;

    float step = RAMP_PER_SEC * dt;
    for (int i = 0; i < 2; i++) {
      float goal = target[i] / biggest * scale;
      motors[i].current += constrain(goal - motors[i].current, -step, step);
      writeMotor(motors[i], motors[i].current);
    }

  }
  writeServo(SERVO1, servo1Deg);
  writeServo(SERVO2, servo2Deg);

  // Telemetry to the transmitter
  static uint32_t lastTelem = 0;
  if (server->getConnectedCount() > 0 && now - lastTelem >= TELEM_INTERVAL_MS) {
    lastTelem = now;
    TelemetryPacket t;
    t.channel = CHANNEL;
    t.batt_mV = (uint16_t)(battV * 1000.0f);
    t.flags = (fault ? 0x01 : 0) | (cutoffLatched ? 0x02 : 0) | (slowMode ? 0x04 : 0);
    telemChr->setValue((uint8_t*)&t, sizeof t);
    telemChr->notify();
  }

  // Onboard RGB: red = cutoff, yellow = driver fault, green = linked, blue blink = waiting
  if (cutoffLatched)   setStatus(20, 0, 0);
  else if (fault)      setStatus(20, 12, 0);
  else if (linkFresh)  setStatus(0, 20, 0);
  else                 setStatus(0, 0, (now % 1000) < 500 ? 20 : 0);

  static uint32_t lastPrint = 0;
  if (now - lastPrint >= 1000) {
    lastPrint = now;
    Serial.printf("batt %.2f V | link %s | slow %d | fault %d | L %.2f R %.2f | s1 %.0f s2 %.0f\n",
                  battV, linkFresh ? "ok" : "lost", slowMode, fault,
                  motors[LEFT].current, motors[RIGHT].current,
                  servo1Deg, servo2Deg);
  }

  delay(2);
}
