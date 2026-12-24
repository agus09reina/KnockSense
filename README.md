# KnockSense – door knock detector with Edge AI

IoT + Edge AI project for **COM6017M The Internet of Things** (York St John University).
Author: Agustín Reina Manrique de Lara.

An accelerometer stuck to a door detects vibrations. A small neural network running **on the
Arduino** classifies each event as a **knock**, a **door** movement (opening/closing) or
**background** noise. The result is sent over **Bluetooth Low Energy (M2M)** to a gateway,
which stores every event in **ThingSpeak** and sends a **push notification** to the phone
(ntfy) when someone knocks.

![System architecture](docs/system_architecture.png)

## Hardware

| Part | Role |
|---|---|
| Grove ADXL345 3-axis accelerometer (I2C, ±16 g) | Vibration sensor on the door |
| Arduino UNO R4 WiFi | Edge node: sampling, feature extraction, MLP inference, LED matrix |
| Arduino Nano ESP32 | Gateway: BLE central + WiFi (ThingSpeak, ntfy), RGB LED alert |

Wiring: black → GND, red → 5V, white → SDA, yellow → SCL (see `docs/wiring_diagram.png`).

## Repository structure

```
firmware/
  01_accelerometer_test/   check the ADXL345 readings
  02_data_capture/         records labelled 1 s windows over Serial (training data)
  03_door_node/            Edge AI node: features + MLP on the UNO R4, BLE peripheral
  04_gateway/              Nano ESP32: BLE central, ThingSpeak upload, ntfy notification
model/                     Python: features, training, C export, evaluation, C check
data/                      raw training windows and test-day results
results/                   charts and metrics (results.json)
simulation/                Wokwi circuit simulation (diagram.json + sketch.ino)
docs/                      diagrams, photos and screenshots
```

## Edge AI pipeline

![Inference pipeline](docs/inference_pipeline.png)

1. The node samples the accelerometer at 200 Hz.
2. When the deviation from a slow running mean is above 1.5 m/s², it captures a 1 s window
   (200 samples, 40 before the trigger).
3. 16 features are computed (peak and mean magnitude, per-axis std and max, number of impacts,
   active time, zero crossings, early energy, tilt change, mean slope).
4. A standardised MLP (16 ReLU neurons, softmax over 3 classes) gives the class and probability.
5. The node notifies `class,probability,peak,count` over BLE.

The model was trained with scikit-learn on 189 labelled windows recorded at the real door
(59 knock, 81 door, 49 background) and exported to `knock_model.h`. The C implementation
gives exactly the same features and predictions as Python (`model/verify_c_model.cpp`).
5-fold cross-validation accuracy: **0.85**.

## Results (separate test day, 150 events)

Compared with a threshold detector (knock if peak > 5.25 m/s², threshold chosen on the training data):

| Knock detection | Precision | Recall | F1 | False alarms |
|---|---|---|---|---|
| Edge AI model – all events | 0.61 | 0.48 | 0.53 | 15 |
| Threshold – all events | 0.48 | 0.60 | 0.54 | 31 |
| Edge AI model – clear impacts (peak ≥ 3) | 0.61 | 0.72 | 0.66 | 15 |
| Threshold – clear impacts (peak ≥ 3) | 0.48 | 0.91 | 0.63 | 31 |

The model halves the number of false alarms because door slams have similar peaks to knocks;
its weak point is very soft knocks. See `results/`.

## How to run

1. Install the Arduino IDE with the **Arduino UNO R4** and **Arduino ESP32** board packages and the
   libraries **Adafruit ADXL345**, **ArduinoBLE** and **ThingSpeak**.
2. Upload `firmware/03_door_node` to the UNO R4 WiFi.
3. Copy `firmware/04_gateway/arduino_secrets_example.h` to `arduino_secrets.h`, fill in the WiFi
   network, ThingSpeak Write API key and ntfy topic, and upload `04_gateway` to the Nano ESP32.
   `arduino_secrets.h` is ignored by git and must never be published.
4. Subscribe to the ntfy topic on the phone and knock on the door.

To retrain the model:

```
cd model
pip install -r requirements.txt
python train_model.py      # cross-validation, saves the features
python export_model.py     # trains the final MLP and writes knock_model.h
python evaluate.py         # test-day metrics and charts
```

## Simulation

The circuit was also simulated in [Wokwi](https://wokwi.com). Wokwi has no UNO R4 WiFi or ADXL345,
so the simulation uses an Arduino Uno and an MPU6050 (another 3-axis I2C accelerometer wired the
same way) to validate the wiring, the I2C reading and the event trigger. To open it, create a new
Arduino Uno project in Wokwi and paste `simulation/sketch.ino` and `simulation/diagram.json`.

![Wokwi simulation](docs/wokwi_simulation.jpg)
