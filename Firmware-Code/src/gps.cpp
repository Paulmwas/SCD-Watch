#include "gps.h"
#include "config.h"

#include <TinyGPSPlus.h>

static TinyGPSPlus gps;
static GPSData     lastData;

// ─────────────────────────────────────────────────────────────
//  PUBLIC: gpsInit
// ─────────────────────────────────────────────────────────────
bool gpsInit() {
    Serial2.begin(GPS_BAUD, SERIAL_8N1, GPS_RX_PIN, GPS_TX_PIN);
    lastData = {0.0f, 0.0f, 0.0f, false, 0, 0};
    LOGF("[GPS] Serial2 started at %d baud (RX=%d TX=%d)\n",
         GPS_BAUD, GPS_RX_PIN, GPS_TX_PIN);
    LOGF("[GPS] Cold-start fix typically 30-90 s — device will work without it\n");
    return true;   // Serial2.begin() has no failure return
}

// ─────────────────────────────────────────────────────────────
//  PUBLIC: gpsUpdate — non-blocking, call every loop iteration
// ─────────────────────────────────────────────────────────────
void gpsUpdate() {
    while (Serial2.available() > 0) {
        char c = (char)Serial2.read();
        if (gps.encode(c)) {
            // TinyGPS++ decoded a new sentence — check for updated fix
            if (gps.location.isUpdated() && gps.location.isValid()) {
                lastData.lat        = (float)gps.location.lat();
                lastData.lng        = (float)gps.location.lng();
                lastData.fix        = true;
                lastData.lastFixMs  = millis();
            }
            if (gps.altitude.isValid()) {
                lastData.altitude = (float)gps.altitude.meters();
            }
            if (gps.satellites.isValid()) {
                lastData.satellites = (uint8_t)gps.satellites.value();
            }
        }
    }

    // Age-out the fix if it has not been updated within the timeout
    if (lastData.fix && (millis() - lastData.lastFixMs > GPS_FIX_TIMEOUT_MS)) {
        lastData.fix = false;
        LOGF("[GPS] Fix timed out — marking no fix\n");
    }
}

// ─────────────────────────────────────────────────────────────
//  PUBLIC: gpsGetData
// ─────────────────────────────────────────────────────────────
GPSData gpsGetData() {
    return lastData;
}

// ─────────────────────────────────────────────────────────────
//  PUBLIC: gpsHasFix
// ─────────────────────────────────────────────────────────────
bool gpsHasFix() {
    return lastData.fix && (millis() - lastData.lastFixMs <= GPS_FIX_TIMEOUT_MS);
}
