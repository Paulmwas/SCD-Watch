#pragma once

#include <Arduino.h>
#include "config.h"
#include "gps.h"

// ─── Activity level from MPU9250 ─────────────────────────────
enum ActivityLevel { STILL, MOVING, ACTIVE };

// ─── Unified sensor reading (passed through the system) ──────
struct SensorReading {
    // MAX30102
    int     hr;           // bpm; -1 if sensor unavailable/no finger
    float   spo2;         // %; -1.0 if unavailable
    float   pi;           // perfusion index %; -1.0 if unavailable
    int     hrv_rmssd;    // ms; -1 if insufficient data
    bool    fingerPresent;

    // MLX90614
    float   temp;         // °C skin temp; -1.0 if unavailable
    bool    tempValid;    // object temperature passed body-temp guardrails
    float   tempDelta;    // current - baseline; 0.0 if unavailable
    float   tempBaseline; // rolling 60-reading baseline

    // MPU9250
    ActivityLevel activity;
    float   accelMag;     // net acceleration magnitude in g

    // GSR proxy (derived — not direct galvanic measurement)
    // GSR_PROXY: derived from HR variability + skin temp delta, mapped to µS-equivalent scale
    float   gsrProxy;         // 0.5–8.0 simulated µS
    float   gsrProxyBaseline; // slow-drifting baseline for threshold comparison

    // GPS (filled by main loop after gpsGetData())
    GPSData gps;

    SensorReading() :
        hr(-1), spo2(-1.0f), pi(-1.0f), hrv_rmssd(-1),
        fingerPresent(false),
        temp(-1.0f), tempValid(false), tempDelta(0.0f), tempBaseline(36.5f),
        activity(STILL), accelMag(0.0f),
        gsrProxy(2.0f), gsrProxyBaseline(2.0f)
    {}
};

// ─── Sensor availability flags (defined in sensors.cpp) ──────
extern bool max30Ok;
extern bool mlxOk;
extern bool mpuOk;

// ─── Public API ──────────────────────────────────────────────

// Call once in setup(). Returns true if at least one sensor inited.
// Never blocks on failure — marks unavailable and continues.
bool sensorsInit();

// Non-blocking: call every main loop iteration.
// Feeds MAX30102 FIFO and updates beat detection state.
void sensorsUpdate();

// Returns latest aggregated reading. Call at SAMPLE_INTERVAL_MS cadence.
SensorReading sensorsRead();

// Prints found I2C addresses to Serial (debug utility)
void i2cScan();
