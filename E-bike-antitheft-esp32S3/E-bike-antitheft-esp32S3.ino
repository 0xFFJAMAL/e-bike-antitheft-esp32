#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <NimBLEDevice.h>
#include <NimBLEHIDDevice.h>
#include <HIDTypes.h>
#include "secrets.h"

IPAddress apIP(192, 168, 4, 1);
IPAddress netMsk(255, 255, 255, 0);

const uint8_t PARKING_GATE_PIN = 23;
const uint8_t GREEN_LED        = 26;
const uint8_t RED_LED          = 27;
const bool PARKING_GATE_ACTIVE_HIGH = false;

WebServer webServer(80);
bool wifiClientConnected = false;
uint32_t lastWifiStateCheckMs = 0;
const uint32_t WIFI_STATE_CHECK_MS = 100;

static const char* BLE_DEVICE_NAME  = "Bike Music Remote";
static const char* BLE_MANUFACTURER = "Wh0SaintN0w";

const uint8_t BTN_VOL_UP   = 32;
const uint8_t BTN_VOL_DOWN = 33;
const uint8_t BTN_NEXT     = 25;
const uint8_t BTN_PREV     = 21;
const uint8_t BTN_PLAY     = 22;
const uint32_t DEBOUNCE_MS = 40;
const uint16_t CONSUMER_NEXT      = 0x00B5;
const uint16_t CONSUMER_PREV      = 0x00B6;
const uint16_t CONSUMER_PLAYPAUSE = 0x00CD;
const uint16_t CONSUMER_VOL_UP    = 0x00E9;
const uint16_t CONSUMER_VOL_DOWN  = 0x00EA;
const uint16_t APPEARANCE_HID_CONSUMER = 0x03C0;

NimBLEServer*         pServer      = nullptr;
NimBLEHIDDevice*      pHid         = nullptr;
NimBLECharacteristic* pInputReport = nullptr;
NimBLEAdvertising*    pAdvertising = nullptr;

bool bleConnected = false;

static uint8_t hidReportDescriptor[] = {
  0x05, 0x0C,       // USAGE_PAGE (Consumer)
  0x09, 0x01,       // USAGE (Consumer Control)
  0xA1, 0x01,       // COLLECTION (Application)
  0x85, 0x01,       //   REPORT_ID (1)
  0x19, 0x00,       //   USAGE_MINIMUM (0)
  0x2A, 0xFF, 0x03, //   USAGE_MAXIMUM (0x03FF)
  0x15, 0x00,       //   LOGICAL_MINIMUM (0)
  0x26, 0xFF, 0x03, //   LOGICAL_MAXIMUM (0x03FF)
  0x75, 0x10,       //   REPORT_SIZE (16)
  0x95, 0x01,       //   REPORT_COUNT (1)
  0x81, 0x00,       //   INPUT (Data,Array,Abs)
  0xC0              // END_COLLECTION
};

struct Button {
  uint8_t pin;
  bool lastReading;
  bool stableState;
  uint32_t lastChange;
};

Button btnVolUp   = { BTN_VOL_UP,   HIGH, HIGH, 0 };
Button btnVolDown = { BTN_VOL_DOWN, HIGH, HIGH, 0 };
Button btnNext    = { BTN_NEXT,     HIGH, HIGH, 0 };
Button btnPrev    = { BTN_PREV,     HIGH, HIGH, 0 };
Button btnPlay    = { BTN_PLAY,     HIGH, HIGH, 0 };

void parkingSet(bool allowMotor) {
  if (PARKING_GATE_ACTIVE_HIGH) {
    digitalWrite(PARKING_GATE_PIN, allowMotor ? HIGH : LOW);
  } else {
    digitalWrite(PARKING_GATE_PIN, allowMotor ? LOW : HIGH);
  }
}

void setLockIndicators(bool allowMotor) {
  digitalWrite(GREEN_LED, allowMotor ? HIGH : LOW);
  digitalWrite(RED_LED,   allowMotor ? LOW  : HIGH);
}

String statusPage() {
  const int wifiClients = WiFi.softAPgetStationNum();
  const bool allowMotor = (wifiClients > 0);

  String html = "<!doctype html><html><head>"
                "<meta name='viewport' content='width=device-width,initial-scale=1'/>"
                "<title>e-bike antitheft esp32</title></head><body>"
                "<h2>e-bike antitheft esp32</h2>";
  html += "<p>Wi-Fi clients: <b>" + String(wifiClients) + "</b></p>";
  html += "<p>Motor: <b>" + String(allowMotor ? "UNLOCKED" : "LOCKED") + "</b></p>";
  html += "<p>BLE remote: <b>" + String(bleConnected ? "CONNECTED" : "DISCONNECTED") + "</b></p>";
  html += "<p>Parking gate GPIO: <b>4</b></p>";
  html += "<p>Buzzer: <b>disabled / not used</b></p>";
  html += "</body></html>";
  return html;
}

void setupAntiTheft() {
  pinMode(PARKING_GATE_PIN, OUTPUT);
  parkingSet(false);

  pinMode(GREEN_LED, OUTPUT);
  pinMode(RED_LED, OUTPUT);
  setLockIndicators(false);

  WiFi.mode(WIFI_AP);
  WiFi.setSleep(false);
  WiFi.softAPConfig(apIP, apIP, netMsk);
  WiFi.softAP(WIFI_AP_SSID, WIFI_AP_PASSWORD, 1, false, 4);

  webServer.on("/", []() {
    webServer.send(200, "text/html", statusPage());
  });
  webServer.begin();

  Serial.print("Wi-Fi AP started: ");
  Serial.println(WIFI_AP_SSID);
  Serial.print("AP IP: ");
  Serial.println(WiFi.softAPIP());
}

void handleAntiTheft() {
  webServer.handleClient();

  const uint32_t now = millis();
  if (now - lastWifiStateCheckMs < WIFI_STATE_CHECK_MS) {
    return;
  }
  lastWifiStateCheckMs = now;

  const int connectedDevices = WiFi.softAPgetStationNum();

  if (connectedDevices > 0 && !wifiClientConnected) {
    wifiClientConnected = true;
    parkingSet(true);
    setLockIndicators(true);
    Serial.println("AntiTheft: Wi-Fi client connected, motor UNLOCKED");
  } else if (connectedDevices == 0 && wifiClientConnected) {
    wifiClientConnected = false;
    parkingSet(false);
    setLockIndicators(false);
    Serial.println("AntiTheft: no Wi-Fi clients, motor LOCKED");
  }
}

void initButton(Button& b) {
  pinMode(b.pin, INPUT_PULLUP);
  b.lastReading = digitalRead(b.pin);
  b.stableState = b.lastReading;
  b.lastChange  = millis();
}

bool pressedEvent(Button& b) {
  const bool reading = digitalRead(b.pin);

  if (reading != b.lastReading) {
    b.lastReading = reading;
    b.lastChange = millis();
  }

  if ((millis() - b.lastChange) > DEBOUNCE_MS) {
    if (reading != b.stableState) {
      b.stableState = reading;
      if (b.stableState == LOW) {
        return true;
      }
    }
  }

  return false;
}

class ServerCallbacks : public NimBLEServerCallbacks {
  void onConnect(NimBLEServer* s, NimBLEConnInfo& connInfo) override {
    bleConnected = true;
    Serial.print("BLE connected: ");
    Serial.println(connInfo.getAddress().toString().c_str());
  }

  void onDisconnect(NimBLEServer* s, NimBLEConnInfo& connInfo, int reason) override {
    bleConnected = false;
    Serial.print("BLE disconnected, reason = ");
    Serial.println(reason);

    NimBLEDevice::startAdvertising();
    Serial.println("BLE advertising restarted");
  }

  uint32_t onPassKeyDisplay() override {
    Serial.println("BLE passkey requested");
    return BLE_PASSKEY;
  }

  void onConfirmPassKey(NimBLEConnInfo& connInfo, uint32_t pass_key) override {
    Serial.print("Confirm BLE passkey: ");
    Serial.println(pass_key);
    NimBLEDevice::injectConfirmPasskey(connInfo, true);
  }

  void onAuthenticationComplete(NimBLEConnInfo& connInfo) override {
    if (!connInfo.isEncrypted()) {
      Serial.println("BLE authentication failed - disconnecting");
      NimBLEDevice::getServer()->disconnect(connInfo.getConnHandle());
      return;
    }

    Serial.println("BLE authentication complete, encrypted OK");
  }
};

void sendConsumer(uint16_t usage) {
  if (!bleConnected || pInputReport == nullptr) {
    return;
  }

  uint8_t report[2];
  report[0] = usage & 0xFF;
  report[1] = (usage >> 8) & 0xFF;

  pInputReport->setValue(report, sizeof(report));
  pInputReport->notify();

  delay(30);

  uint8_t releaseReport[2] = { 0x00, 0x00 };
  pInputReport->setValue(releaseReport, sizeof(releaseReport));
  pInputReport->notify();
}

void setupBleHid() {
  initButton(btnVolUp);
  initButton(btnVolDown);
  initButton(btnNext);
  initButton(btnPrev);
  initButton(btnPlay);

  NimBLEDevice::init(BLE_DEVICE_NAME);

  NimBLEDevice::setSecurityAuth(true, true, true);
  NimBLEDevice::setSecurityPasskey(BLE_PASSKEY);
  NimBLEDevice::setPower(ESP_PWR_LVL_P9);

  pServer = NimBLEDevice::createServer();
  pServer->setCallbacks(new ServerCallbacks());

  pHid = new NimBLEHIDDevice(pServer);
  pInputReport = pHid->getInputReport(1);
  pHid->setManufacturer(std::string(BLE_MANUFACTURER));
  pHid->setPnp(0x02, 0xE502, 0xA111, 0x0210);
  pHid->setHidInfo(0x00, 0x01);
  pHid->setReportMap(hidReportDescriptor, sizeof(hidReportDescriptor));
  pHid->startServices();
  pHid->setBatteryLevel(95);

  pAdvertising = NimBLEDevice::getAdvertising();
  pAdvertising->setAppearance(APPEARANCE_HID_CONSUMER);
  pAdvertising->addServiceUUID(pHid->getHidService()->getUUID());
  pAdvertising->start();

  Serial.println("BLE HID Consumer started");
  Serial.println("Pair from phone using the passkey configured in secrets.h");
}

void handleBleRemote() {
  static bool lastBleState = false;

  if (bleConnected != lastBleState) {
    lastBleState = bleConnected;
    Serial.println(bleConnected ? "BLE STATE: CONNECTED" : "BLE STATE: DISCONNECTED");
  }

  if (!bleConnected) {
    return;
  }

  if (pressedEvent(btnVolUp)) {
    Serial.println("BLE key: VOL+");
    sendConsumer(CONSUMER_VOL_UP);
  }

  if (pressedEvent(btnVolDown)) {
    Serial.println("BLE key: VOL-");
    sendConsumer(CONSUMER_VOL_DOWN);
  }

  if (pressedEvent(btnNext)) {
    Serial.println("BLE key: NEXT");
    sendConsumer(CONSUMER_NEXT);
  }

  if (pressedEvent(btnPrev)) {
    Serial.println("BLE key: PREV");
    sendConsumer(CONSUMER_PREV);
  }

  if (pressedEvent(btnPlay)) {
    Serial.println("BLE key: PLAY/PAUSE");
    sendConsumer(CONSUMER_PLAYPAUSE);
  }
}

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println();
  Serial.println("Starting ESP32-S3 firmware");
  Serial.println("ESP32-S3 safe GPIO mapping: parking gate=GPIO4, green=GPIO5, red=GPIO6");

  Serial.println("Init AntiTheft / parking...");
  setupAntiTheft();
  Serial.println("Init BLE HID...");
  setupBleHid();

  Serial.println("Firmware ready");
}

void loop() {
  handleAntiTheft();
  handleBleRemote();
  delay(5);
}
