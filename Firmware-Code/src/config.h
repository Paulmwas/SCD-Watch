#pragma once

// ============================================================
//  SCD Watch — Central Configuration
// ============================================================

// ─── I2C ────────────────────────────────────────────────────
#define SDA_PIN       21
#define SCL_PIN       22
#define I2C_FREQ      400000UL

// ─── I2C Device Addresses ───────────────────────────────────
#define OLED_ADDR     0x3C
#define MLX_ADDR      0x5A
#define MPU_ADDR      0x68
#define MAX30_ADDR    0x57

// ─── GPIO ───────────────────────────────────────────────────
#define BUZZER_PIN    25

// ─── OLED ───────────────────────────────────────────────────
#define SCREEN_WIDTH  128
#define SCREEN_HEIGHT  64
#define OLED_RESET     -1

// ─── MAX30102 ────────────────────────────────────────────────
#define MAX30_BUFFER_LEN   100
#define MAX30_LED_BRIGHT    60
#define MAX30_SAMPLE_AVG     4
#define MAX30_LED_MODE       2
#define MAX30_SAMPLE_RATE  100
#define MAX30_PULSE_WIDTH  411
#define MAX30_ADC_RANGE   4096

// ─── Alert Thresholds ────────────────────────────────────────
#define THRESH_TEMP_HIGH   38.0f
#define THRESH_TEMP_LOW    35.0f
#define THRESH_SPO2_LOW    94
#define THRESH_HR_HIGH     120
#define THRESH_HR_LOW      40
#define THRESH_ACCEL       1.5f

// ─── Display Timing ──────────────────────────────────────────
#define DISPLAY_PAGE_MS    3000UL

// ─── BLE — Nordic UART Service (NUS) ─────────────────────────
// Industry-standard UUIDs for serial-over-BLE.
// Works natively in Serial Bluetooth Terminal (SBT) — no custom profile needed.
// React Native app connects using these same UUIDs via react-native-ble-plx.
#define BLE_DEVICE_NAME    "SCD-Watch"
#define NUS_SERVICE_UUID   "6E400001-B5A3-F393-E0A9-E50E24DCCA9E"
#define NUS_CHAR_UUID_TX   "6E400003-B5A3-F393-E0A9-E50E24DCCA9E"  // ESP32->Phone notify
#define NUS_CHAR_UUID_RX   "6E400002-B5A3-F393-E0A9-E50E24DCCA9E"  // Phone->ESP32 write

// ─── Message Type Values (t field) ───────────────────────────
#define MSG_TYPE_STATUS    "st"
#define MSG_TYPE_ALERT     "alert"
#define MSG_TYPE_ACK       "ack"
#define MSG_TYPE_ERR       "err"

// ─── Timing ──────────────────────────────────────────────────
#define SENSOR_READ_INTERVAL_MS  1000UL