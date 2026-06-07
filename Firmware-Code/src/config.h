#pragma once

// ============================================================
//  SCD Watch — Central Configuration
//  All magic numbers live here. Nothing in .cpp files.
// ============================================================

// ─── Debug ──────────────────────────────────────────────────
#define DEBUG_SERIAL  1   // set to 0 for production build

#if DEBUG_SERIAL
  #define LOG(x)       Serial.println(x)
  #define LOGF(...)    Serial.printf(__VA_ARGS__)
#else
  #define LOG(x)
  #define LOGF(...)
#endif

// ─── I2C ────────────────────────────────────────────────────
#define SDA_PIN       21
#define SCL_PIN       22
#define I2C_FREQ      400000UL   // 400 kHz fast mode

// ─── I2C Device Addresses ───────────────────────────────────
#define MAX30_ADDR    0x57
#define MLX_ADDR      0x5A
#define MPU_ADDR      0x68   // AD0 low; use 0x69 if AD0 high

// ─── OLED Display (SSD1306 128×64, I2C) ─────────────────────
// Shares SDA/SCL with sensors (pins 21/22).
// RST: use -1 if the module's RST is tied to ESP32 EN; set a GPIO otherwise.
#define OLED_ADDR     0x3C   // 0x3C (SA0 low) or 0x3D (SA0 high)
#define OLED_WIDTH    128
#define OLED_HEIGHT   64
#define OLED_RST      -1     // -1 = no dedicated reset pin

// ─── GPIO ───────────────────────────────────────────────────
#define BUZZER_PIN    25
#define BUZZER_CH      0   // LEDC channel
#define BUZZER_FREQ    2730  // Hz — active buzzer resonant frequency
#define BUZZER_RES     8

// ─── GPS (BN-180) ────────────────────────────────────────────
#define GPS_RX_PIN    16   // Serial2 RX
#define GPS_TX_PIN    17   // Serial2 TX
#define GPS_BAUD      9600
#define GPS_FIX_TIMEOUT_MS  60000UL   // 60 s before marking no fix

// ─── Timing ──────────────────────────────────────────────────
#define SAMPLE_RATE_HZ        1
#define SAMPLE_INTERVAL_MS    1000UL
#define DISPLAY_UPDATE_MS     500UL   // 2 Hz display refresh
#define IDLE_TIMEOUT_MS       300000UL  // 5 min without BLE = dim display

// ─── MAX30102 Setup Parameters ───────────────────────────────
#define MAX30_LED_BRIGHT    60    // 0–255
#define MAX30_SAMPLE_AVG     4    // 1,2,4,8,16,32
#define MAX30_LED_MODE       2    // 1=Red, 2=Red+IR, 3=Red+IR+Green
#define MAX30_SAMPLE_RATE  100    // Hz: 50,100,200,400,800,1000,1600,3200
#define MAX30_PULSE_WIDTH  411    // us: 69,118,215,411
#define MAX30_ADC_RANGE   4096    // 2048,4096,8192,16384
#define MAX30_FINGER_THRESH 50000UL  // IR reading below this = no finger

// ─── Alert Thresholds (evidence-based for SCD patients) ──────
#define ALERT_SPO2_CRITICAL   90.0f   // % - urgent low oxygen guardrail
#define ALERT_SPO2_WARNING    95.0f   // % - monitor closely
#define ALERT_HR_HIGH         120     // bpm - high resting pulse guardrail
#define ALERT_HR_LOW          50      // bpm — bradycardia
#define ALERT_HRV_RMSSD_LOW   30.0f   // ms — autonomic stress marker
#define ALERT_TEMP_LOW        35.0f   // C - below this is not accepted as body temp
#define ALERT_TEMP_DROP       1.5f    // °C drop from baseline = vasoconstriction
#define ALERT_TEMP_FEVER      38.5f   // °C absolute fever threshold
#define ALERT_GSR_RISE_RATIO  1.20f   // 20% above baseline = elevated stress

// MLX90614 fallback timeout — if no valid read arrives within this window, temp_valid = false.
#define TEMP_LAST_VALID_MS        15000UL

// ─── HRV ─────────────────────────────────────────────────────
#define HRV_WINDOW_SIZE       10   // RR intervals in RMSSD window

// ─── Low-pass filter ─────────────────────────────────────────
#define LPF_ALPHA             0.3f  // smoothing factor 0–1 (higher = less smooth)

// ─── Alert hysteresis ────────────────────────────────────────
#define ALERT_CLEAR_COUNT     3    // consecutive NONE readings to clear CRITICAL
#define ALERT_DISPLAY_MS   5000UL  // ms to show alert screen before returning to carousel

// ─── BLE — Nordic UART Service (NUS) ─────────────────────────
#define NUS_SERVICE_UUID  "6E400001-B5A3-F393-E0A9-E50E24DCCA9E"
#define NUS_TX_UUID       "6E400003-B5A3-F393-E0A9-E50E24DCCA9E"  // notify
#define NUS_RX_UUID       "6E400002-B5A3-F393-E0A9-E50E24DCCA9E"  // write
#define DEVICE_NAME       "SCD-Watch"
#define BLE_PAYLOAD_VERSION  1
#define BLE_CHUNK_SIZE    20   // bytes per notify packet
#define BLE_CHUNK_DELAY_MS 10  // yield between chunks — only permitted delay()

// (Colour palette removed — SSD1306 is monochrome)
