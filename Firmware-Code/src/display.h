#pragma once

#include "sensors.h"

// ─── Call once in setup() after OLED Wire.begin ──────────────
bool displayInit();

// ─── Call in setup() after sensorsInit() ─────────────────────
void displayShowBootScreen();
void displayShowStatus();

// ─── Call in loop() every tick ───────────────────────────────
void displayUpdate(const SensorData &d, unsigned long nowMs);

// ─── Alert banner (called from main when alert fires) ────────
void displayShowAlert(const char *msg);