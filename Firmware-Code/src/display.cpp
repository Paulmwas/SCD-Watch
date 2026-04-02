#include "display.h"
#include "config.h"
#include "sensors.h"   // for oledOk, max30Ok, etc.

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

static Adafruit_SSD1306 oled(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

// ─── Page enum ───────────────────────────────────────────────
enum DisplayPage { PAGE_VITALS, PAGE_TEMP, PAGE_MOTION, PAGE_STATUS, PAGE_COUNT };
static DisplayPage currentPage  = PAGE_VITALS;
static unsigned long lastSwitch = 0;

// ─── Internal helpers ────────────────────────────────────────
static void cls() {
  oled.clearDisplay();
  oled.setTextColor(SSD1306_WHITE);
  oled.setTextSize(1);
}

static void header(const char *title) {
  oled.setCursor(0, 0);
  oled.println(title);
  oled.drawLine(0, 9, SCREEN_WIDTH, 9, SSD1306_WHITE);
  oled.setCursor(0, 13);
}

static void flush() {
  oled.display();
}

// ─────────────────────────────────────────────────────────────
//  PUBLIC: displayInit
// ─────────────────────────────────────────────────────────────
bool displayInit() {
  Serial.print("[SSD1306] Init... ");
  if (!oled.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR)) {
    Serial.println("FAILED");
    oledOk = false;
    return false;
  }
  oled.clearDisplay();
  oled.display();
  oledOk = true;
  Serial.println("OK");
  return true;
}

// ─────────────────────────────────────────────────────────────
//  PUBLIC: displayShowBootScreen
// ─────────────────────────────────────────────────────────────
void displayShowBootScreen() {
  if (!oledOk) return;
  cls();
  oled.setCursor(10, 8);  oled.println("  SCD Watch v1.0");
  oled.setCursor(20, 24); oled.println("Initializing...");
  oled.setCursor(5,  44); oled.println("Checking sensors...");
  flush();
  delay(1500);
}

// ─────────────────────────────────────────────────────────────
//  PUBLIC: displayShowStatus
// ─────────────────────────────────────────────────────────────
void displayShowStatus() {
  if (!oledOk) return;
  cls();
  header("Sensor Status");
  oled.printf("OLED    : %s\n", oledOk  ? "OK" : "FAIL");
  oled.printf("MAX30102: %s\n", max30Ok ? "OK" : "FAIL");
  oled.printf("MPU9250 : %s\n", mpuOk   ? "OK" : "FAIL");
  oled.printf("MLX90614: %s\n", mlxOk   ? "OK" : "FAIL");
  oled.print("BLE     : OK");
  flush();
}

// ─────────────────────────────────────────────────────────────
//  PAGE: Vitals (HR + SpO2)
// ─────────────────────────────────────────────────────────────
static void showVitalsPage(const SensorData &d) {
  cls();
  header("Vitals");
  if (max30Ok) {
    if (d.hrValid)   oled.printf("HR:   %d bpm\n",  (int)d.heartRate);
    else             oled.println("HR:   --- bpm");
    if (d.spO2Valid) oled.printf("SpO2: %d %%\n",   (int)d.spO2);
    else             oled.println("SpO2: --- %");
  } else {
    oled.println("MAX30102: N/A");
  }
  flush();
}

// ─────────────────────────────────────────────────────────────
//  PAGE: Temperature
// ─────────────────────────────────────────────────────────────
static void showTempPage(const SensorData &d) {
  cls();
  header("Temperature");
  if (mlxOk) {
    oled.printf("Body: %.1f C\n", d.bodyTemp);
    oled.printf("Amb:  %.1f C\n", d.ambientTemp);
    if      (d.bodyTemp >= THRESH_TEMP_HIGH) oled.println("! HIGH TEMP");
    else if (d.bodyTemp >  0 && d.bodyTemp <= THRESH_TEMP_LOW) oled.println("! LOW TEMP");
    else                                      oled.println("Status: Normal");
  } else {
    oled.println("MLX90614: N/A");
  }
  flush();
}

// ─────────────────────────────────────────────────────────────
//  PAGE: Motion / IMU
// ─────────────────────────────────────────────────────────────
static void showMotionPage(const SensorData &d) {
  cls();
  header("Motion");
  if (mpuOk) {
    oled.printf("aX: %.2f g\n", d.accelX);
    oled.printf("aY: %.2f g\n", d.accelY);
    oled.printf("aZ: %.2f g\n", d.accelZ);
    oled.printf("|a|:%.2f g\n", d.totalAccel);
  } else {
    oled.println("MPU9250: N/A");
  }
  flush();
}

// ─────────────────────────────────────────────────────────────
//  PUBLIC: displayShowAlert  (override current page briefly)
// ─────────────────────────────────────────────────────────────
void displayShowAlert(const char *msg) {
  if (!oledOk) return;
  cls();
  oled.setTextSize(1);
  oled.setCursor(0, 0);  oled.println("!! VOC ALERT !!");
  oled.drawLine(0, 9, SCREEN_WIDTH, 9, SSD1306_WHITE);
  oled.setCursor(0, 13); oled.println(msg);
  flush();
  delay(2000);   // hold alert screen for 2 s before resuming rotation
}

// ─────────────────────────────────────────────────────────────
//  PUBLIC: displayUpdate  (call every loop tick)
// ─────────────────────────────────────────────────────────────
void displayUpdate(const SensorData &d, unsigned long nowMs) {
  if (!oledOk) return;

  // Auto-rotate pages
  if (nowMs - lastSwitch >= DISPLAY_PAGE_MS) {
    currentPage = (DisplayPage)((currentPage + 1) % PAGE_COUNT);
    lastSwitch  = nowMs;
  }

  switch (currentPage) {
    case PAGE_VITALS: showVitalsPage(d);  break;
    case PAGE_TEMP:   showTempPage(d);    break;
    case PAGE_MOTION: showMotionPage(d);  break;
    case PAGE_STATUS: displayShowStatus(); break;
    default: break;
  }
}