// #pragma once

// #include <Arduino.h>
// #include <TFT_eSPI.h>

// // ─── Pin definitions ──────────────────────────────────────────────────────────
// // These must also be set in User_Setup.h (TFT_eSPI library config)
// // #define TFT_MOSI  23
// // #define TFT_SCLK  18
// // #define TFT_CS    15
// // #define TFT_DC     2
// // #define TFT_RST    4

// // ─── Test result type ────────────────────────────────────────────────────────
// struct TestResult {
//     const char* name;
//     bool        passed;
//     uint32_t    duration_ms;
// };

// // ─── Test suite ──────────────────────────────────────────────────────────────
// class GC9A01Test {
// public:
//     explicit GC9A01Test(TFT_eSPI& tft) : _tft(tft) {}

//     // Runs every test in sequence; prints results over Serial.
//     void runAll();

// private:
//     TFT_eSPI& _tft;

//     // Individual tests
//     TestResult testInit();
//     TestResult testFillScreen();
//     TestResult testColorBars();
//     TestResult testText();
//     TestResult testLines();
//     TestResult testCircles();
//     TestResult testGradient();
//     TestResult testCheckerboard();

//     // Helpers
//     void        printResult(const TestResult& r);
//     void        centreText(const char* str, int16_t y, uint16_t color, uint8_t size = 2);
//     static const char* passStr(bool ok) { return ok ? "PASS" : "FAIL"; }
// };