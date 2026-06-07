#include "sensors.h"
#include "config.h"
#include "utils.h"

#include <Wire.h>
#include <Adafruit_MLX90614.h>
#include <MPU9250.h>

// MAX30105 redefines I2C_BUFFER_LENGTH to 32; undef first to keep ESP32's 128-byte buffer.
#undef I2C_BUFFER_LENGTH
#include "MAX30105.h"
#include "heartRate.h"

// ─── Sensor objects ──────────────────────────────────────────
static MAX30105       particleSensor;
static Adafruit_MLX90614 mlx;
static MPU9250        mpu;

// ─── Sensor health flags ─────────────────────────────────────
bool max30Ok = false;
bool mlxOk   = false;
bool mpuOk   = false;

// ─── MAX30102 state ──────────────────────────────────────────
static uint32_t   lastBeat       = 0;
static bool       fingerPresent  = false;
static float      hrSmoothed     = 72.0f;
static float      spo2Smoothed   = 98.0f;
static float      piSmoothed     = 3.0f;
static RingBuffer rrBuf;

// IIR DC tracking for SpO2/PI computation
static float irDC  = 0.0f;
static float redDC = 0.0f;

// ─── MLX90614 state ──────────────────────────────────────────
static float tempSmoothed  = 36.5f;
static MovingAvg<60> tempBaselineAvg;  // 60-reading (~60s) rolling baseline
static bool tempValid = false;
static uint32_t lastValidTempMs = 0;

// ─── MPU9250 state ───────────────────────────────────────────
static float accelSmoothed = 0.0f;

// ─── GSR proxy baseline ──────────────────────────────────────
static float gsrBaseline = 2.0f;

// ─────────────────────────────────────────────────────────────
//  I2C SCAN
// ─────────────────────────────────────────────────────────────
void i2cScan() {
    LOGF("I2C scan:\n");
    int found = 0;
    for (uint8_t addr = 1; addr < 127; addr++) {
        Wire.beginTransmission(addr);
        if (Wire.endTransmission() == 0) {
            LOGF("  Found device at 0x%02X\n", addr);
            found++;
        }
    }
    if (found == 0) LOGF("  No devices found — check wiring!\n");
    LOGF("\n");
}

// ─────────────────────────────────────────────────────────────
//  INIT — MAX30102
// ─────────────────────────────────────────────────────────────
static bool initMAX30102() {
    LOGF("[MAX30102] Init... ");
    if (!particleSensor.begin(Wire, I2C_SPEED_FAST)) {
        LOGF("FAILED\n");
        return false;
    }
    particleSensor.setup(
        MAX30_LED_BRIGHT,
        MAX30_SAMPLE_AVG,
        MAX30_LED_MODE,
        MAX30_SAMPLE_RATE,
        MAX30_PULSE_WIDTH,
        MAX30_ADC_RANGE
    );
    particleSensor.setPulseAmplitudeRed(0x0A);
    particleSensor.setPulseAmplitudeGreen(0);
    LOGF("OK\n");
    return true;
}

// ─────────────────────────────────────────────────────────────
//  INIT — MLX90614
// ─────────────────────────────────────────────────────────────
static bool initMLX90614() {
    LOGF("[MLX90614] Init... ");
    if (!mlx.begin()) {
        LOGF("FAILED\n");
        return false;
    }
    LOGF("OK\n");
    return true;
}

// ─────────────────────────────────────────────────────────────
//  INIT — MPU9250
// ─────────────────────────────────────────────────────────────
static bool initMPU9250() {
    LOGF("[MPU9250] Init... ");
    if (!mpu.setup(MPU_ADDR)) {
        LOGF("FAILED\n");
        return false;
    }
    LOGF("OK\n");
    return true;
}

// ─────────────────────────────────────────────────────────────
//  PUBLIC: sensorsInit
// ─────────────────────────────────────────────────────────────
bool sensorsInit() {
    pinMode(BUZZER_PIN, OUTPUT);
    digitalWrite(BUZZER_PIN, LOW);

    Wire.begin(SDA_PIN, SCL_PIN);
    Wire.setClock(I2C_FREQ);

    i2cScan();

    max30Ok = initMAX30102();
    mlxOk   = initMLX90614();
    mpuOk   = initMPU9250();

    bool anyOk = max30Ok || mlxOk || mpuOk;
    if (!anyOk) {
        LOG("[SENSORS] ERROR: All sensors failed — check I2C wiring!");
    }
    return anyOk;
}

// ─────────────────────────────────────────────────────────────
//  INTERNAL: non-blocking MAX30102 FIFO drain
// ─────────────────────────────────────────────────────────────
static void updateMAX30102() {
    if (!max30Ok) return;

    particleSensor.check();   // drain hardware FIFO into library buffer

    while (particleSensor.available()) {
        uint32_t ir  = particleSensor.getIR();
        uint32_t red = particleSensor.getRed();
        particleSensor.nextSample();

        // Finger detection
        if (ir < MAX30_FINGER_THRESH) {
            fingerPresent = false;
            rrBuf.reset();
            continue;
        }
        fingerPresent = true;

        // Update IIR DC baselines (time constant ~10 samples)
        irDC  = irDC  * 0.95f + (float)ir  * 0.05f;
        redDC = redDC * 0.95f + (float)red * 0.05f;

        // AC components
        float irAC  = (float)ir  - irDC;
        float redAC = (float)red - redDC;

        // Perfusion index: (IR_AC / IR_DC) * 100
        if (irDC > 1000.0f) {
            float pi = (fabsf(irAC) / irDC) * 100.0f;
            piSmoothed = lowPass(clamp(pi, 0.0f, 20.0f), piSmoothed, LPF_ALPHA);
        }

        // SpO2 from R-ratio: SpO2 ≈ 110 - 25*R  (empirical; valid range 85-100%)
        if (irDC > 1000.0f && redDC > 1000.0f) {
            float denom = fabsf(irAC) / irDC + 0.001f;
            float R = (fabsf(redAC) / redDC) / denom;
            float rawSpo2 = 110.0f - 25.0f * R;
            spo2Smoothed = lowPass(clamp(rawSpo2, 80.0f, 100.0f), spo2Smoothed, LPF_ALPHA);
        }

        // Beat detection for HR and HRV
        if (checkForBeat(ir)) {
            uint32_t now   = millis();
            uint32_t delta = now - lastBeat;
            lastBeat = now;

            // Valid RR interval: 300–2000 ms (30–200 bpm)
            if (delta >= 300 && delta <= 2000) {
                float bpm = 60000.0f / (float)delta;
                hrSmoothed = lowPass(bpm, hrSmoothed, LPF_ALPHA);
                rrBuf.push((float)delta);
            }
        }
    }
}

// ─────────────────────────────────────────────────────────────
//  INTERNAL: non-blocking MLX90614 read
// ─────────────────────────────────────────────────────────────
static void updateMLX90614() {
    if (!mlxOk) return;

    float raw = mlx.readObjectTempC();
    if (isnan(raw)) {
        if (millis() - lastValidTempMs > TEMP_LAST_VALID_MS) tempValid = false;
        return;
    }

    tempSmoothed = lowPass(raw, tempSmoothed, LPF_ALPHA);
    tempBaselineAvg.push(tempSmoothed);
    tempValid = true;
    lastValidTempMs = millis();
    LOGF("[MLX] obj=%.1f -> smoothed=%.1f\n", raw, tempSmoothed);
}

// ─────────────────────────────────────────────────────────────
//  INTERNAL: non-blocking MPU9250 read
// ─────────────────────────────────────────────────────────────
static void updateMPU9250() {
    if (!mpuOk) return;
    if (!mpu.update()) return;

    float ax = mpu.getAccX();
    float ay = mpu.getAccY();
    float az = mpu.getAccZ();
    float magnitude = fabsf(sqrtf(ax*ax + ay*ay + az*az) - 1.0f);   // subtract 1g static
    accelSmoothed = lowPass(magnitude, accelSmoothed, LPF_ALPHA);
}

// ─────────────────────────────────────────────────────────────
//  PUBLIC: sensorsUpdate — call every main loop iteration
// ─────────────────────────────────────────────────────────────
void sensorsUpdate() {
    updateMAX30102();
    updateMPU9250();
    // MLX90614 I2C read — call at most once per second to avoid flooding the bus
    static uint32_t lastMlx = 0;
    if (millis() - lastMlx >= SAMPLE_INTERVAL_MS) {
        lastMlx = millis();
        updateMLX90614();
    }
}

// ─────────────────────────────────────────────────────────────
//  INTERNAL: activity classification
// ─────────────────────────────────────────────────────────────
static ActivityLevel classifyActivity() {
    if (accelSmoothed < 0.05f) return STILL;
    if (accelSmoothed < 0.50f) return MOVING;
    return ACTIVE;
}

// ─────────────────────────────────────────────────────────────
//  INTERNAL: GSR proxy
//  GSR_PROXY: derived metric, not direct galvanic measurement.
//  Combines HR variability inversely (low HRV = high stress) and
//  skin temp delta (vasoconstriction raises stress proxy).
//  Mapped to 0.5–8.0 µS range for BLE payload compatibility with app.
// ─────────────────────────────────────────────────────────────
static float computeGSRProxy(float hrv, float tempDelta) {
    // HRV contribution: 0 at 60ms (calm), 1 at 0ms (stressed)
    float hrvStress = clamp(1.0f - hrv / 60.0f, 0.0f, 1.0f);

    // Temp drop contribution: 0 at 0°C drop, 1 at 3°C drop
    float tempStress = clamp(-tempDelta / 3.0f, 0.0f, 1.0f);

    float combined = 0.6f * hrvStress + 0.4f * tempStress;
    float gsr = 0.5f + combined * 7.5f;   // map 0–1 to 0.5–8.0

    // Smooth gsrBaseline over time
    static bool baselineReady = false;
    if (!baselineReady) {
        gsrBaseline = gsr;
        baselineReady = true;
    } else {
        gsrBaseline = gsrBaseline * 0.999f + gsr * 0.001f;  // very slow baseline drift
    }

    return clamp(gsr, 0.5f, 8.0f);
}

// ─────────────────────────────────────────────────────────────
//  PUBLIC: sensorsRead — call at SAMPLE_INTERVAL_MS cadence
// ─────────────────────────────────────────────────────────────
SensorReading sensorsRead() {
    SensorReading r;

    // MAX30102
    r.fingerPresent = fingerPresent;
    if (max30Ok && fingerPresent) {
        r.hr  = (int)hrSmoothed;
        r.spo2 = spo2Smoothed;
        r.pi   = piSmoothed;
        r.hrv_rmssd = rrBuf.count >= 2 ? (int)rrBuf.rmssd() : -1;
    }

    // MLX90614
    if (mlxOk && tempValid) {
        r.temp = tempSmoothed;
        r.tempValid = true;
        float baseline = tempBaselineAvg.ready()
                         ? tempBaselineAvg.average()
                         : tempSmoothed;
        r.tempBaseline = baseline;
        r.tempDelta    = tempSmoothed - baseline;
    }

    // MPU9250
    r.activity  = classifyActivity();
    r.accelMag  = accelSmoothed;

    // GSR proxy
    float hrv  = (r.hrv_rmssd >= 0) ? (float)r.hrv_rmssd : 40.0f;
    r.gsrProxy         = computeGSRProxy(hrv, r.tempDelta);
    r.gsrProxyBaseline = gsrBaseline;

    LOGF("[SENSORS] HR=%d SpO2=%.1f PI=%.1f HRV=%d Temp=%.1f dT=%.2f GSR=%.2f Act=%d\n",
        r.hr, r.spo2, r.pi, r.hrv_rmssd, r.temp, r.tempDelta, r.gsrProxy, (int)r.activity);

    return r;
}
