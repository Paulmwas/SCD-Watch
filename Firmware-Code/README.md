# SCD Watch — ESP32 Firmware

## Project Structure

```
SCD-Watch-Firmware/
├── platformio.ini          ← board, libraries, build flags
└── src/
    ├── main.cpp            ← setup() + loop() — orchestration only
    ├── config.h            ← ALL pins, UUIDs, thresholds (edit here)
    ├── sensors.h / .cpp    ← MAX30102, MPU9250, MLX90614, alerts
    ├── display.h / .cpp    ← SSD1306 OLED paged UI
    └── ble.h / .cpp        ← BLE server + JSON notify
```

## Hardware

| Sensor | Interface | I2C Address |
|--------|-----------|-------------|
| MAX30102 | I2C | 0x57 |
| MPU9250 | I2C | 0x68 |
| MLX90614 | I2C | 0x5A |
| SSD1306 OLED | I2C | 0x3C |
| Buzzer | GPIO 25 | — |

**I2C Pins:** SDA = 21, SCL = 22

## Getting Started with PlatformIO

### 1. Install PlatformIO
- Install [VS Code](https://code.visualstudio.com/)
- Install the **PlatformIO IDE** extension from the VS Code marketplace

### 2. Open the project
- Open VS Code → File → Open Folder → select `SCD-Watch-Firmware/`
- PlatformIO will automatically detect `platformio.ini`

### 3. Build & Upload
- Click the **✓ Build** button (bottom toolbar) or press `Ctrl+Alt+B`
- Connect your ESP32 via USB
- Click the **→ Upload** button or press `Ctrl+Alt+U`
- Open Serial Monitor with `Ctrl+Alt+S` — set baud to **115200**

### 4. First boot output you should see
```
============================
   SCD Watch — Booting
============================
[SSD1306] Init... OK
[I2C] Scanning...
  0x3C found   ← OLED
  0x57 found   ← MAX30102
  0x5A found   ← MLX90614
  0x68 found   ← MPU9250
[MAX30102] Init... OK
[MPU9250]  Init... OK (WHO_AM_I=0x71)
[MLX90614] Init... OK
[BLE] Initializing as "SCD-Watch"... OK — advertising
[MAIN] System ready.
```

## Testing with Serial Bluetooth Terminal (SBT)

### Setup
1. Install **Serial Bluetooth Terminal** on Android
   (Search "Serial Bluetooth Terminal" by Kai Morich on Play Store)
2. Upload firmware and open the app
3. Tap the menu (≡) → **Devices** → switch to **BLE** tab
4. Tap **Scan** — you should see **SCD-Watch** appear
5. Tap it to connect

### What you will see
Once connected, the ESP32 sends a JSON message every second:
```json
{"hr":75,"hrV":1,"spo2":98,"spo2V":1,"temp":36.8,"amb":24.2,"ax":0.01,"ay":-0.02,"az":1.00,"a":1.00,"alert":false,"msg":""}
```

### JSON Field Reference
| Field | Type | Meaning |
|-------|------|---------|
| `hr` | int | Heart rate in bpm |
| `hrV` | 0/1 | HR reading is valid |
| `spo2` | int | Blood oxygen % |
| `spo2V` | 0/1 | SpO2 reading is valid |
| `temp` | float | Body temp °C |
| `amb` | float | Ambient temp °C |
| `ax/ay/az` | float | Acceleration axes (g) |
| `a` | float | Total acceleration magnitude |
| `alert` | bool | Any threshold breached |
| `msg` | string | Alert description |

### Tips for valid MAX30102 readings
- Place your **fingertip firmly** on the sensor — light pressure works best
- Keep still for ~10 seconds for hrV and spo2V to become 1
- If readings say -1, the finger is not seated correctly

## BLE UUIDs (for React Native app integration)
```
Service:  12345678-1234-1234-1234-123456789abc
Data TX:  12345678-1234-1234-1234-123456789abd  ← subscribe to notify
Alert TX: 12345678-1234-1234-1234-123456789abe  ← subscribe to notify
```

## Modifying Thresholds
All thresholds are in `src/config.h` — change them and re-upload:
```c
#define THRESH_TEMP_HIGH   38.0f   // fever threshold °C
#define THRESH_SPO2_LOW    94      // low SpO2 %
#define THRESH_HR_HIGH     120     // tachycardia bpm
```