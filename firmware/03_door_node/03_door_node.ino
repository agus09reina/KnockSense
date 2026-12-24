// KnockSense - Step 3: door node (Arduino UNO R4 WiFi + ADXL345)
//  1. Reads the accelerometer at 200 Hz.
//  2. When the vibration exceeds the trigger threshold, stores 1 s around the event.
//  3. Computes 16 features and runs the neural network ON THE BOARD (Edge AI).
//  4. Shows the result on the LED matrix and sends it over Bluetooth LE to the gateway.
//  Serial output:  W,... (raw window)   and   R,<test label>,<class>,<prob>,<peak>,<count>
//  The test label (k/d/b) is set by typing in the Serial Monitor, as in step 2.

#include <Wire.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_ADXL345_U.h>
#include <ArduinoBLE.h>
#include "Arduino_LED_Matrix.h"
#include "knock_features.h"
#include "knock_model.h"

Adafruit_ADXL345_Unified accel = Adafruit_ADXL345_Unified(12345);
ArduinoLEDMatrix matrix;

BLEService knockService("19b10000-e8f2-537e-4f6c-d104768a1214");
BLEStringCharacteristic eventChar("19b10001-e8f2-537e-4f6c-d104768a1214", BLERead | BLENotify, 48);

const unsigned long PERIOD_US = 1000000UL / KS_FS;
const float TRIGGER = 1.5;            // m/s^2
const unsigned long HOLDOFF_MS = 1200;

float buf[KS_WINDOW][3], window_[KS_WINDOW][3];
int head = 0, remaining = -1, count = 0;
float mean[3] = {0, 0, 9.8};
char label = 'k';
unsigned long nextSample = 0, blockedUntil = 0, ledOffAt = 0, lastPoll = 0;

uint8_t icon[8][12];
void draw(char type) {
  memset(icon, 0, sizeof(icon));
  if (type == 'k') {            // knocking hand
    const char* p[8] = {"....##......","...####.....","..######....","..#######...","..########..","...#######..","....#####...","....#####..."};
    for (int y = 0; y < 8; y++) for (int x = 0; x < 12; x++) icon[y][x] = p[y][x] == '#';
  } else if (type == 'd') {     // door
    for (int y = 0; y < 8; y++) { icon[y][4] = icon[y][8] = 1; }
    for (int x = 4; x <= 8; x++) icon[0][x] = 1;
    icon[4][7] = 1;
  } else if (type == 'b') {     // small dot
    icon[3][5] = icon[3][6] = icon[4][5] = icon[4][6] = 1;
  }
  matrix.renderBitmap(icon, 8, 12);
}

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 3000) {}
  matrix.begin(); draw(0);
  Wire.begin(); Wire.setClock(400000);
  if (!accel.begin()) { Serial.println("ERROR: ADXL345 not found"); while (true) delay(500); }
  accel.setRange(ADXL345_RANGE_16_G);
  accel.setDataRate(ADXL345_DATARATE_400_HZ);

  if (!BLE.begin()) { Serial.println("ERROR: Bluetooth did not start"); }
  else {
    BLE.setLocalName("KnockSense");
    BLE.setAdvertisedService(knockService);
    knockService.addCharacteristic(eventChar);
    BLE.addService(knockService);
    eventChar.writeValue("start");
    BLE.advertise();
  }
  Serial.println("# KnockSense node ready. Test label: k");
  nextSample = micros();
}

void classify() {
  float f[N_FEAT], p[N_CLS];
  ks_features(window_, f);
  int c = ks_predict(f, FEAT_MEAN, FEAT_SCALE, KS_W1, KS_B1, KS_W2, KS_B2, p);
  count++;
  // raw window (for testing and analysis)
  Serial.print("W,"); Serial.print(label); Serial.print(','); Serial.print(count);
  for (int i = 0; i < KS_WINDOW; i++) for (int a = 0; a < 3; a++) { Serial.print(','); Serial.print(window_[i][a], 2); }
  Serial.println();
  // model result: class,probability,peak,count
  char msg[48];
  snprintf(msg, sizeof(msg), "%s,%.2f,%.1f,%d", CLASSES[c], p[c], f[0], count);
  Serial.print("R,"); Serial.print(label); Serial.print(','); Serial.println(msg);
  eventChar.writeValue(msg);
  char type = (strcmp(CLASSES[c], "knock") == 0) ? 'k' : (strcmp(CLASSES[c], "door") == 0) ? 'd' : 'b';
  draw(type); ledOffAt = millis() + 3000;
}

void loop() {
  while (Serial.available()) {
    char ch = Serial.read();
    if (ch == 'k' || ch == 'd' || ch == 'b') { label = ch; Serial.print("# label = "); Serial.println(ch); }
  }
  if (remaining < 0 && millis() - lastPoll > 20) { BLE.poll(); lastPoll = millis(); }
  if (ledOffAt && millis() > ledOffAt) { draw(0); ledOffAt = 0; }

  if ((long)(micros() - nextSample) < 0) return;
  nextSample += PERIOD_US;
  if ((long)(micros() - nextSample) > 50000) nextSample = micros();   // resync if far behind

  sensors_event_t e; accel.getEvent(&e);
  float v[3] = { e.acceleration.x, e.acceleration.y, e.acceleration.z };
  float dev = 0;
  for (int a = 0; a < 3; a++) {
    buf[head][a] = v[a];
    dev += fabsf(v[a] - mean[a]);
    if (remaining < 0) mean[a] = 0.995f * mean[a] + 0.005f * v[a];
  }
  head = (head + 1) % KS_WINDOW;

  if (remaining < 0 && dev > TRIGGER && millis() > blockedUntil) {
    remaining = KS_WINDOW - KS_PRE;
  } else if (remaining > 0 && --remaining == 0) {
    for (int n = 0; n < KS_WINDOW; n++) { int i = (head + n) % KS_WINDOW; for (int a = 0; a < 3; a++) window_[n][a] = buf[i][a]; }
    classify();
    remaining = -1;
    blockedUntil = millis() + HOLDOFF_MS;
  }
}
