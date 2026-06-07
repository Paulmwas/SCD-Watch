# SCD Watch — Firmware Reference

ESP32-based wearable for Sickle Cell Disease VOC (Vaso-Occlusive Crisis) early warning.
Built with PlatformIO / NimBLE / Adafruit SSD1306.

---

## Hardware

| Component | Role |
|-----------|------|
| ESP32 DevKit | Main MCU |
| MAX30102 | Heart rate + SpO2 (I2C 0x57) |
| MLX90614 | Non-contact wrist skin temperature (I2C 0x5A) |
| MPU9250 | 9-axis IMU — activity classification (I2C 0x68) |
| SSD1306 | 128×64 monochrome OLED display (I2C 0x3C, SDA=21, SCL=22) |
| BN-180 | GPS (UART Serial2, RX=16, TX=17) |
| Passive buzzer | Audio alerts (GPIO 25, LEDC PWM) |

---

## BLE Transport

The device runs a **Nordic UART Service (NUS)** server using NimBLE.

| Property | Value |
|----------|-------|
| Device name | `SCD-Watch` |
| Service UUID | `6E400001-B5A3-F393-E0A9-E50E24DCCA9E` |
| TX (notify) UUID | `6E400003-B5A3-F393-E0A9-E50E24DCCA9E` |
| RX (write) UUID | `6E400002-B5A3-F393-E0A9-E50E24DCCA9E` |
| MTU | 20 bytes per notify packet (JSON chunked automatically) |
| Rate | 1 Hz continuous while connected |

The app **subscribes to TX notifications** and **writes commands to RX**.

---

## Message Types

All messages are newline-terminated JSON objects sent over NUS TX.
The `"t"` field identifies the message type.

| `t` | Direction | Description |
|-----|-----------|-------------|
| `"st"` | Device → App | Periodic status payload (1 Hz) |
| `"ack"` | Device → App | Command acknowledged |
| `"err"` | Device → App | Unknown command received |

---

## Outbound Payload — `"st"` (Device → App)

Sent at 1 Hz via NUS TX notify. Newline-terminated JSON, chunked into 20-byte packets.

```json
{
  "t":    "st",
  "id":   "scd-001",
  "v":    1,
  "seq":  12345,
  "ts":   67890,
  "p": {
    "hr":         72,
    "spo2":       97.4,
    "temp":       36.2,
    "gsr":        2.31,
    "pi":         3.1,
    "hrv_rmssd":  42,
    "lat":        0.000000,
    "lng":        0.000000,
    "alt":        0.0,
    "gps_fix":    false,
    "finger":     true,
    "temp_valid": true,
    "alert":      false,
    "alert_lvl":  0,
    "msg":        "Readings look steady."
  }
}
```

### Field reference

| Field | Type | Unit | Notes |
|-------|------|------|-------|
| `t` | string | — | Always `"st"` (status) |
| `id` | string | — | Device identifier |
| `v` | int | — | Payload version (currently `1`) |
| `seq` | uint32 | — | Monotonically increasing TX counter; resets on reboot |
| `ts` | uint32 | ms | `millis()` at time of build — use for delta timing, not wall clock |
| `hr` | int | bpm | Heart rate; `-1` if no finger or sensor unavailable |
| `spo2` | float | % | Blood oxygen saturation; `-1.0` if unavailable |
| `temp` | float | °C | Wrist skin temperature (object temp, MLX90614); `-1.0` if unavailable |
| `gsr` | float | µS-eq | Derived stress proxy (not direct galvanic); 0.5–8.0 range |
| `pi` | float | % | Perfusion index; `-1.0` if unavailable |
| `hrv_rmssd` | int | ms | HRV RMSSD; `-1` if < 2 RR intervals available |
| `lat` | float | ° | GPS latitude; `0.0` if no fix |
| `lng` | float | ° | GPS longitude; `0.0` if no fix |
| `alt` | float | m | GPS altitude; `0.0` if no fix |
| `gps_fix` | bool | — | `true` only when GPS has a valid fix |
| `finger` | bool | — | `true` when finger is detected on MAX30102 |
| `temp_valid` | bool | — | `true` when MLX90614 returned a valid (non-NaN) reading within the last 15 s |
| `alert` | bool | — | `true` at CRITICAL level only |
| `alert_lvl` | int | — | `0`=NONE, `1`=WARNING, `2`=CRITICAL |
| `msg` | string | — | Human-readable status for display in the app |

### `msg` values (exhaustive)

| Message | When |
|---------|------|
| `"Place your finger on the pulse sensor."` | MAX30102 present, no finger detected |
| `"High movement detected. Please rest."` | MPU accel > 0.5 g net |
| `"Movement detected. Hold still for better readings."` | MPU accel 0.05–0.5 g |
| `"Readings look steady."` | All sensors OK, no alerts |
| Alert reason string | Any WARNING or CRITICAL condition |

---

## Inbound Commands (App → Device)

Write plain ASCII text to the NUS RX characteristic (no terminator needed).

| Command | Effect | Response |
|---------|--------|----------|
| `reset_alert` | Silences the buzzer for 60 seconds | `{"t":"ack","id":"scd-001","p":{"cmd":"reset_alert"}}` |
| `ping` | Triggers an immediate full status payload on TX | `{"t":"ack","id":"scd-001","p":{"cmd":"ping"}}` |
| *(unknown)* | — | `{"t":"err","id":"scd-001","p":{"msg":"unknown command"}}` |

### Message flow examples

**Connect → immediate push:**
```
App connects
  ← {"t":"st","id":"scd-001","v":1,"seq":1,"ts":500,"p":{...}}
```

**Ping:**
```
App → "ping"
  ← {"t":"ack","id":"scd-001","p":{"cmd":"ping"}}
  ← {"t":"st","id":"scd-001","v":1,"seq":45,"ts":44000,"p":{...}}
```

**Reset alert:**
```
App → "reset_alert"
  ← {"t":"ack","id":"scd-001","p":{"cmd":"reset_alert"}}
```

**Unknown command:**
```
App → "foo"
  ← {"t":"err","id":"scd-001","p":{"msg":"unknown command"}}
```

---

## Alert Levels

| Level | `alert_lvl` | Buzzer | Display |
|-------|-------------|--------|---------|
| NONE | 0 | Silent | Normal 3-page carousel |
| WARNING | 1 | Single 200 ms beep every 2 s | Normal carousel + warning banner overlay |
| CRITICAL | 2 | 3× rapid beeps, 500 ms gap, repeat | Full-screen alert with "SEEK CARE" CTA |

CRITICAL latches: stays at level 2 until **3 consecutive NONE evaluations** (≥ 3 s).
The alert screen shows for **5 seconds** then the carousel resumes — even if the condition is still active.
The app can silence the buzzer for 60 s by sending `reset_alert`.

---

## Clinical Thresholds (Evidence-Based for SCD Patients)

| Sensor | Parameter | Level | Threshold | Notes |
|--------|-----------|-------|-----------|-------|
| MAX30102 | SpO2 | WARNING | < 95 % | Mild hypoxaemia — monitor closely |
| MAX30102 | SpO2 | CRITICAL | < 90 % | Significant hypoxaemia (WHO) |
| MAX30102 | HR high (at rest) | CRITICAL | > 120 bpm | Tachycardia |
| MAX30102 | HR low | WARNING | < 50 bpm | Bradycardia |
| MLX90614 | Body temp (fever) | CRITICAL | > 38.5 °C | Common VOC trigger |
| MLX90614 | Body temp (low) | CRITICAL | < 35.0 °C | Hypothermia / severe vasoconstriction |
| MLX90614 | Temp drop from baseline | CRITICAL | > 1.5 °C drop | Peripheral vasoconstriction |
| Derived HRV | RMSSD | WARNING | < 30 ms | Autonomic stress marker |
| Derived GSR | Stress proxy | WARNING | > 120 % of baseline | Elevated stress signal |

### Temperature sensor notes

The MLX90614 measures **wrist skin (object) temperature**, not ambient air.
`temp_valid = false` (and `temp = -1.0`) if:
- The sensor returned NaN
- No valid reading has arrived within the last **15 seconds**

> Wrist skin temperature is typically 3–4 °C below core body temperature.
> The alert thresholds above already account for this offset.

---

## Display Screens

The 128×64 monochrome OLED cycles through three pages every **4 seconds**.

| Page | What is shown |
|------|---------------|
| Pulse & Oxygen | Heart rate (left) + SpO2 (right), divided by vertical line. Footer: "Place finger on sensor" when no finger; "Keep still while reading" otherwise |
| Body Temperature | Header "Body Temperature" + current reading in °C. Shows `--.- C` when unavailable |
| Status | MPU-derived movement state ("All steady" / "Movement detected" / "Too much movement") + GPS fix status at bottom |

**WARNING**: inverted banner overlaid on the bottom of the active page for 5 seconds.

**CRITICAL**: full-screen alert with flashing border, reason string, key values, and "SEEK CARE" CTA. Shown for 5 seconds, then carousel resumes.

One-shot beep fires when the finger is first removed from the pulse sensor; no repeat until the finger is removed and re-placed.

---

## Boot Sequence

```
displayInit
  → "Hello! / SCD Watch / SCD Watch initializing"
  → "Checking sensors"      sensorsInit()
  → "Finding location"      gpsInit()
                            alertsInit() + buzzerInit()
  → "Starting app link"     bleInit()
  → "Ready for app"
  → single startup beep
  → main loop (1 Hz sensor, 2 Hz display, continuous FIFO drain)
```

---

## Integration Notes for the Mobile App

1. **Reassemble chunked JSON**: accumulate TX notification bytes until `\n`, then parse.
2. **Detect packet loss**: if `seq` increments by more than 1, a packet was dropped.
3. **Guard `finger` before HR/SpO2**: if `false`, show "Place finger on sensor" in the app.
4. **Guard `temp_valid` before temperature**: if `false`, show a "Sensor not detecting" placeholder.
5. **Alert push notifications**: `alert_lvl == 2` should trigger an in-app push notification.
6. **Connect-push**: the device sends one full status packet immediately on BLE connection — no need to wait 1 s for the first reading.
7. **Colour guidance for the app UI**:
   - SpO2 ≥ 95 % → green; 90–95 % → amber; < 90 % → red
   - HR 50–120 bpm → green; outside range → amber/red
   - Temp 35–38.5 °C → green; outside range → red
