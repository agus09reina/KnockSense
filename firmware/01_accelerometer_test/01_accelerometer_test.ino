// KnockSense - Step 1: ADXL345 accelerometer test on the Arduino UNO R4 WiFi
// Wiring (Grove to male jumper cable):
//   black -> GND | red -> 5V | white -> SDA | yellow -> SCL
// Open Tools > Serial Plotter (115200 baud) and tap the sensor.

#include <Wire.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_ADXL345_U.h>

Adafruit_ADXL345_Unified accel = Adafruit_ADXL345_Unified(12345);

const unsigned long PERIOD_US = 5000;   // 200 samples per second
unsigned long nextSample = 0;

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 3000) {}
  Wire.begin();
  Wire.setClock(400000);                 // fast I2C
  if (!accel.begin()) {
    Serial.println("ERROR: ADXL345 not found. Check the wiring.");
    while (true) { delay(500); }
  }
  accel.setRange(ADXL345_RANGE_16_G);
  accel.setDataRate(ADXL345_DATARATE_400_HZ);
  Serial.println("x,y,z");
  nextSample = micros();
}

void loop() {
  if ((long)(micros() - nextSample) >= 0) {
    nextSample += PERIOD_US;
    sensors_event_t e;
    accel.getEvent(&e);                  // m/s^2
    Serial.print(e.acceleration.x, 3); Serial.print(',');
    Serial.print(e.acceleration.y, 3); Serial.print(',');
    Serial.println(e.acceleration.z, 3);
  }
}
