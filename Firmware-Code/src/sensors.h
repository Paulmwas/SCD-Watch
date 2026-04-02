#pragma once

#include <Arduino.h>

// ============================================================
//  SensorData — single struct passed everywhere
// ============================================================
struct SensorData {
  // MAX30102
  int32_t heartRate   = 0;
  int8_t  hrValid     = 0;
  int32_t spO2        = 0;
  int8_t  spO2Valid   = 0;

  // MLX90614
  float bodyTemp      = 0.0f;
  float ambientTemp   = 0.0f;

  // MPU9250
  float accelX        = 0.0f;
  float accelY        = 0.0f;
  float accelZ        = 0.0f;
  float totalAccel    = 0.0f;

  // Alert flag — set by checkAlerts()
  bool alert          = false;
  char alertMsg[64]   = "";
};

// ─── Sensor health flags (defined in sensors.cpp) ───────────
extern bool oledOk;
extern bool max30Ok;
extern bool mpuOk;
extern bool mlxOk;

// ─── Public API ─────────────────────────────────────────────
bool sensorsInit();         // call once in setup()
void sensorsRead(SensorData &d);  // call every loop tick
void checkAlerts(SensorData &d);  // sets d.alert + d.alertMsg
void i2cScan();             // prints found addresses to Serial
void beep(int ms = 100, int times = 1);