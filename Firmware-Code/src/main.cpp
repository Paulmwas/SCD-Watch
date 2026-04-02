/**
 * ============================================================
 *  SCD Watch — ESP32 Firmware
 *  main.cpp — orchestration only
 * ============================================================
 */

#include <Arduino.h>
#include "config.h"
#include "sensors.h"
#include "display.h"
#include "ble.h"

static SensorData    data;
static unsigned long lastSensorRead    = 0;
static bool          alertSentThisCycle = false;

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("\n============================");
  Serial.println("   SCD Watch — Booting");
  Serial.println("============================");

  displayInit();
  displayShowBootScreen();

  sensorsInit();
  bleInit();

  displayShowStatus();
  beep(100, 2);
  delay(3000);

  Serial.println("[MAIN] System ready.\n");
}

void loop() {
  unsigned long now = millis();

  bleLoop();   // process any incoming phone commands

  if (now - lastSensorRead >= SENSOR_READ_INTERVAL_MS) {
    lastSensorRead = now;

    sensorsRead(data);
    checkAlerts(data);

    if (data.alert) {
      displayShowAlert(data.alertMsg);
      // Send a dedicated alert message immediately, then the regular status
      if (!alertSentThisCycle) {
        bleNotifyAlert(data);
        alertSentThisCycle = true;
      }
    } else {
      alertSentThisCycle = false;
    }

    // Always send regular 1 Hz status so SBT / app sees a live stream
    bleSend(data);
  }

  displayUpdate(data, now);
}