# Black Spot Communication using LoRa

A two-node, low-power system that monitors environmental conditions and sends emergency alerts from areas with poor or no cellular coverage ("black spots"). A transmitter unit reads sensors and sends only abnormal readings over LoRa, Bluetooth and GSM SMS. A receiver unit shows incoming alerts on an LCD.

B.Tech final-year project, Dept. of ECE, Andhra University College of Engineering (A), Visakhapatnam, 2025-26.

![Transmitter hardware](docs/transmitter.jpg)

https://ryogesh03.github.io/blackspot-lora-communication/simulator/blackspot-alert-system.html

## Status

- The project was presented in April 2026.
- The firmware in this repository is a revised version of the code used then. It fixes several bugs found in review and has **not yet been re-tested on hardware**.

## What it does

- Reads temperature, humidity, pressure and a gas/air-quality signal, and shows them on a 16x2 LCD.
- Flags a reading as abnormal when it crosses a threshold (see `Alert logic`).
- On an abnormal reading, or when the SOS button is pressed, it sends the alert three ways:
  - **LoRa (433 MHz, SF12)** to the receiver unit, with no cellular network needed.
  - **Bluetooth (HC-05)** to a paired phone.
  - **SMS (SIM800L GSM)** to a preset number, with a Google Maps link when the GPS has a fix.
- Text typed in an Android Bluetooth terminal app is forwarded over LoRa to the receiver.
- The receiver unit shows the alert on its LCD (scrolling) with the signal strength (RSSI), and logs RSSI and SNR to the serial monitor.

## Hardware

| Unit | Parts |
|---|---|
| Transmitter | Arduino Mega 2560, SX1278 (Ra-02) LoRa, DHT11, MQ135 (digital out), BMP180, NEO-6M GPS, SIM800L GSM, HC-05 Bluetooth, 16x2 LCD, push button |
| Receiver | Arduino Uno, SX1278 (Ra-02) LoRa, 16x2 LCD |

Wiring diagram (Fritzing): `docs/wiring.pdf`

Note: the LoRa and GSM modules use 3.3 V logic, so use voltage dividers or level shifters on lines coming from the 5 V Arduino pins. Always connect the LoRa antenna before powering the module.

## Alert logic

Defined at the top of `transmitter/transmitter.ino`:

| Condition | Default threshold |
|---|---|
| Temperature | above 40 C |
| Gas sensor | digital output active (or analog value above 300 if `USE_ANALOG_GAS` is enabled) |
| Pressure | below 980 hPa |
| SOS | push button pressed |

If any one is true, the unit sends an `ALERT` or `SOS` message with the readings and GPS location. Repeated alerts are rate-limited (LoRa every 10 s, SMS every 60 s for sensor alerts) so one fault does not flood the phone. The gas sensor is ignored for the first 60 s while it heats up.

## Setup

1. Install these libraries from the Arduino Library Manager: `LoRa`, `DHT sensor library`, `Adafruit BMP085`, `TinyGPSPlus`.
2. Open `transmitter/transmitter.ino`, set `ALERT_PHONE` to your own number (with country code), and upload it to the Mega 2560.
3. Upload `receiver/receiver.ino` to the Uno.
4. Power both units. Take the transmitter outdoors so the GPS can get a fix.

Do not commit real phone numbers, passwords or keys to this repository.

## Results

What was actually tested on the hardware:

- During the build, an SMS alert from the GSM module was received on an Android phone.
- At the college exhibition, the transmitter and receiver were placed a few meters apart in a crowded hall. The serial monitor and LCD confirmed the sensor readings, LoRa packet delivery and the GSM command flow (see the report).
- GPS does not get a fix indoors, so the location field shows `Location NA` until the unit is outdoors.
- The HC-05 Bluetooth link worked in an earlier test, but the module later failed.
- No buzzer or LED was wired on the receiver in the original kit.

Range: the SX1278 is rated for 15+ km in line of sight (datasheet). A longer-range test (target about 8 km) was attempted but did not succeed because of a connectivity issue, so the maximum **verified** range is a few meters. [TODO: add a measured distance and RSSI after retesting outdoors.]

## Repository layout

```
transmitter/transmitter.ino   Arduino Mega 2560 firmware
receiver/receiver.ino         Arduino Uno firmware
simulator/                    browser demo of the alert flow
docs/                         wiring diagram and hardware photo
```

## Simulator

`simulator/blackspot-alert-system.html` is a browser demo of the alert flow with sliders for each sensor. Its thresholds are for demonstration and may differ from the firmware values above.

Live demo (after enabling GitHub Pages on the `main` branch): https://ryogesh03.github.io/blackspot-lora-communication/simulator/blackspot-alert-system.html

## Known limitations and future work

- Single transmitter and receiver only. A multi-node mesh would improve coverage around obstacles.
- Cloud dashboard and data logging at the receiver.
- Calibrated gas sensors for industrial or hazardous use.
- The SMS step still blocks for a few seconds while the modem responds.

## Team

- Rayapureddi Keerthi
- Kona Jaya Abhinav
- Suneel Singh
- Basa Yogesh Reddy

Guide: Dr. Praveen Babu Choppala, Dept. of ECE, Andhra University.

My part: tested the complete hardware kit and wrote the project report.

## Live demo

Live simulator demo: https://ryogesh03.github.io/blackspot-lora-communication/simulator/blackspot-alert-system.html
