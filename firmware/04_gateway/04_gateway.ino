// KnockSense - Step 4: gateway (Arduino Nano ESP32)
//  - Connects over Bluetooth LE (M2M) to the door node and receives every event.
//  - Uploads it over WiFi to ThingSpeak (storage and charts).
//  - If it is a knock, sends a push notification to the phone (ntfy) and lights the RGB LED.
// Message from the node:  class,probability,peak,count   (e.g. "knock,0.97,14.3,12")
// Credentials live in arduino_secrets.h (NOT uploaded to GitHub).

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoBLE.h>
#include "arduino_secrets.h"

const char* SERVICE_UUID = "19b10000-e8f2-537e-4f6c-d104768a1214";
const char* CHAR_UUID    = "19b10001-e8f2-537e-4f6c-d104768a1214";
const unsigned long TS_INTERVAL = 16000;    // ThingSpeak free tier: 1 update every 15 s

BLEDevice node;
BLECharacteristic eventChar;
String pending = "";                        // latest event not yet uploaded
unsigned long lastUpload = 0, ledOffAt = 0;
int knocks = 0, doors = 0, backgrounds = 0;

void ledColor(bool r, bool g, bool b) {     // Nano ESP32 RGB LED (active low)
  digitalWrite(LED_RED, !r); digitalWrite(LED_GREEN, !g); digitalWrite(LED_BLUE, !b);
}

void connectWiFi() {
  if (WiFi.status() == WL_CONNECTED) return;
  Serial.print("Connecting to WiFi");
  WiFi.begin(SECRET_SSID, SECRET_PASS);
  for (int i = 0; i < 40 && WiFi.status() != WL_CONNECTED; i++) { delay(250); Serial.print('.'); }
  Serial.println(WiFi.status() == WL_CONNECTED ? " OK" : " FAILED");
}

void notifyPhone(float prob) {
  WiFiClientSecure client; client.setInsecure();
  HTTPClient http;
  String url = String("https://ntfy.sh/") + SECRET_NTFY_TOPIC;
  if (http.begin(client, url)) {
    http.addHeader("Title", "KnockSense");
    http.addHeader("Priority", "high");
    http.addHeader("Tags", "door,bell");
    int code = http.POST(String("Someone is knocking at the door (confidence ") + int(prob * 100) + "%)");
    Serial.print("ntfy -> "); Serial.println(code);
    http.end();
  }
}

void uploadThingSpeak(const String& msg) {
  int p1 = msg.indexOf(','), p2 = msg.indexOf(',', p1 + 1), p3 = msg.indexOf(',', p2 + 1);
  String cls = msg.substring(0, p1);
  int code = cls == "knock" ? 2 : cls == "door" ? 1 : 0;
  WiFiClient client; HTTPClient http;
  String url = String("http://api.thingspeak.com/update?api_key=") + SECRET_TS_KEY +
               "&field1=" + code + "&field2=" + msg.substring(p1 + 1, p2) + "&field3=" + msg.substring(p2 + 1, p3) +
               "&field4=" + knocks + "&field5=" + doors + "&field6=" + backgrounds;
  if (http.begin(client, url)) { int r = http.GET(); Serial.print("ThingSpeak -> "); Serial.println(r); http.end(); }
}

void handleEvent(const String& msg) {
  Serial.print("Event: "); Serial.println(msg);
  int p1 = msg.indexOf(','), p2 = msg.indexOf(',', p1 + 1);
  String cls = msg.substring(0, p1);
  float prob = msg.substring(p1 + 1, p2).toFloat();
  if (cls == "knock") { knocks++; ledColor(1, 0, 0); ledOffAt = millis() + 5000; connectWiFi(); notifyPhone(prob); }
  else if (cls == "door") { doors++; ledColor(0, 0, 1); ledOffAt = millis() + 1000; }
  else { backgrounds++; }
  // knocks have priority for the next ThingSpeak upload
  if (pending == "" || cls == "knock" || !pending.startsWith("knock")) pending = msg;
}

bool connectNode() {
  BLE.scanForUuid(SERVICE_UUID);
  unsigned long t0 = millis();
  while (millis() - t0 < 5000) {
    BLEDevice d = BLE.available();
    if (d) {
      BLE.stopScan();
      Serial.print("Node found: "); Serial.println(d.address());
      if (!d.connect()) { Serial.println("Connection failed"); return false; }
      if (!d.discoverAttributes()) { d.disconnect(); return false; }
      BLECharacteristic c = d.characteristic(CHAR_UUID);
      if (!c || !c.canSubscribe() || !c.subscribe()) { Serial.println("Subscription failed"); d.disconnect(); return false; }
      node = d; eventChar = c;
      Serial.println("Connected and subscribed to the KnockSense node");
      ledColor(0, 1, 0); ledOffAt = millis() + 1500;
      return true;
    }
  }
  BLE.stopScan();
  return false;
}

void setup() {
  Serial.begin(115200);
  pinMode(LED_RED, OUTPUT); pinMode(LED_GREEN, OUTPUT); pinMode(LED_BLUE, OUTPUT);
  ledColor(0, 0, 0);
  delay(1500);
  connectWiFi();
  if (!BLE.begin()) { Serial.println("ERROR: Bluetooth"); while (true) delay(500); }
  Serial.println("KnockSense gateway ready, searching for the node...");
}

void loop() {
  if (!node || !node.connected()) { ledColor(0, 0, 0); connectNode(); return; }
  BLE.poll();
  if (eventChar.valueUpdated()) {
    char txt[49]; int n = eventChar.valueLength(); if (n > 48) n = 48;
    memcpy(txt, eventChar.value(), n); txt[n] = 0;
    String msg(txt);
    if (msg != "start") handleEvent(msg);
  }
  if (pending != "" && millis() - lastUpload > TS_INTERVAL) {
    connectWiFi(); uploadThingSpeak(pending); pending = ""; lastUpload = millis();
  }
  if (ledOffAt && millis() > ledOffAt) { ledColor(0, 0, 0); ledOffAt = 0; }
}
