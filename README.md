# Smart Cap Fuel Monitoring System

IoT prototype for aircraft fuel-level monitoring, designed for the C-130.
Built by Team Artemis III, Universiti Sains Islam Malaysia (USIM), for the AeroFlyte hackathon.

## How it works
- An ultrasonic sensor (HC-SR04) measures the distance to the fuel surface from above.
- An infrared temperature sensor (MLX90614) reads the air temperature, which is used to
  correct the speed of sound.
- An ESP32 filters the readings (median of 5), records an original level, and compares it
  with the current level.
- If the level drops by more than 2 cm for 2 readings in a row, the LED and buzzer alarm.
- A button (or the `r` command over serial) resets the original level.

## Hardware
ESP32, HC-SR04, MLX90614, LED, buzzer, push button.

| Part | ESP32 pin |
|---|---|
| Ultrasonic TRIG | D5 |
| Ultrasonic ECHO | D18 (through a voltage divider) |
| Buzzer | D19 |
| LED | D23 |
| MLX90614 SDA / SCL | D21 / D22 |
| Button | D12 |

## Files
- `latest_fuel.ino`: ESP32 firmware. Place it in a folder named `latest_fuel` to open in Arduino IDE.
- `index.html`: dashboard. It reads the ESP32 over USB (Web Serial, Chrome or Edge on a laptop),
  or runs in simulator mode.

## Status
Working prototype. Early bench test: about 99% accurate at one water level against a ruler.
Bluetooth, LoRa and Wi-Fi links are planned next steps.

## Credits
Dashboard provided by [name of your doctor]. ESP32 firmware and sensor system by
NurSyazwani binti Abu Bakar and Muhammad Arif bin Abu Razim.
