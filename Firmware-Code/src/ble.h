#pragma once

#include "sensors.h"

// ─── Call once in setup() ────────────────────────────────────
void bleInit();

// ─── Send sensor data as JSON over NUS TX characteristic ─────
void bleSend(const SensorData &d);

// ─── Send a one-off alert message ────────────────────────────
void bleNotifyAlert(const SensorData &d);

// ─── Returns true when a phone is connected ──────────────────
bool bleConnected();

// ─── Call in loop() — processes any incoming phone commands ──
void bleLoop();