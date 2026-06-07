#pragma once

#include <Arduino.h>
#include "config.h"
#include "sensors.h"
#include "alerts.h"

// ─── Public API ──────────────────────────────────────────────

// Call once in setup() before any other display function.
void displayInit();

// Boot progress screen — shown during initialisation sequence.
void displayShowBoot(const char* statusLine);

// Switch to the normal monitoring screen (call after boot).
void displayShowNormal();

// Main update — call at DISPLAY_UPDATE_MS cadence.
// Selects Normal / Warning / Critical screen based on alert.level.
void displayUpdate(const SensorReading& r, const AlertState& a, bool bleConnected);
