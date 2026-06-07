#include "alerts.h"
#include "config.h"

// ─────────────────────────────────────────────────────────────
//  ALERT STATE MACHINE
// ─────────────────────────────────────────────────────────────

// Consecutive NONE readings needed to clear a CRITICAL latch
static int     consecutiveNone  = 0;
static AlertLevel latchedLevel  = NONE;

// ─────────────────────────────────────────────────────────────
//  PUBLIC: alertsInit
// ─────────────────────────────────────────────────────────────
void alertsInit() {
    consecutiveNone = 0;
    latchedLevel    = NONE;
    LOGF("[ALERTS] Thresholds: SpO2<%.0f%% crit, <%.0f%% warn, HR>%d/<% d, Temp<%.1f/>%.1f/drop>%.1f\n",
        ALERT_SPO2_CRITICAL, ALERT_SPO2_WARNING,
        ALERT_HR_HIGH, ALERT_HR_LOW,
        ALERT_TEMP_LOW, ALERT_TEMP_FEVER, ALERT_TEMP_DROP);
}

// ─────────────────────────────────────────────────────────────
//  PUBLIC: evaluateAlerts
// ─────────────────────────────────────────────────────────────
AlertState evaluateAlerts(const SensorReading& r, float gsrBaseline) {
    AlertState a;

    // ─── Evaluate individual thresholds ──────────────────────
    if (r.spo2 >= 0.0f) {
        if (r.spo2 < ALERT_SPO2_CRITICAL) {
            a.spo2Critical = true;
        } else if (r.spo2 < ALERT_SPO2_WARNING) {
            a.spo2Warning = true;
        }
    }

    if (r.hr > 0) {
        // HR high is only critical at rest (not during exercise)
        if (r.hr > ALERT_HR_HIGH && r.activity == STILL) {
            a.hrHigh = true;
        }
        if (r.hr < ALERT_HR_LOW) {
            a.hrLow = true;
        }
    }

    if (r.hrv_rmssd >= 0 && r.hrv_rmssd < (int)ALERT_HRV_RMSSD_LOW) {
        a.hrvLow = true;
    }

    if (r.tempValid && r.temp > 0.0f) {
        if (r.temp < ALERT_TEMP_LOW) {
            a.tempLow = true;
        }
        if (r.tempDelta < -ALERT_TEMP_DROP) {
            a.tempDrop = true;
        }
        if (r.temp > ALERT_TEMP_FEVER) {
            a.tempFever = true;
        }
    }

    if (r.gsrProxy > gsrBaseline * ALERT_GSR_RISE_RATIO) {
        a.gsrHigh = true;
    }

    // ─── Determine raw level before hysteresis ───────────────
    AlertLevel rawLevel = NONE;

    if (a.spo2Critical || a.hrHigh || a.tempLow || a.tempDrop || a.tempFever) {
        rawLevel = CRITICAL;
    } else if (a.spo2Warning || a.hrLow || a.hrvLow || a.gsrHigh) {
        rawLevel = WARNING;
    }

    // ─── Build reason string for primary trigger ──────────────
    if (a.spo2Critical) {
        snprintf(a.reason, sizeof(a.reason), "Oxygen is very low: %.0f%%", r.spo2);
    } else if (a.tempFever) {
        snprintf(a.reason, sizeof(a.reason), "High temperature: %.1f C", r.temp);
    } else if (a.tempLow) {
        snprintf(a.reason, sizeof(a.reason), "Low temperature: %.1f C", r.temp);
    } else if (a.tempDrop) {
        snprintf(a.reason, sizeof(a.reason), "Temperature is falling");
    } else if (a.hrHigh) {
        snprintf(a.reason, sizeof(a.reason), "Pulse is high: %d bpm", r.hr);
    } else if (a.spo2Warning) {
        snprintf(a.reason, sizeof(a.reason), "Oxygen is low: %.1f%%", r.spo2);
    } else if (a.hrLow) {
        snprintf(a.reason, sizeof(a.reason), "Pulse is low: %d bpm", r.hr);
    } else if (a.hrvLow) {
        snprintf(a.reason, sizeof(a.reason), "Body stress is elevated");
    } else if (a.gsrHigh) {
        snprintf(a.reason, sizeof(a.reason), "Body stress is elevated");
    } else {
        snprintf(a.reason, sizeof(a.reason), "Normal");
    }

    // ─── Hysteresis: CRITICAL latches until N consecutive NONE ──
    if (rawLevel == CRITICAL) {
        latchedLevel    = CRITICAL;
        consecutiveNone = 0;
    } else if (rawLevel == NONE && latchedLevel == CRITICAL) {
        consecutiveNone++;
        if (consecutiveNone >= ALERT_CLEAR_COUNT) {
            latchedLevel    = NONE;
            consecutiveNone = 0;
        }
        rawLevel = CRITICAL;   // maintain latch until cleared
    } else {
        consecutiveNone = 0;
        latchedLevel    = rawLevel;
    }

    a.level = (rawLevel > latchedLevel) ? rawLevel : latchedLevel;

    if (a.level > NONE) {
        LOGF("[ALERT] Level=%d Reason=%s\n", (int)a.level, a.reason);
    }

    return a;
}

// ─────────────────────────────────────────────────────────────
//  BUZZER — non-blocking state machine
// ─────────────────────────────────────────────────────────────

static AlertLevel buzzerCurrentLevel = NONE;
static uint32_t   buzzerStateMs      = 0;
static int        buzzerBeepCount    = 0;
static bool       buzzerOn           = false;
static uint32_t   silenceUntilMs     = 0;
static uint32_t   oneShotUntilMs     = 0;

void buzzerInit() {
    ledcSetup(BUZZER_CH, BUZZER_FREQ, BUZZER_RES);
    ledcAttachPin(BUZZER_PIN, BUZZER_CH);
    ledcWrite(BUZZER_CH, 0);
    LOGF("[BUZZER] Init on GPIO%d ch%d\n", BUZZER_PIN, BUZZER_CH);
}

static void buzzerOn_() {
    ledcWrite(BUZZER_CH, 128);   // 50% duty
    buzzerOn = true;
}

static void buzzerOff_() {
    ledcWrite(BUZZER_CH, 0);
    buzzerOn = false;
}

void buzzerSilenceFor(uint32_t durationMs) {
    silenceUntilMs = millis() + durationMs;
    oneShotUntilMs = 0;
    buzzerOff_();
    LOGF("[BUZZER] Silenced for %lu ms\n", durationMs);
}

void buzzerOneShot(uint16_t durationMs) {
    if (millis() < silenceUntilMs) return;
    oneShotUntilMs = millis() + durationMs;
    buzzerOn_();
}

void buzzerTick(AlertLevel level) {
    // User-requested silence overrides everything
    if (millis() < silenceUntilMs) {
        buzzerOff_();
        return;
    }

    if (oneShotUntilMs != 0) {
        if (millis() < oneShotUntilMs) {
            return;
        }
        oneShotUntilMs = 0;
        buzzerOff_();
    }

    if (level == NONE) {
        buzzerOff_();
        buzzerCurrentLevel = NONE;
        buzzerBeepCount    = 0;
        return;
    }

    uint32_t now = millis();

    if (level == WARNING) {
        // Single 200 ms beep every 2 s
        if (buzzerCurrentLevel != WARNING) {
            buzzerCurrentLevel = WARNING;
            buzzerStateMs      = now;
            buzzerBeepCount    = 0;
            buzzerOn_();
        }
        uint32_t elapsed = now - buzzerStateMs;
        if (buzzerOn && elapsed >= 200) {
            buzzerOff_();
        } else if (!buzzerOn && elapsed >= 2000) {
            buzzerStateMs = now;
            buzzerOn_();
        }
    } else {
        // CRITICAL: three rapid 100 ms beeps, 500 ms gap between groups
        if (buzzerCurrentLevel != CRITICAL) {
            buzzerCurrentLevel = CRITICAL;
            buzzerStateMs      = now;
            buzzerBeepCount    = 0;
            buzzerOn_();
        }
        uint32_t elapsed = now - buzzerStateMs;
        if (buzzerBeepCount < 3) {
            // Within the triple-beep sequence
            uint32_t beepPhase = elapsed % 200;   // 100 on + 100 off per beep
            uint32_t beepIdx   = elapsed / 200;
            if (beepIdx > (uint32_t)buzzerBeepCount) {
                buzzerBeepCount = (int)beepIdx;
                if (buzzerBeepCount < 3) {
                    buzzerOn_();
                } else {
                    buzzerOff_();
                }
            }
            if (beepPhase >= 100 && buzzerOn) {
                buzzerOff_();
            } else if (beepPhase < 100 && !buzzerOn && buzzerBeepCount < 3) {
                buzzerOn_();
            }
        } else {
            // Gap phase (500 ms) before repeating
            if (elapsed >= 3 * 200 + 500) {
                buzzerStateMs   = now;
                buzzerBeepCount = 0;
                buzzerOn_();
            }
        }
    }
}
