/*
  SimRX.ino  —  USB receiver for the Isaac Sim diwheel twin (BLE peripheral)
  Board : ESP32-S3-DevKitC-1-N16R8   (Arduino core "esp32" by Espressif, 3.x)
  Needs : NimBLE-Arduino by h2zero, version 2.x (Library Manager)

  What it does
    To a student's transmitter this board looks exactly like a DiwheelRX
    robot: same BLE service ID (6c1e20NN-...), same characteristics, same
    8-byte ControlPacket, same channel check, same telemetry back. The
    transmitter needs no changes at all.

    Instead of driving motors, it forwards every packet to the computer over
    USB serial, where isaac_sim_diwheel_control.py drives the simulated robot.
    All the robot's behaviour (arcade mix, ramp, slow mode, servos,
    link failsafe) lives in that script, copied from DiwheelRX.ino, so this
    sketch stays a simple bridge.

  Wiring
    None. Plug the board's COM USB-C port into the computer running Isaac Sim.

  Serial protocol, 115200 baud
    Board -> computer, every 20 ms (50 per second):
      P,<channel>,<connected>,<age_ms>,<seq>,<lx>,<ly>,<rx>,<ry>,<buttons>
        channel    this board's channel (1-99)
        connected  1 while a transmitter is connected over BLE, else 0
        age_ms     time since the last valid packet, capped at 9999
                   (9999 = no packet since this board started)
        seq..buttons  the latest ControlPacket, unchanged
    Lines starting with # are human-readable status; the script ignores them.

    Computer -> board, one command per line:
      F <n>          telemetry flags sent back to the transmitter
                     (bit0 driver fault, bit1 cutoff, bit2 slow mode)
      CH <n>         set the channel (1-99), save it, restart
      TYPE diwheel   answer diwheel transmitters (service 6c1e20NN), save, restart
      TYPE mecanum   answer mecanum transmitters (service 6c1e10NN), save, restart
      ?              print the current settings

  Channel
    Saved in flash, so it survives power-off. Set it from the Isaac Sim script
    (CHANNEL = n) or by typing "CH n" in the Serial Monitor with line ending
    set to Newline. DEFAULT_CHANNEL is only used the very first time.

  Status (onboard RGB LED)
    At power-up: blinks white = channel number.
    Blinking blue: waiting for a transmitter.  Green: transmitter connected
    and sending.  Yellow: connected but no packets for 250 ms.
*/

#include <NimBLEDevice.h>
#include <Preferences.h>

// ======================= DEFAULTS =======================
// Used only until a channel/type is set over serial; after that the saved
// values win.
#define DEFAULT_CHANNEL 1
const uint16_t DEFAULT_SERVICE_BASE = 0x2000;   // 0x2000 = diwheel, 0x1000 = mecanum
// =========================================================

// ---------------- Must match the transmitter ----------------
static NimBLEUUID SERVICE_UUID;
static const NimBLEUUID CTRL_UUID   ("6c1e0002-4f2b-4b8e-9d3a-6a2f1c7e5b10");
static const NimBLEUUID TELEM_UUID  ("6c1e0003-4f2b-4b8e-9d3a-6a2f1c7e5b10");

struct __attribute__((packed)) ControlPacket {
  uint8_t channel;          // must equal this board's channel or the packet is ignored
  uint8_t seq;
  int8_t  lx, ly, rx, ry;   // -100..100, +x = right, +y = forward
  uint8_t buttons;          // bit0 B1, bit1 B2, bit2 stick press
};

struct __attribute__((packed)) TelemetryPacket {
  uint8_t  channel;
  uint16_t batt_mV;
  uint8_t  flags;           // bit0 driver fault, bit1 low-voltage cutoff, bit2 slow mode
};
// -------------------------------------------------------------

// Settings
const int      STATUS_RGB_PIN     = 48;     // onboard RGB LED: 48 on DevKitC-1 v1.0, 38 on v1.1
const uint16_t SIM_BATT_MV        = 7400;   // a healthy 2S pack, so the TX red LED shows solid
const uint32_t REPORT_INTERVAL_MS = 20;     // P lines, 50 per second
const uint32_t TELEM_INTERVAL_MS  = 200;    // telemetry to the TX, 5 per second
const uint32_t STATUS_INTERVAL_MS = 2000;   // # status line
const uint32_t LINK_TIMEOUT_MS    = 250;    // only for the LED; the script does its own failsafe

// Saved settings
Preferences prefs;
uint8_t  channel = DEFAULT_CHANNEL;
uint16_t serviceBase = DEFAULT_SERVICE_BASE;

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
    if (v.data()[0] != channel) {             // a transmitter from another pair
      Serial.println("# Packet from wrong channel, disconnecting it");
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
    Serial.println("# Transmitter connected");
  }
  void onDisconnect(NimBLEServer* s, NimBLEConnInfo& info, int reason) override {
    Serial.printf("# Transmitter disconnected (reason %d)\n", reason);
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

// ---------------- Serial commands from the computer ----------------
volatile uint8_t telemFlags = 0;

const char* typeName(uint16_t base) {
  return base == 0x2000 ? "diwheel" : (base == 0x1000 ? "mecanum" : "custom");
}

void printSettings() {
  Serial.printf("# SimRX channel %d, type %s (service 6c1e%04x-...)\n",
                channel, typeName(serviceBase), serviceBase + channel);
}

void saveAndRestart() {
  prefs.putUChar("ch", channel);
  prefs.putUShort("base", serviceBase);
  printSettings();
  Serial.println("# Saved. Restarting...");
  Serial.flush();
  delay(100);
  ESP.restart();
}

void handleCommand(char* line) {
  while (*line == ' ') line++;
  if (line[0] == 'F' && line[1] == ' ') {
    telemFlags = (uint8_t)atoi(line + 2);
  } else if (strncmp(line, "CH ", 3) == 0) {
    int n = atoi(line + 3);
    if (n < 1 || n > 99) { Serial.println("# CH must be 1-99"); return; }
    if (n == channel) { printSettings(); return; }
    channel = n;
    saveAndRestart();
  } else if (strncmp(line, "TYPE ", 5) == 0) {
    uint16_t base;
    if (strcmp(line + 5, "diwheel") == 0)      base = 0x2000;
    else if (strcmp(line + 5, "mecanum") == 0) base = 0x1000;
    else { Serial.println("# TYPE must be diwheel or mecanum"); return; }
    if (base == serviceBase) { printSettings(); return; }
    serviceBase = base;
    saveAndRestart();
  } else if (line[0] == '?') {
    printSettings();
  } else if (line[0] != 0) {
    Serial.printf("# Unknown command: %s\n", line);
  }
}

void readSerialCommands() {
  static char buf[32];
  static uint8_t len = 0;
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\r') continue;
    if (c == '\n') {
      buf[len] = 0;
      handleCommand(buf);
      len = 0;
    } else if (len < sizeof(buf) - 1) {
      buf[len++] = c;
    } else {
      len = 0;                                // line too long: drop it
    }
  }
}

// ---------------- Main ----------------
void setup() {
  Serial.begin(115200);

  prefs.begin("simrx", false);
  channel = prefs.getUChar("ch", DEFAULT_CHANNEL);
  serviceBase = prefs.getUShort("base", DEFAULT_SERVICE_BASE);
  if (channel < 1 || channel > 99) channel = DEFAULT_CHANNEL;

  for (int i = 0; i < channel; i++) {         // blink the channel number
    rgbLedWrite(STATUS_RGB_PIN, 20, 20, 20); delay(200);
    rgbLedWrite(STATUS_RGB_PIN, 0, 0, 0);    delay(200);
  }

  char name[20];
  snprintf(name, sizeof name, "SimRX-%02d", channel);
  char uuid[40];
  snprintf(uuid, sizeof uuid, "6c1e%04x-4f2b-4b8e-9d3a-6a2f1c7e5b10", serviceBase + channel);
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

  Serial.println("# SimRX ready, advertising");
  printSettings();
}

void loop() {
  uint32_t now = millis();

  readSerialCommands();

  ControlPacket p;
  uint32_t pktTime;
  bool have;
  portENTER_CRITICAL(&pktMux);
  p = latest; pktTime = lastPacketMs; have = havePacket;
  portEXIT_CRITICAL(&pktMux);

  bool connected = server->getConnectedCount() > 0;
  uint32_t age = have ? (now - pktTime) : 9999;
  if (age > 9999) age = 9999;

  // Forward the latest packet to the computer
  static uint32_t lastReport = 0;
  if (now - lastReport >= REPORT_INTERVAL_MS) {
    lastReport = now;
    Serial.printf("P,%d,%d,%lu,%d,%d,%d,%d,%d,%d\n",
                  channel, connected ? 1 : 0, (unsigned long)age,
                  p.seq, p.lx, p.ly, p.rx, p.ry, p.buttons);
  }

  // Telemetry to the transmitter, so its red LED shows the link
  static uint32_t lastTelem = 0;
  if (connected && now - lastTelem >= TELEM_INTERVAL_MS) {
    lastTelem = now;
    TelemetryPacket t;
    t.channel = channel;
    t.batt_mV = SIM_BATT_MV;
    t.flags = telemFlags;
    telemChr->setValue((uint8_t*)&t, sizeof t);
    telemChr->notify();
  }

  static uint32_t lastStatus = 0;
  if (now - lastStatus >= STATUS_INTERVAL_MS) {
    lastStatus = now;
    printSettings();
  }

  // Onboard RGB: green = packets arriving, yellow = connected but silent, blue blink = waiting
  if (connected && age < LINK_TIMEOUT_MS) setStatus(0, 20, 0);
  else if (connected)                     setStatus(20, 12, 0);
  else                                    setStatus(0, 0, (now % 1000) < 500 ? 20 : 0);

  delay(2);
}
