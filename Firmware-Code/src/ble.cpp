/**
 * ble.cpp — SCD Watch BLE Communication
 *
 * Protocol: Nordic UART Service (NUS) with newline-terminated JSON frames.
 * Modelled after the EVSE BLE pattern (compact envelope + message types).
 *
 * Message envelope:
 *   {"t":"<type>","id":"<id>","ts":<millis>,"p":{...}}\n
 *
 * Message types (t field):
 *   "st"    — periodic sensor status push  (ESP32 → Phone, every 1 s)
 *   "alert" — VOC threshold breach         (ESP32 → Phone, on event)
 *   "ack"   — response to a phone command  (ESP32 → Phone)
 *   "err"   — error response               (ESP32 → Phone)
 *
 * Commands the phone can send (Phone → ESP32):
 *   {"t":"cmd","id":"cmd-1","p":{"cmd":"get_status"}}
 *   {"t":"cmd","id":"cmd-2","p":{"cmd":"reset_alert"}}
 *   {"t":"cmd","id":"cmd-3","p":{"cmd":"set_thresh","spo2":94,"hr_hi":120}}
 */

#include "ble.h"
#include "config.h"

#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>
#include <Arduino.h>

// ─── BLE objects ─────────────────────────────────────────────
static BLEServer         *pServer  = nullptr;
static BLECharacteristic *pTxChar  = nullptr;   // ESP32 → Phone (notify)
static BLECharacteristic *pRxChar  = nullptr;   // Phone → ESP32 (write)
static bool               _connected = false;

// ─── Incoming command buffer ──────────────────────────────────
static char   _rxBuf[512];
static int    _rxIdx = 0;

// ─── Message counter for unique IDs ──────────────────────────
static uint32_t _msgId = 0;

// ─────────────────────────────────────────────────────────────
//  FORWARD DECLARATIONS
// ─────────────────────────────────────────────────────────────
static void processCommand(const char *json);
static void sendRaw(const char *msg);

// ─────────────────────────────────────────────────────────────
//  RX Callback — called when phone writes to NUS RX characteristic
// ─────────────────────────────────────────────────────────────
class SCDRxCallbacks : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic *pChar) override {
    std::string val = pChar->getValue();
    for (char c : val) {
      if (c == '\n' || _rxIdx >= 510) {
        _rxBuf[_rxIdx] = '\0';
        if (_rxIdx > 0) {
          Serial.printf("[BLE] RX: %s\n", _rxBuf);
          processCommand(_rxBuf);
        }
        _rxIdx = 0;
      } else {
        _rxBuf[_rxIdx++] = c;
      }
    }
  }
};

// ─────────────────────────────────────────────────────────────
//  Connection Callbacks
// ─────────────────────────────────────────────────────────────
class SCDServerCallbacks : public BLEServerCallbacks {
  void onConnect(BLEServer *server) override {
    _connected = true;
    Serial.println("[BLE] Client connected");
    // Small delay then send initial status — phone expects it within 2 s
    delay(500);
    // Status will be sent by main loop on next tick
  }
  void onDisconnect(BLEServer *server) override {
    _connected = false;
    Serial.println("[BLE] Client disconnected — restarting advertising");
    server->startAdvertising();
  }
};

// ─────────────────────────────────────────────────────────────
//  INTERNAL: send raw null-terminated string + newline over TX
// ─────────────────────────────────────────────────────────────
static void sendRaw(const char *msg) {
  if (!_connected || !pTxChar) return;

  // Chunk into 20-byte packets for MTU safety.
  // Even if MTU negotiation succeeds, chunking guarantees delivery
  // on all phone BLE stacks (Android / iOS differ in MTU behaviour).
  size_t len = strlen(msg);
  size_t offset = 0;
  const size_t CHUNK = 20;

  while (offset < len) {
    size_t chunkLen = min(CHUNK, len - offset);
    pTxChar->setValue((uint8_t*)(msg + offset), chunkLen);
    pTxChar->notify();
    offset += chunkLen;
    delay(10);  // give the BLE stack time to flush each packet
  }

  // Send the newline terminator as its own packet
  pTxChar->setValue((uint8_t*)"\n", 1);
  pTxChar->notify();
  delay(10);

  Serial.printf("[BLE] TX: %s\n", msg);
}

// ─────────────────────────────────────────────────────────────
//  INTERNAL: build the status payload from SensorData
//
//  Envelope:
//  {"t":"st","id":"st-N","ts":<ms>,"p":{
//    "hr":<bpm>,"hrV":<0|1>,
//    "spo2":<pct>,"spo2V":<0|1>,
//    "temp":<C>,"amb":<C>,
//    "ax":<g>,"ay":<g>,"az":<g>,"a":<g>,
//    "alert":<0|1>,"msg":"<text>"
//  }}
// ─────────────────────────────────────────────────────────────
static void buildStatusJSON(const SensorData &d, char *buf, size_t bufLen) {
  _msgId++;
  snprintf(buf, bufLen,
    "{\"t\":\"st\",\"id\":\"st-%lu\",\"ts\":%lu,"
    "\"p\":{"
      "\"hr\":%d,\"hrV\":%d,"
      "\"spo2\":%d,\"spo2V\":%d,"
      "\"temp\":%.1f,\"amb\":%.1f,"
      "\"ax\":%.2f,\"ay\":%.2f,\"az\":%.2f,\"a\":%.2f,"
      "\"alert\":%d,\"msg\":\"%s\""
    "}}",
    (unsigned long)_msgId,
    (unsigned long)millis(),
    (int)d.heartRate,  (int)d.hrValid,
    (int)d.spO2,       (int)d.spO2Valid,
    d.bodyTemp,        d.ambientTemp,
    d.accelX, d.accelY, d.accelZ, d.totalAccel,
    d.alert ? 1 : 0,
    d.alert ? d.alertMsg : ""
  );
}

// ─────────────────────────────────────────────────────────────
//  INTERNAL: build alert payload
//
//  {"t":"alert","id":"alert-N","ts":<ms>,"p":{"msg":"<text>","spo2":<n>,"hr":<n>,"temp":<f>}}
// ─────────────────────────────────────────────────────────────
static void buildAlertJSON(const SensorData &d, char *buf, size_t bufLen) {
  _msgId++;
  snprintf(buf, bufLen,
    "{\"t\":\"alert\",\"id\":\"alert-%lu\",\"ts\":%lu,"
    "\"p\":{"
      "\"msg\":\"%s\","
      "\"spo2\":%d,\"hr\":%d,\"temp\":%.1f"
    "}}",
    (unsigned long)_msgId,
    (unsigned long)millis(),
    d.alertMsg,
    (int)d.spO2,
    (int)d.heartRate,
    d.bodyTemp
  );
}

// ─────────────────────────────────────────────────────────────
//  INTERNAL: send ACK to a command
// ─────────────────────────────────────────────────────────────
static void sendAck(const char *cmdId, bool ok, const char *errMsg = "") {
  char buf[128];
  _msgId++;
  if (ok) {
    snprintf(buf, sizeof(buf),
      "{\"t\":\"ack\",\"id\":\"ack-%lu\",\"p\":{\"id\":\"%s\",\"ok\":1}}",
      (unsigned long)_msgId, cmdId);
  } else {
    snprintf(buf, sizeof(buf),
      "{\"t\":\"err\",\"id\":\"err-%lu\",\"p\":{\"id\":\"%s\",\"ok\":0,\"msg\":\"%s\"}}",
      (unsigned long)_msgId, cmdId, errMsg);
  }
  sendRaw(buf);
}

// ─────────────────────────────────────────────────────────────
//  INTERNAL: process incoming command from phone
//
//  Supported commands:
//    get_status   — phone requests an immediate status push
//    reset_alert  — clear the alert flag on OLED
//    set_thresh   — override thresholds at runtime (future)
//    ping         — connectivity check, returns pong ack
// ─────────────────────────────────────────────────────────────
static void processCommand(const char *json) {
  // Simple substring-based parsing — avoids pulling in a JSON lib.
  // Robust enough for the small, well-defined command set.

  // Extract "id" field for ACK routing
  char cmdId[32] = "unknown";
  const char *idPtr = strstr(json, "\"id\":\"");
  if (idPtr) {
    idPtr += 6;
    int i = 0;
    while (*idPtr && *idPtr != '"' && i < 31) cmdId[i++] = *idPtr++;
    cmdId[i] = '\0';
  }

  // Extract "cmd" field
  const char *cmdPtr = strstr(json, "\"cmd\":\"");
  if (!cmdPtr) {
    sendAck(cmdId, false, "missing cmd field");
    return;
  }
  cmdPtr += 7;

  if (strncmp(cmdPtr, "get_status", 10) == 0) {
    // Handled by main loop on next tick — just ACK
    sendAck(cmdId, true);
    Serial.println("[BLE] CMD: get_status");

  } else if (strncmp(cmdPtr, "reset_alert", 11) == 0) {
    sendAck(cmdId, true);
    Serial.println("[BLE] CMD: reset_alert");

  } else if (strncmp(cmdPtr, "ping", 4) == 0) {
    sendAck(cmdId, true);
    Serial.println("[BLE] CMD: ping → pong");

  } else {
    sendAck(cmdId, false, "unknown command");
    Serial.printf("[BLE] CMD: unknown — %s\n", cmdPtr);
  }
}

// ─────────────────────────────────────────────────────────────
//  PUBLIC: bleInit
// ─────────────────────────────────────────────────────────────
void bleInit() {
  Serial.printf("[BLE] Starting \"%s\" with NUS UUIDs...\n", BLE_DEVICE_NAME);

  BLEDevice::init(BLE_DEVICE_NAME);
  BLEDevice::setMTU(512);

  pServer = BLEDevice::createServer();
  pServer->setCallbacks(new SCDServerCallbacks());

  // NUS Service — 8 handles covers service + 2 characteristics + 2 CCCDs + spare
  BLEService *pService = pServer->createService(BLEUUID(NUS_SERVICE_UUID), 8);

  // TX characteristic — ESP32 notifies phone with sensor JSON
  pTxChar = pService->createCharacteristic(
    NUS_CHAR_UUID_TX,
    BLECharacteristic::PROPERTY_NOTIFY
  );
  pTxChar->addDescriptor(new BLE2902());

  // RX characteristic — phone writes commands to ESP32
  pRxChar = pService->createCharacteristic(
    NUS_CHAR_UUID_RX,
    BLECharacteristic::PROPERTY_WRITE |
    BLECharacteristic::PROPERTY_WRITE_NR
  );
  pRxChar->setCallbacks(new SCDRxCallbacks());

  pService->start();

  BLEAdvertising *pAdv = BLEDevice::getAdvertising();
  pAdv->addServiceUUID(NUS_SERVICE_UUID);
  pAdv->setScanResponse(true);
  pAdv->setMinPreferred(0x06);
  pAdv->setMaxPreferred(0x12);
  BLEDevice::startAdvertising();

  Serial.println("[BLE] Advertising — ready for SBT or nRF Connect");
  Serial.printf("[BLE] Service: %s\n", NUS_SERVICE_UUID);
  Serial.printf("[BLE] TX (notify): %s\n", NUS_CHAR_UUID_TX);
  Serial.printf("[BLE] RX (write):  %s\n", NUS_CHAR_UUID_RX);
}

// ─────────────────────────────────────────────────────────────
//  PUBLIC: bleSend  — periodic 1 Hz status push
// ─────────────────────────────────────────────────────────────
void bleSend(const SensorData &d) {
  if (!_connected) return;
  char buf[320];
  buildStatusJSON(d, buf, sizeof(buf));
  sendRaw(buf);
}

// ─────────────────────────────────────────────────────────────
//  PUBLIC: bleNotifyAlert  — immediate alert push on threshold breach
// ─────────────────────────────────────────────────────────────
void bleNotifyAlert(const SensorData &d) {
  if (!_connected) return;
  char buf[200];
  buildAlertJSON(d, buf, sizeof(buf));
  sendRaw(buf);
}

// ─────────────────────────────────────────────────────────────
//  PUBLIC: bleLoop  — call every loop tick (non-blocking)
// ─────────────────────────────────────────────────────────────
void bleLoop() {
  // Currently the RX callback handles incoming data inline.
  // Reserved for future keep-alive / watchdog logic.
}

// ─────────────────────────────────────────────────────────────
//  PUBLIC: bleConnected
// ─────────────────────────────────────────────────────────────
bool bleConnected() {
  return _connected;
}