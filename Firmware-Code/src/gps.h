#pragma once

#include <Arduino.h>
#include "config.h"

// ─── GPS fix data ────────────────────────────────────────────
struct GPSData {
    float    lat;
    float    lng;
    float    altitude;    // metres
    bool     fix;
    uint8_t  satellites;
    uint32_t lastFixMs;   // millis() timestamp when fix was last valid
};

// ─── Public API ──────────────────────────────────────────────

// Begin Serial2 at GPS_BAUD on GPS_RX_PIN / GPS_TX_PIN.
bool gpsInit();

// Non-blocking: feed available Serial2 bytes to TinyGPS++.
// Call every main loop iteration.
void gpsUpdate();

// Returns latest parsed fix data. fix=false if no fix within GPS_FIX_TIMEOUT_MS.
GPSData gpsGetData();

// Quick check: true if fix received within GPS_FIX_TIMEOUT_MS.
bool gpsHasFix();
