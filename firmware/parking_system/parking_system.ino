// Parking system: ESP32-S3 + 6 IR sensors + SG90 gate + 16x2 I2C LCD + website over Wi-Fi
#include <Wire.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <LiquidCrystal_I2C.h>
#include "wifi_secrets.h"                 // put your Wi-Fi name and password in this file
#include "page.h"                         // the website, gzip-compressed

const int ENTRY_PIN = 10;                 // IR sensor before the gate
const int EXIT_PIN = 3;                   // IR sensor after the gate (parking side)
const int SLOT_PINS[] = {4, 6, 18, 15};   // parking slots 1 to 4
const int SLOTS = 4;
const int SERVO_PIN = 13;
const int SDA_PIN = 11;
const int SCL_PIN = 12;

const int CLOSED_US = 1000;               // servo pulse widths: adjust to fit your gate arm
const int OPEN_US = 2000;
const unsigned long CLOSE_DELAY_MS = 1000;  // after the car has passed the second sensor
const unsigned long GIVE_UP_MS = 15000;     // close anyway if the car never reaches it

LiquidCrystal_I2C lcd(0x27, 16, 2);       // if the screen stays blank, try 0x3F
WebServer server(80);

bool slotTaken[SLOTS];                    // a car is in the slot
bool slotReserved[SLOTS];                 // booked on the website; shown as full
int freeSlots = SLOTS;
bool gateOpen = false;
bool heldByWeb = false;                   // opened by the website's button: stays open until Close
bool passed = false;                      // has the car reached the second sensor?
int secondPin;                            // the sensor the car has to pass
unsigned long lastSeen = 0;

char msgTop[17] = "", msgBottom[17] = ""; // temporary LCD message
unsigned long msgStart = 0, msgFor = 0;

bool detected(int pin) { return digitalRead(pin) == LOW; }  // IR modules pull LOW on an object

// An empty bottom line keeps the slot status visible.
void showMessage(const char *top, const char *bottom = "", unsigned long ms = 3000) {
  snprintf(msgTop, sizeof(msgTop), "%-16.16s", top);
  snprintf(msgBottom, sizeof(msgBottom), bottom[0] ? "%-16.16s" : "%s", bottom);
  msgStart = millis();
  msgFor = ms;
}

void moveGate(bool open) {
  gateOpen = open;
  // 50 Hz = 20000 us period, 14-bit duty
  ledcWrite(SERVO_PIN, (open ? OPEN_US : CLOSED_US) * 16384UL / 20000);
}

void openForCar(int pinToPass) {
  secondPin = pinToPass;
  passed = false;
  lastSeen = millis();
  moveGate(true);
}

void sendStatus() {
  char json[128];
  snprintf(json, sizeof(json), "{\"slots\":[%d,%d,%d,%d],\"reserved\":[%d,%d,%d,%d],\"gate\":\"%s\"}",
           slotTaken[0], slotTaken[1], slotTaken[2], slotTaken[3],
           slotReserved[0], slotReserved[1], slotReserved[2], slotReserved[3], gateOpen ? "OPEN" : "CLOSED");
  server.send(200, "application/json", json);
}

void setupWeb() {
  server.enableCORS(true);                // lets the website file on your PC talk to the board
  server.on("/", []() {
    server.sendHeader("Content-Encoding", "gzip");
    server.send_P(200, "text/html", (const char *)PAGE_GZ, PAGE_GZ_LEN);
  });
  server.on("/status", sendStatus);
  server.on("/reserve", HTTP_POST, []() {
    int i = server.arg("slot").toInt() - 1;
    if (i < 0 || i >= SLOTS) { server.send(400, "text/plain", "bad slot"); return; }
    if (slotTaken[i] || slotReserved[i]) { server.send(409, "text/plain", "slot not free"); return; }
    slotReserved[i] = true;
    showMessage("Slot reserved");
    sendStatus();
  });
  server.on("/open", HTTP_POST, []() {
    if (server.hasArg("car")) {           // QR pass: behave like an arriving car
      heldByWeb = false;
      openForCar(EXIT_PIN);
      showMessage("QR pass OK");
    } else {
      heldByWeb = true;
      moveGate(true);
      showMessage("Opened from web");
    }
    sendStatus();
  });
  server.on("/close", HTTP_POST, []() {
    if (detected(ENTRY_PIN) || detected(EXIT_PIN)) {  // never close on a car
      server.send(409, "text/plain", "car at gate");
      return;
    }
    heldByWeb = false;
    moveGate(false);
    showMessage("Closed from web");
    sendStatus();
  });
  server.begin();
}

void setup() {
  Serial.begin(115200);
#if ARDUINO_USB_CDC_ON_BOOT
  Serial.setTxTimeoutMs(0);               // never stall the gate when nothing is reading USB
#endif
  // pull-up so a loose wire reads "nothing there" instead of random noise
  pinMode(ENTRY_PIN, INPUT_PULLUP);
  pinMode(EXIT_PIN, INPUT_PULLUP);
  for (int pin : SLOT_PINS) pinMode(pin, INPUT_PULLUP);

  ledcAttach(SERVO_PIN, 50, 14);
  moveGate(false);

  Wire.begin(SDA_PIN, SCL_PIN);
  lcd.init();
  lcd.backlight();
  showMessage("Smart Parking", WIFI_SSID[0] ? "Connecting WiFi" : "No WiFi set", 3000);

  if (WIFI_SSID[0]) {                     // parking keeps working even if Wi-Fi never connects
    WiFi.mode(WIFI_STA);
    // Why it failed, for the Serial Monitor: 201 = network not found, 15 or 202 = wrong password
    WiFi.onEvent([](WiFiEvent_t, WiFiEventInfo_t info) {
      Serial.printf("wifi failed, reason=%d\n", info.wifi_sta_disconnected.reason);
    }, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
    WiFi.begin(WIFI_SSID, WIFI_PASS);
    WiFi.setSleep(false);                 // power saving makes the website very slow
    setupWeb();
  }
}

void loop() {
  static bool announced = false;
  if (WiFi.status() == WL_CONNECTED) {
    if (!announced) {
      announced = true;
      MDNS.begin("smartpark");            // http://smartpark.local
      showMessage("Website address:", WiFi.localIP().toString().c_str(), 10000);
    }
    server.handleClient();
  }

  freeSlots = 0;
  char slotLine[17];                      // "1:X 2:- 3:- 4:X "  (X = taken)
  for (int i = 0; i < SLOTS; i++) {
    bool car = detected(SLOT_PINS[i]);
    if (slotTaken[i] && !car) slotReserved[i] = false;  // the car left: reservation used up
    slotTaken[i] = car;
    bool full = car || slotReserved[i];
    if (!full) freeSlots++;
    snprintf(slotLine + i * 4, 5, "%d:%c ", i + 1, full ? 'X' : '-');
  }

  // Cars can always leave; they can only enter if a slot is free.
  bool entering = detected(ENTRY_PIN);
  bool leaving = detected(EXIT_PIN);
  if (!gateOpen && (leaving || (entering && freeSlots > 0))) {
    heldByWeb = false;
    openForCar(leaving ? ENTRY_PIN : EXIT_PIN);
    showMessage(leaving ? "Goodbye!" : "Welcome!");
  } else if (!gateOpen && entering) {
    showMessage("Sorry, lot full");
  }

  // Close once the car has reached the second sensor and both are clear again.
  if (gateOpen && !heldByWeb) {
    if (detected(secondPin)) passed = true;
    if (entering || leaving) lastSeen = millis();
    else if (millis() - lastSeen > (passed ? CLOSE_DELAY_MS : GIVE_UP_MS)) moveGate(false);
  }

  bool showing = millis() - msgStart < msgFor;
  char topLine[17];
  if (freeSlots > 0) snprintf(topLine, sizeof(topLine), "Free slots: %d/%d ", freeSlots, SLOTS);
  else snprintf(topLine, sizeof(topLine), "PARKING FULL    ");

  lcd.setCursor(0, 0);
  lcd.print(showing ? msgTop : topLine);
  lcd.setCursor(0, 1);
  lcd.print(showing && msgBottom[0] ? msgBottom : slotLine);

  // Test output once a second, shown in the Serial Monitor at 115200 baud.
  static unsigned long lastReport = 0;
  if (millis() - lastReport >= 1000) {
    lastReport = millis();
    Wire.beginTransmission(0x27);
    bool lcdFound = Wire.endTransmission() == 0;
    Serial.printf("lcd@0x27=%d before=%d after=%d slots=%s gate=%s wifi=%d ip=%s\n",
                  lcdFound, entering, leaving, slotLine, gateOpen ? "open" : "closed", (int)WiFi.status(),
                  WiFi.localIP().toString().c_str());
  }
  delay(50);
}
