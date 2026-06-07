#include "display.h"
#include "config.h"

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// ─── Display instance ─────────────────────────────────────────
static Adafruit_SSD1306 oled(OLED_WIDTH, OLED_HEIGHT, &Wire, OLED_RST);

// ─────────────────────────────────────────────────────────────
//  Text helpers
// ─────────────────────────────────────────────────────────────

// Horizontally centred text at the given y, size sz.
static void centerText(const char* str, int y, uint8_t sz = 1) {
    int16_t x1, y1;
    uint16_t w, h;
    oled.setTextSize(sz);
    oled.getTextBounds(str, 0, y, &x1, &y1, &w, &h);
    oled.setCursor((OLED_WIDTH - (int16_t)w) / 2, y);
    oled.print(str);
}

// Left-anchored text at (x, y).
static void atText(const char* str, int x, int y, uint8_t sz = 1) {
    oled.setTextSize(sz);
    oled.setCursor(x, y);
    oled.print(str);
}

// Inverted (black-on-white) header bar, full width, 11 px tall.
static void drawHeader(const char* title) {
    oled.fillRect(0, 0, OLED_WIDTH, 11, SSD1306_WHITE);
    oled.setTextColor(SSD1306_BLACK);
    centerText(title, 2, 1);
    oled.setTextColor(SSD1306_WHITE);
}

// ─────────────────────────────────────────────────────────────
//  PUBLIC: displayInit
//  Initialises Wire (shared with sensors) and the OLED.
//  Called first in setup() — sensors init after this.
// ─────────────────────────────────────────────────────────────
void displayInit() {
    Wire.begin(SDA_PIN, SCL_PIN);
    Wire.setClock(I2C_FREQ);

    if (!oled.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR)) {
        LOGF("[DISPLAY] SSD1306 FAILED at 0x%02X — check wiring & address\n", OLED_ADDR);
        return;
    }
    oled.clearDisplay();
    oled.setTextColor(SSD1306_WHITE);
    oled.display();
    LOGF("[DISPLAY] SSD1306 128x64 OK at 0x%02X\n", OLED_ADDR);
}

// ─────────────────────────────────────────────────────────────
//  PUBLIC: displayShowBoot
//  Top half: greeting.  Bottom half: status + animated dots.
// ─────────────────────────────────────────────────────────────
void displayShowBoot(const char* statusLine) {
    oled.clearDisplay();
    oled.setTextColor(SSD1306_WHITE);

    // ── TOP HALF — greeting ────────────────────────────────────
    centerText("Hello!", 1, 2);      // size 2 = 16 px tall
    centerText("SCD Watch", 20, 1);

    // Divider at midpoint
    oled.drawFastHLine(0, 30, OLED_WIDTH, SSD1306_WHITE);

    // ── BOTTOM HALF — current operation ───────────────────────
    centerText(statusLine, 34, 1);

    // Animated loading dots
    static uint8_t dotState = 0;
    dotState = (dotState + 1) & 0x03;
    for (int i = 0; i < 4; i++) {
        int dx = 52 + i * 8;
        if (i <= dotState)
            oled.fillCircle(dx, 56, 2, SSD1306_WHITE);
        else
            oled.drawCircle(dx, 56, 2, SSD1306_WHITE);
    }

    oled.display();
}

// ─────────────────────────────────────────────────────────────
//  PUBLIC: displayShowNormal
//  Brief "Ready" splash between boot and first displayUpdate.
// ─────────────────────────────────────────────────────────────
void displayShowNormal() {
    oled.clearDisplay();
    oled.setTextColor(SSD1306_WHITE);
    centerText("Ready", 24, 2);
    oled.display();
}

// ─────────────────────────────────────────────────────────────
//  PAGE 0 — Pulse & Oxygen
//  Left: HR  |  Right: SpO2
//  When no finger detected: shows "--" values + small hint at
//  the bottom so the carousel keeps moving normally.
//  Alert values shown inverted (white bg, black text).
// ─────────────────────────────────────────────────────────────
static void drawPulseOxygen(const SensorReading& r, const AlertState& a) {
    oled.clearDisplay();
    oled.setTextColor(SSD1306_WHITE);
    drawHeader("Pulse & Oxygen");

    // Vertical centre divider
    oled.drawFastVLine(63, 12, 40, SSD1306_WHITE);

    // ── Left: Heart Rate ──────────────────────────────────────
    atText("HR", 4, 13, 1);

    char hrText[8];
    snprintf(hrText, sizeof(hrText), r.hr > 0 ? "%d" : "--", r.hr);
    bool hrAlert = (r.hr > 0) && (r.hr > ALERT_HR_HIGH || r.hr < ALERT_HR_LOW);

    if (hrAlert) {
        oled.fillRect(0, 22, 62, 18, SSD1306_WHITE);
        oled.setTextColor(SSD1306_BLACK);
        atText(hrText, 3, 24, 2);
        oled.setTextColor(SSD1306_WHITE);
    } else {
        atText(hrText, 3, 24, 2);
    }
    atText("bpm", 4, 44, 1);

    // ── Right: SpO2 ───────────────────────────────────────────
    atText("SpO2", 67, 13, 1);

    char spo2Text[8];
    if (r.spo2 >= 0.0f)
        snprintf(spo2Text, sizeof(spo2Text), "%.0f", r.spo2);
    else
        snprintf(spo2Text, sizeof(spo2Text), "--");
    bool spo2Alert = (r.spo2 >= 0.0f && r.spo2 < ALERT_SPO2_WARNING);

    if (spo2Alert) {
        oled.fillRect(64, 22, 64, 18, SSD1306_WHITE);
        oled.setTextColor(SSD1306_BLACK);
        atText(spo2Text, 67, 24, 2);
        oled.setTextColor(SSD1306_WHITE);
    } else {
        atText(spo2Text, 67, 24, 2);
    }
    atText("%", 110, 44, 1);

    // Small footer: prompt when no finger, steady confirmation when reading
    oled.drawFastHLine(0, 52, OLED_WIDTH, SSD1306_WHITE);
    if (max30Ok && !r.fingerPresent) {
        centerText("Place finger on sensor", 55, 1);
    } else {
        centerText("Keep still while reading", 55, 1);
    }
}

// ─────────────────────────────────────────────────────────────
//  PAGE 1 — Body Temperature
//  Header + centred value only. Nothing else.
//  Alert value shown inverted.
// ─────────────────────────────────────────────────────────────
static void drawBodyTemp(const SensorReading& r, const AlertState& a) {
    oled.clearDisplay();
    oled.setTextColor(SSD1306_WHITE);
    drawHeader("Body Temperature");

    char tempText[12];
    if (r.tempValid && r.temp > 0.0f) {
        snprintf(tempText, sizeof(tempText), "%.1f C", r.temp);
        bool tempAlert = a.tempFever || a.tempLow;

        if (tempAlert) {
            int16_t x1, y1; uint16_t w, h;
            oled.setTextSize(2);
            oled.getTextBounds(tempText, 0, 26, &x1, &y1, &w, &h);
            int bx = (OLED_WIDTH - (int16_t)w) / 2 - 2;
            oled.fillRect(bx, 22, (int16_t)w + 4, 20, SSD1306_WHITE);
            oled.setTextColor(SSD1306_BLACK);
            centerText(tempText, 26, 2);
            oled.setTextColor(SSD1306_WHITE);
        } else {
            centerText(tempText, 26, 2);
        }
    } else {
        centerText("--.- C", 26, 2);
    }
}

// ─────────────────────────────────────────────────────────────
//  PAGE 2 — Status (MPU-based, plain language)
// ─────────────────────────────────────────────────────────────
static void drawStatus(const SensorReading& r) {
    oled.clearDisplay();
    oled.setTextColor(SSD1306_WHITE);
    drawHeader("Status");

    const char* headline;
    const char* subtitle;

    switch (r.activity) {
        case ACTIVE:
            headline = "Too much movement";
            subtitle = "Please rest";
            break;
        case MOVING:
            headline = "Movement detected";
            subtitle = "Hold still to read";
            break;
        default:
            headline = "All steady";
            subtitle = "Readings are reliable";
            break;
    }

    centerText(headline, 15, 1);
    centerText(subtitle, 27, 1);

    oled.drawFastHLine(0, 52, OLED_WIDTH, SSD1306_WHITE);
    centerText(r.gps.fix ? "Location ready" : "Finding location...", 55, 1);
}

// ─────────────────────────────────────────────────────────────
//  WARNING overlay banner
//  Drawn over the bottom of any normal page when alert=WARNING.
// ─────────────────────────────────────────────────────────────
static void drawWarningBanner(const AlertState& a) {
    oled.fillRect(0, 53, OLED_WIDTH, 11, SSD1306_WHITE);
    oled.setTextColor(SSD1306_BLACK);
    // Truncate reason to 20 chars so it fits on one line
    char buf[22];
    snprintf(buf, sizeof(buf), "! %.19s", a.reason);
    centerText(buf, 55, 1);
    oled.setTextColor(SSD1306_WHITE);
}

// ─────────────────────────────────────────────────────────────
//  CRITICAL full-screen alert
//  Alternates inverted/normal at 2 Hz for visual pulse.
// ─────────────────────────────────────────────────────────────
static bool critPulse = false;

static void drawCritical(const SensorReading& r, const AlertState& a) {
    critPulse = !critPulse;
    oled.clearDisplay();
    oled.setTextColor(SSD1306_WHITE);

    // Flashing border
    if (critPulse) {
        oled.drawRect(0, 0, OLED_WIDTH, OLED_HEIGHT, SSD1306_WHITE);
    }

    // Header: inverted when pulsing
    if (critPulse) {
        oled.fillRect(0, 0, OLED_WIDTH, 11, SSD1306_WHITE);
        oled.setTextColor(SSD1306_BLACK);
        centerText("!! ALERT !!", 2, 1);
        oled.setTextColor(SSD1306_WHITE);
    } else {
        centerText("!! ALERT !!", 2, 1);
    }

    // Primary reason
    centerText(a.reason, 14, 1);

    // Key values
    char buf[28];
    int y = 26;
    if (r.hr > 0 && r.spo2 >= 0.0f) {
        snprintf(buf, sizeof(buf), "HR:%d  SpO2:%.0f%%", r.hr, r.spo2);
        centerText(buf, y, 1); y += 10;
    } else if (r.hr > 0) {
        snprintf(buf, sizeof(buf), "HR: %d bpm", r.hr);
        centerText(buf, y, 1); y += 10;
    }
    if (r.tempValid && r.temp > 0.0f) {
        snprintf(buf, sizeof(buf), "Temp: %.1f C", r.temp);
        centerText(buf, y, 1);
    }

    // Call to action at bottom — flashes
    oled.drawFastHLine(0, 52, OLED_WIDTH, SSD1306_WHITE);
    if (critPulse) {
        oled.fillRect(0, 53, OLED_WIDTH, 11, SSD1306_WHITE);
        oled.setTextColor(SSD1306_BLACK);
        centerText(">> SEEK CARE <<", 55, 1);
        oled.setTextColor(SSD1306_WHITE);
    } else {
        centerText(">> SEEK CARE <<", 55, 1);
    }
}

// ─────────────────────────────────────────────────────────────
//  PUBLIC: displayUpdate — called at 2 Hz from main loop
//
//  Alert behaviour:
//    - When the alert level rises, a 5 s window opens.
//    - During that window the full alert screen / banner is shown.
//    - After the window closes the carousel resumes normally,
//      even if the condition is still active.
//    - If the level rises again the window resets.
// ─────────────────────────────────────────────────────────────
void displayUpdate(const SensorReading& r, const AlertState& a, bool /*bleConn*/) {
    static AlertLevel lastLevel    = NONE;
    static uint32_t   alertShownAt = 0;

    // Reset the display window whenever the level escalates
    if (a.level > NONE && a.level != lastLevel) {
        alertShownAt = millis();
    }
    lastLevel = a.level;

    bool inAlertWindow = (a.level > NONE) &&
                         (millis() - alertShownAt < ALERT_DISPLAY_MS);

    if (inAlertWindow && a.level == CRITICAL) {
        drawCritical(r, a);
        oled.display();
        return;
    }

    // Normal carousel — always runs once the alert window closes
    uint8_t page = (millis() / 4000UL) % 3;
    switch (page) {
        case 0: drawPulseOxygen(r, a); break;
        case 1: drawBodyTemp(r, a);    break;
        default: drawStatus(r);        break;
    }

    // Warning banner overlays the active page for its window only
    if (inAlertWindow && a.level == WARNING) {
        drawWarningBanner(a);
    }

    oled.display();
}
