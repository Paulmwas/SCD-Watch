#include <Arduino.h>
#include <Wire.h>
#include "esp_task_wdt.h"

#include "config.h"
#include "utils.h"
#include "sensors.h"
#include "gps.h"
#include "alerts.h"
#include "ble.h"
#include "display.h"

// ─────────────────────────────────────────────────────────────
//  Loop timing
// ─────────────────────────────────────────────────────────────
static uint32_t lastSampleMs  = 0;
static uint32_t lastDisplayMs = 0;

// Sequential TX message counter — included in every BLE payload (EVSE protocol).
static uint32_t txSeq = 0;

// ─────────────────────────────────────────────────────────────
//  Last known state (used by display outside sample window)
// ─────────────────────────────────────────────────────────────
static SensorReading lastReading = {};
static AlertState    lastAlert   = {};

static bool firstReadingDone     = false;
static bool noFingerPromptBeeped = false;

static const char* userStatusMessage(const SensorReading& r, const AlertState& a) {
    if (max30Ok && !r.fingerPresent) return "Place your finger on the pulse sensor.";
    if (a.level > NONE) return a.reason;
    if (mlxOk && !r.tempValid) return "Position the temperature sensor near the body.";
    if (r.activity == ACTIVE) return "High movement detected. Please rest.";
    if (r.activity == MOVING) return "Movement detected. Hold still for better readings.";
    return "Readings look steady.";
}

// ─────────────────────────────────────────────────────────────
//  JSON payload builder — snprintf into fixed buffer, no heap
// ─────────────────────────────────────────────────────────────
static String buildPayload(const SensorReading& r, const AlertState& a) {
    char buf[460];
    GPSData gps = r.gps;
    const char* statusMsg = userStatusMessage(r, a);

    snprintf(buf, sizeof(buf),
        "{\"t\":\"st\",\"id\":\"scd-001\",\"v\":%d,\"seq\":%lu,\"ts\":%lu,\"p\":"
        "{\"hr\":%d,\"spo2\":%.1f,\"temp\":%.1f,\"gsr\":%.2f,"
        "\"pi\":%.1f,\"hrv_rmssd\":%d,"
        "\"lat\":%.6f,\"lng\":%.6f,\"alt\":%.1f,\"gps_fix\":%s,"
        "\"finger\":%s,\"temp_valid\":%s,"
        "\"alert\":%s,\"alert_lvl\":%d,\"msg\":\"%s\"}}\n",
        BLE_PAYLOAD_VERSION,
        (unsigned long)txSeq,
        (unsigned long)millis(),
        r.hr,
        (r.spo2  >= 0.0f) ? r.spo2  : -1.0f,
        (r.tempValid && r.temp >= 0.0f) ? r.temp  : -1.0f,
        r.gsrProxy,
        (r.pi    >= 0.0f) ? r.pi    : -1.0f,
        r.hrv_rmssd,
        (double)gps.lat,
        (double)gps.lng,
        (double)gps.altitude,
        gps.fix ? "true" : "false",
        r.fingerPresent ? "true" : "false",
        r.tempValid ? "true" : "false",
        (a.level >= CRITICAL) ? "true" : "false",
        (int)a.level,
        statusMsg
    );

    return String(buf);
}

// ─────────────────────────────────────────────────────────────
//  setup()
// ─────────────────────────────────────────────────────────────
void setup() {
    Serial.begin(115200);
    LOG("\n\n========================================");
    LOG(" SCD Watch booting...");
    LOGF(" Compiled: %s %s\n", __DATE__, __TIME__);
    LOG("========================================");

    // Watchdog: panic-reset if loop stalls > 10 s
    esp_task_wdt_init(10, true);
    esp_task_wdt_add(NULL);

    // 1. Display first — gives visual feedback during the rest of boot
    displayInit();
    displayShowBoot("SCD Watch initializing");

    // 2. Sensors (non-fatal — partial data > no device)
    displayShowBoot("Checking sensors");
    if (!sensorsInit()) {
        displayShowBoot("Some sensors need checking");
        LOG("[MAIN] Some sensors failed — continuing with available data");
        delay(1200);
    }

    // 3. GPS
    displayShowBoot("Finding location");
    gpsInit();

    // 4. Alert engine + buzzer
    alertsInit();
    buzzerInit();

    // 5. BLE — last because it takes longest and uses most flash
    displayShowBoot("Starting app link");
    bleInit();
    displayShowBoot("Ready for app");

    // 6. Startup confirmation beep (single WARNING pattern for ~400 ms)
    buzzerTick(WARNING);
    delay(400);
    buzzerTick(NONE);

    // Switch to monitoring screen
    displayShowNormal();

    LOG("[MAIN] Boot complete — entering loop");
    LOGF("[MAIN] Free heap: %lu bytes\n", (unsigned long)ESP.getFreeHeap());
}

// ─────────────────────────────────────────────────────────────
//  loop()
//  Rule: never call delay() here except for the BLE 10 ms chunk yield
//        (which lives inside bleSendPayload()).
// ─────────────────────────────────────────────────────────────
void loop() {
    esp_task_wdt_reset();

    uint32_t now = millis();

    // ── GPS — non-blocking char feed every iteration ──────────
    gpsUpdate();

    // ── BLE RX command processing ─────────────────────────────
    bleProcessCommands();

    // ── Handle alert reset from mobile app ───────────────────
    if (bleTakeAlertResetRequest()) {
        buzzerSilenceFor(60000UL);
        LOG("[MAIN] Alert silenced by app for 60 s");
    }

    // ── EVSE-protocol: push current status immediately on connect ─
    // Fires within one loop iteration of the app connecting (<<2 s).
    if (bleJustConnected() && firstReadingDone) {
        ++txSeq;
        LOGF("[BLE] Connect-push seq=%lu\n", (unsigned long)txSeq);
        bleSendPayload(buildPayload(lastReading, lastAlert));
    }

    // ── Sensor + alert + BLE cycle at SAMPLE_RATE_HZ ─────────
    if (now - lastSampleMs >= SAMPLE_INTERVAL_MS) {
        lastSampleMs = now;

        // Non-blocking sensor update feeds MAX30102 FIFO, MPU reads, MLX reads
        sensorsUpdate();

        // Build aggregate reading
        SensorReading reading = sensorsRead();
        reading.gps = gpsGetData();

        // Evaluate thresholds
        AlertState alert = evaluateAlerts(reading, reading.gsrProxyBaseline);

        if (max30Ok && !reading.fingerPresent) {
            if (!noFingerPromptBeeped) {
                buzzerOneShot(180);
                noFingerPromptBeeped = true;
            }
        } else {
            noFingerPromptBeeped = false;
        }

        // Cache for display
        lastReading      = reading;
        lastAlert        = alert;
        firstReadingDone = true;

        // BLE payload at 1 Hz
        if (bleIsConnected()) {
            ++txSeq;
            bleSendPayload(buildPayload(reading, alert));
        }
    }

    // ── MAX30102 continuous FIFO drain (keeps beat detection live) ─
    sensorsUpdate();

    // ── Display at 2 Hz ───────────────────────────────────────
    // Buzzer pattern (non-blocking)
    buzzerTick(lastAlert.level);

    if (now - lastDisplayMs >= DISPLAY_UPDATE_MS) {
        lastDisplayMs = now;
        displayUpdate(lastReading, lastAlert, bleIsConnected());
    }
}
