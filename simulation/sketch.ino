// KnockSense - Wokwi circuit simulation (wiring + sensor reading + event trigger)
// Wokwi has no UNO R4 WiFi or ADXL345, so this uses an Arduino Uno and an MPU6050,
// which is also a 3-axis I2C accelerometer wired in the same way (VCC, GND, SDA, SCL).
// Move the MPU6050 acceleration sliders during the simulation to create an "event".
// Green LED = idle, red LED = vibration event detected (the real node then runs the
// Edge AI model and sends the result over BLE to the gateway).
#include <Wire.h>

const uint8_t MPU = 0x68;
const int LED_IDLE = 8, LED_EVENT = 9;
const float TRIGGER = 1.5;        // m/s2, same trigger as the real door node
const float G = 9.81;
float mean[3] = {0, 0, 0};
bool first = true;

void readAccel(float a[3]) {
  Wire.beginTransmission(MPU); Wire.write(0x3B); Wire.endTransmission(false);
  Wire.requestFrom(MPU, (uint8_t)6);
  for (int i = 0; i < 3; i++) {
    int16_t raw = (Wire.read() << 8) | Wire.read();
    a[i] = raw / 16384.0 * G;     // +-2 g range -> m/s2
  }
}

void setup() {
  Serial.begin(115200);
  Wire.begin();
  Wire.beginTransmission(MPU); Wire.write(0x6B); Wire.write(0); Wire.endTransmission();  // wake up
  pinMode(LED_IDLE, OUTPUT); pinMode(LED_EVENT, OUTPUT);
  Serial.println("KnockSense simulation ready");
}

void loop() {
  float a[3];
  readAccel(a);
  if (first) { for (int i = 0; i < 3; i++) mean[i] = a[i]; first = false; }
  float dev = 0;
  for (int i = 0; i < 3; i++) dev += fabs(a[i] - mean[i]);   // L1 deviation from the resting position
  if (dev > TRIGGER) {
    digitalWrite(LED_EVENT, HIGH); digitalWrite(LED_IDLE, LOW);
    Serial.print("Event detected, deviation = "); Serial.print(dev, 2); Serial.println(" m/s2");
    delay(1200);                   // holdoff, like the real node
  } else {
    digitalWrite(LED_EVENT, LOW); digitalWrite(LED_IDLE, HIGH);
  }
  for (int i = 0; i < 3; i++) mean[i] = 0.98 * mean[i] + 0.02 * a[i];   // slow running mean
  delay(5);                        // ~200 Hz
}
