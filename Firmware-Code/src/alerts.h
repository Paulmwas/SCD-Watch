#pragma once

#include <Arduino.h>
#include "config.h"
#include "sensors.h"

// ─── Alert severity levels ────────────────────────────────────
enum AlertLevel { NONE = 0, WARNING = 1, CRITICAL = 2 };

// ─── Per-threshold flag set ───────────────────────────────────
struct AlertState {
    AlertLevel level;

    // Individual condition flags (set independently of level)
    bool spo2Critical;   // SpO2 < ALERT_SPO2_CRITICAL
    bool spo2Warning;    // SpO2 < ALERT_SPO2_WARNING
    bool hrHigh;         // HR > ALERT_HR_HIGH at rest
    bool hrLow;          // HR < ALERT_HR_LOW
    bool hrvLow;         // HRV RMSSD < ALERT_HRV_RMSSD_LOW
    bool tempLow;        // temp < ALERT_TEMP_LOW
    bool tempDrop;       // temp fell > ALERT_TEMP_DROP from baseline
    bool tempFever;      // temp > ALERT_TEMP_FEVER
    bool gsrHigh;        // GSR > baseline * ALERT_GSR_RISE_RATIO

    // Human-readable description of primary trigger (for BLE / display)
    char reason[48];

    AlertState() :
        level(NONE),
        spo2Critical(false), spo2Warning(false),
        hrHigh(false), hrLow(false), hrvLow(false), tempLow(false),
        tempDrop(false), tempFever(false), gsrHigh(false)
    { reason[0] = '\0'; }
};

// ─── Public API ──────────────────────────────────────────────

// Call once in setup().
void alertsInit();

// Evaluate all thresholds for the given reading.
// Applies hysteresis: CRITICAL latches until ALERT_CLEAR_COUNT
// consecutive NONE evaluations.
AlertState evaluateAlerts(const SensorReading& r, float gsrBaseline);

// Buzzer init — configures LEDC PWM channel.
void buzzerInit();

// Non-blocking buzzer state machine. Call every main loop iteration.
// Patterns:
//   NONE     → silent
//   WARNING  → single 200 ms beep, 2 s interval
//   CRITICAL → three rapid 100 ms beeps, 500 ms gap, repeating
void buzzerTick(AlertLevel level);

// Start one immediate non-blocking beep, used for simple guidance prompts.
void buzzerOneShot(uint16_t durationMs);

// Silence buzzer for durationMs (e.g., after user reset_alert command).
void buzzerSilenceFor(uint32_t durationMs);
