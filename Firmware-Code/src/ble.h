#pragma once

#include <Arduino.h>
#include "sensors.h"
#include "alerts.h"

// ─── Public API ──────────────────────────────────────────────

// Initialise NimBLE NUS server and start advertising.
void bleInit();

// Returns true when a phone is connected.
bool bleIsConnected();

// Returns true exactly once per new connection — consumed on read.
// Use to send an immediate status push when the app connects (EVSE protocol).
bool bleJustConnected();

// Transmit a JSON string over the NUS TX characteristic.
// Automatically chunks into BLE_CHUNK_SIZE packets with BLE_CHUNK_DELAY_MS yields.
void bleSendPayload(const String& json);

// Process any pending RX commands from the phone.
// Call each main loop iteration (non-blocking).
void bleProcessCommands();

// True if the mobile app has requested an alert reset this cycle.
// Clears the flag after reading — consume once.
bool bleTakeAlertResetRequest();
