#include "ble.h"
#include "config.h"

#include <NimBLEDevice.h>
#include <Arduino.h>

// ─── BLE objects ─────────────────────────────────────────────
static NimBLEServer*         pServer        = nullptr;
static NimBLECharacteristic* pTxChar        = nullptr;
static NimBLECharacteristic* pRxChar        = nullptr;
static bool                  connected      = false;
static bool                  justConnected  = false;  // cleared after first read

// ─── RX command queue ─────────────────────────────────────────
// Stores a single pending command; the main loop drains it.
static char    rxPendingCmd[64]  = {0};
static bool    rxHasCmd          = false;
static bool    alertResetPending = false;

// ─────────────────────────────────────────────────────────────
//  RX Callback — called from NimBLE task on write
// ─────────────────────────────────────────────────────────────
class RxCallbacks : public NimBLECharacteristicCallbacks {
    void onWrite(NimBLECharacteristic* pChar) override {
        std::string val = pChar->getValue();
        if (val.length() == 0 || val.length() >= sizeof(rxPendingCmd)) return;
        memcpy(rxPendingCmd, val.c_str(), val.length());
        rxPendingCmd[val.length()] = '\0';
        rxHasCmd = true;
        LOGF("[BLE] RX: %s\n", rxPendingCmd);
    }
};

// ─────────────────────────────────────────────────────────────
//  Server Callbacks
// ─────────────────────────────────────────────────────────────
class ServerCallbacks : public NimBLEServerCallbacks {
    void onConnect(NimBLEServer* svr) override {
        connected     = true;
        justConnected = true;
        LOGF("[BLE] Client connected\n");
    }
    void onDisconnect(NimBLEServer* svr) override {
        connected = false;
        LOGF("[BLE] Client disconnected — restarting advertising\n");
        NimBLEDevice::startAdvertising();
    }
};

// ─────────────────────────────────────────────────────────────
//  INTERNAL: send raw ACK string
// ─────────────────────────────────────────────────────────────
static void sendRaw(const char* msg) {
    if (!connected || !pTxChar) return;
    const size_t len = strlen(msg);
    for (size_t i = 0; i < len; i += BLE_CHUNK_SIZE) {
        size_t sz = (i + BLE_CHUNK_SIZE < len) ? BLE_CHUNK_SIZE : (len - i);
        pTxChar->setValue((uint8_t*)(msg + i), sz);
        pTxChar->notify();
        delay(BLE_CHUNK_DELAY_MS);
    }
}

// ─────────────────────────────────────────────────────────────
//  INTERNAL: process a single RX command
// ─────────────────────────────────────────────────────────────
static void processCommand(const char* json) {
    char ack[64];

    if (strstr(json, "\"ping\"")) {
        snprintf(ack, sizeof(ack), "{\"t\":\"ack\",\"p\":{\"cmd\":\"ping\"}}\n");
        sendRaw(ack);
        LOGF("[BLE] CMD: ping\n");

    } else if (strstr(json, "\"get_status\"")) {
        // Main loop will send on next cycle — just ACK
        snprintf(ack, sizeof(ack), "{\"t\":\"ack\",\"p\":{\"cmd\":\"get_status\"}}\n");
        sendRaw(ack);
        LOGF("[BLE] CMD: get_status\n");

    } else if (strstr(json, "\"reset_alert\"")) {
        alertResetPending = true;
        snprintf(ack, sizeof(ack), "{\"t\":\"ack\",\"p\":{\"cmd\":\"reset_alert\"}}\n");
        sendRaw(ack);
        LOGF("[BLE] CMD: reset_alert\n");

    } else {
        snprintf(ack, sizeof(ack), "{\"t\":\"err\",\"p\":{\"msg\":\"unknown cmd\"}}\n");
        sendRaw(ack);
        LOGF("[BLE] CMD: unknown — %s\n", json);
    }
}

// ─────────────────────────────────────────────────────────────
//  PUBLIC: bleInit
// ─────────────────────────────────────────────────────────────
void bleInit() {
    LOGF("[BLE] Initialising NimBLE \"%s\"\n", DEVICE_NAME);

    NimBLEDevice::init(DEVICE_NAME);
    NimBLEDevice::setPower(ESP_PWR_LVL_P9);   // max TX power

    pServer = NimBLEDevice::createServer();
    pServer->setCallbacks(new ServerCallbacks());

    NimBLEService* pService = pServer->createService(NUS_SERVICE_UUID);

    // TX: ESP32 → phone (notify)
    pTxChar = pService->createCharacteristic(
        NUS_TX_UUID,
        NIMBLE_PROPERTY::NOTIFY
    );

    // RX: phone → ESP32 (write)
    pRxChar = pService->createCharacteristic(
        NUS_RX_UUID,
        NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR
    );
    pRxChar->setCallbacks(new RxCallbacks());

    pService->start();

    NimBLEAdvertising* pAdv = NimBLEDevice::getAdvertising();
    pAdv->addServiceUUID(NUS_SERVICE_UUID);
    pAdv->setScanResponse(true);
    pAdv->start();

    LOGF("[BLE] Advertising — service %s\n", NUS_SERVICE_UUID);
    LOGF("[BLE] TX (notify): %s\n", NUS_TX_UUID);
    LOGF("[BLE] RX (write):  %s\n", NUS_RX_UUID);
}

// ─────────────────────────────────────────────────────────────
//  PUBLIC: bleIsConnected
// ─────────────────────────────────────────────────────────────
bool bleIsConnected() {
    return connected;
}

// ─────────────────────────────────────────────────────────────
//  PUBLIC: bleJustConnected — consume-once flag
//  Returns true on the first call after a new connection.
//  Lets main.cpp send an immediate status packet (EVSE protocol).
// ─────────────────────────────────────────────────────────────
bool bleJustConnected() {
    if (!justConnected) return false;
    justConnected = false;
    return true;
}

// ─────────────────────────────────────────────────────────────
//  PUBLIC: bleSendPayload
//  Chunks JSON into BLE_CHUNK_SIZE packets — mandatory for MTU safety.
//  The 10 ms delay() here is the ONLY permitted delay() in the codebase.
// ─────────────────────────────────────────────────────────────
void bleSendPayload(const String& json) {
    if (!connected || !pTxChar) return;

    size_t len = json.length();
    if (len < 20) {
        LOGF("[BLE] TX blocked — payload too short (%u bytes): '%s'\n",
             (unsigned)len, json.c_str());
        return;
    }

    LOGF("[BLE] TX (%u bytes): %s", (unsigned)len, json.c_str());

    for (size_t i = 0; i < len; i += BLE_CHUNK_SIZE) {
        size_t chunkLen = (i + BLE_CHUNK_SIZE < len) ? BLE_CHUNK_SIZE : (len - i);
        pTxChar->setValue((uint8_t*)(json.c_str() + i), chunkLen);
        pTxChar->notify();
        delay(BLE_CHUNK_DELAY_MS);   // only permitted delay() in codebase
    }
}

// ─────────────────────────────────────────────────────────────
//  PUBLIC: bleProcessCommands
// ─────────────────────────────────────────────────────────────
void bleProcessCommands() {
    if (!rxHasCmd) return;
    rxHasCmd = false;
    processCommand(rxPendingCmd);
}

// ─────────────────────────────────────────────────────────────
//  PUBLIC: bleTakeAlertResetRequest
// ─────────────────────────────────────────────────────────────
bool bleTakeAlertResetRequest() {
    if (!alertResetPending) return false;
    alertResetPending = false;
    return true;
}
