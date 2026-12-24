// KnockSense - Step 2: training data capture
// Reads the ADXL345 at 200 Hz. When the vibration exceeds a threshold it stores
// a 1-second window (0.2 s before + 0.8 s after the trigger) and prints it on ONE line:
//   W,<label>,<count>,x0,y0,z0,x1,y1,z1,...
// The current label is changed by typing in the Serial Monitor:
//   k = knock   d = door (open/close)   b = background (other vibrations)

#include <Wire.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_ADXL345_U.h>

Adafruit_ADXL345_Unified accel = Adafruit_ADXL345_Unified(12345);

const int   FREQ_HZ   = 200;
const unsigned long PERIOD_US = 1000000UL / FREQ_HZ;
const int   WINDOW    = 200;          // 1 s
const int   PRE       = 40;           // 0.2 s before the trigger
const float THRESHOLD = 1.5;          // m/s^2 deviation from the running mean
const unsigned long HOLDOFF_MS = 1200;// dead time after each capture

float buf[WINDOW][3];
int   head = 0;                       // circular buffer position
float mean[3] = {0, 0, 9.8};
char  label = 'k';
int   count = 0;
unsigned long nextSample = 0, blockedUntil = 0;
int   remaining = -1;                 // samples still to record after the trigger

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 3000) {}
  Wire.begin(); Wire.setClock(400000);
  if (!accel.begin()) { Serial.println("ERROR: ADXL345 not found"); while (true) delay(500); }
  accel.setRange(ADXL345_RANGE_16_G);
  accel.setDataRate(ADXL345_DATARATE_400_HZ);
  Serial.println("# KnockSense capture. Initial label: k (knock)");
  nextSample = micros();
}

void printWindow() {
  count++;
  Serial.print("W,"); Serial.print(label); Serial.print(','); Serial.print(count);
  for (int n = 0; n < WINDOW; n++) {
    int i = (head + n) % WINDOW;      // oldest sample first
    for (int a = 0; a < 3; a++) { Serial.print(','); Serial.print(buf[i][a], 2); }
  }
  Serial.println();
}

void loop() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == 'k' || c == 'd' || c == 'b') { label = c; Serial.print("# label = "); Serial.println(c); }
  }
  if ((long)(micros() - nextSample) < 0) return;
  nextSample += PERIOD_US;

  sensors_event_t e; accel.getEvent(&e);
  float v[3] = { e.acceleration.x, e.acceleration.y, e.acceleration.z };
  float dev = 0;
  for (int a = 0; a < 3; a++) {
    buf[head][a] = v[a];
    dev += fabs(v[a] - mean[a]);
    if (remaining < 0) mean[a] = 0.995 * mean[a] + 0.005 * v[a];   // slow mean (gravity)
  }
  head = (head + 1) % WINDOW;

  if (remaining < 0 && dev > THRESHOLD && millis() > blockedUntil) {
    remaining = WINDOW - PRE;
  } else if (remaining > 0 && --remaining == 0) {
    printWindow();
    remaining = -1;
    blockedUntil = millis() + HOLDOFF_MS;
  }
}
