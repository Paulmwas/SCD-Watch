#include "sensors.h"
#include "config.h"

#include <Wire.h>
#include <Adafruit_MLX90614.h>
#include <MPU9250_asukiaaa.h>
#include "MAX30105.h"
#include "heartRate.h"
#include "spo2_algorithm.h"

// ─── Sensor objects ──────────────────────────────────────────
static Adafruit_MLX90614 mlx;
static MPU9250_asukiaaa  mpu;
static MAX30105          particleSensor;

// ─── Buffers for MAX30102 SpO2 algorithm ─────────────────────
static uint32_t irBuffer [MAX30_BUFFER_LEN];
static uint32_t redBuffer[MAX30_BUFFER_LEN];

// ─── Sensor health flags ─────────────────────────────────────
bool oledOk  = false;
bool max30Ok = false;
bool mpuOk   = false;
bool mlxOk   = false;

// ─────────────────────────────────────────────────────────────
//  BUZZER
// ─────────────────────────────────────────────────────────────
void beep(int ms, int times) {
  for (int i = 0; i < times; i++) {
    digitalWrite(BUZZER_PIN, HIGH);
    delay(ms);
    digitalWrite(BUZZER_PIN, LOW);
    if (times > 1) delay(100);
  }
}

// ─────────────────────────────────────────────────────────────
//  I2C SCAN  (debug utility)
// ─────────────────────────────────────────────────────────────
void i2cScan() {
  Serial.println("\n[I2C] Scanning...");
  int found = 0;
  for (uint8_t addr = 1; addr < 127; addr++) {
    Wire.beginTransmission(addr);
    if (Wire.endTransmission() == 0) {
      Serial.printf("  0x%02X found\n", addr);
      found++;
    }
  }
  if (found == 0) Serial.println("  No devices found! Check wiring.");
  Serial.println();
}

// ─────────────────────────────────────────────────────────────
//  INIT — MAX30102
// ─────────────────────────────────────────────────────────────
static bool initMAX30102() {
  Serial.print("[MAX30102] Init... ");
  if (!particleSensor.begin(Wire, I2C_SPEED_FAST)) {
    Serial.println("FAILED");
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
  Serial.println("OK");
  return true;
}

// ─────────────────────────────────────────────────────────────
//  INIT — MPU9250
// ─────────────────────────────────────────────────────────────
static bool initMPU9250() {
  Serial.print("[MPU9250] Init... ");
  mpu.setWire(&Wire);
  mpu.beginAccel();
  mpu.beginGyro();

  // WHO_AM_I check — valid values: 0x71 (MPU9250), 0x73, 0x70
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x75);
  Wire.endTransmission(false);
  Wire.requestFrom((uint8_t)MPU_ADDR, (uint8_t)1);
  if (!Wire.available()) {
    Serial.println("FAILED — no response");
    return false;
  }
  uint8_t who = Wire.read();
  if (who != 0x71 && who != 0x73 && who != 0x70) {
    Serial.printf("FAILED — WHO_AM_I=0x%02X\n", who);
    return false;
  }
  Serial.printf("OK (WHO_AM_I=0x%02X)\n", who);
  return true;
}

// ─────────────────────────────────────────────────────────────
//  INIT — MLX90614
// ─────────────────────────────────────────────────────────────
static bool initMLX90614() {
  Serial.print("[MLX90614] Init... ");
  if (!mlx.begin()) {
    Serial.println("FAILED");
    return false;
  }
  Serial.println("OK");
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
  mpuOk   = initMPU9250();
  mlxOk   = initMLX90614();

  bool anyOk = max30Ok || mpuOk || mlxOk;
  if (!anyOk) {
    Serial.println("[SENSORS] ERROR: All sensors failed. Check I2C wiring!");
  }
  return anyOk;
}

// ─────────────────────────────────────────────────────────────
//  READ — MAX30102
// ─────────────────────────────────────────────────────────────
static void readMAX30102(SensorData &d) {
  if (!max30Ok) return;

  for (int i = 0; i < MAX30_BUFFER_LEN; i++) {
    while (!particleSensor.available())
      particleSensor.check();
    redBuffer[i] = particleSensor.getRed();
    irBuffer[i]  = particleSensor.getIR();
    particleSensor.nextSample();
  }

  maxim_heart_rate_and_oxygen_saturation(
    irBuffer, MAX30_BUFFER_LEN,
    redBuffer,
    &d.spO2, &d.spO2Valid,
    &d.heartRate, &d.hrValid
  );

  Serial.printf("[MAX30102] HR=%d bpm (valid=%d) | SpO2=%d%% (valid=%d)\n",
    (int)d.heartRate, (int)d.hrValid,
    (int)d.spO2,      (int)d.spO2Valid);
}

// ─────────────────────────────────────────────────────────────
//  READ — MLX90614
// ─────────────────────────────────────────────────────────────
static void readMLX90614(SensorData &d) {
  if (!mlxOk) return;
  d.bodyTemp    = mlx.readObjectTempC();
  d.ambientTemp = mlx.readAmbientTempC();
  Serial.printf("[MLX90614] Body=%.1fC | Ambient=%.1fC\n",
    d.bodyTemp, d.ambientTemp);
}

// ─────────────────────────────────────────────────────────────
//  READ — MPU9250
// ─────────────────────────────────────────────────────────────
static void readMPU9250(SensorData &d) {
  if (!mpuOk) return;
  if (mpu.accelUpdate() == 0) {
    d.accelX = mpu.accelX();
    d.accelY = mpu.accelY();
    d.accelZ = mpu.accelZ();
    d.totalAccel = sqrt(d.accelX*d.accelX + d.accelY*d.accelY + d.accelZ*d.accelZ);
    Serial.printf("[MPU9250] aX=%.2f aY=%.2f aZ=%.2f |a|=%.2f\n",
      d.accelX, d.accelY, d.accelZ, d.totalAccel);
  }
}

// ─────────────────────────────────────────────────────────────
//  PUBLIC: sensorsRead
// ─────────────────────────────────────────────────────────────
void sensorsRead(SensorData &d) {
  d.alert = false;
  d.alertMsg[0] = '\0';

  readMLX90614(d);
  readMPU9250(d);
  readMAX30102(d);   // blocking — fills buffer
}

// ─────────────────────────────────────────────────────────────
//  PUBLIC: checkAlerts
// ─────────────────────────────────────────────────────────────
void checkAlerts(SensorData &d) {
  d.alert = false;
  d.alertMsg[0] = '\0';

  if (mlxOk) {
    if (d.bodyTemp >= THRESH_TEMP_HIGH) {
      d.alert = true;
      snprintf(d.alertMsg, sizeof(d.alertMsg), "High temp: %.1fC", d.bodyTemp);
      Serial.println("[ALERT] " + String(d.alertMsg));
    } else if (d.bodyTemp > 0.0f && d.bodyTemp <= THRESH_TEMP_LOW) {
      d.alert = true;
      snprintf(d.alertMsg, sizeof(d.alertMsg), "Low temp: %.1fC", d.bodyTemp);
      Serial.println("[ALERT] " + String(d.alertMsg));
    }
  }

  if (max30Ok && d.spO2Valid && !d.alert) {
    if (d.spO2 < THRESH_SPO2_LOW) {
      d.alert = true;
      snprintf(d.alertMsg, sizeof(d.alertMsg), "Low SpO2: %d%%", (int)d.spO2);
      Serial.println("[ALERT] " + String(d.alertMsg));
    }
  }

  if (max30Ok && d.hrValid && !d.alert) {
    if (d.heartRate > THRESH_HR_HIGH) {
      d.alert = true;
      snprintf(d.alertMsg, sizeof(d.alertMsg), "High HR: %d bpm", (int)d.heartRate);
      Serial.println("[ALERT] " + String(d.alertMsg));
    } else if (d.heartRate < THRESH_HR_LOW && d.heartRate > 0) {
      d.alert = true;
      snprintf(d.alertMsg, sizeof(d.alertMsg), "Low HR: %d bpm", (int)d.heartRate);
      Serial.println("[ALERT] " + String(d.alertMsg));
    }
  }

  if (mpuOk && d.totalAccel > THRESH_ACCEL && !d.alert) {
    d.alert = true;
    snprintf(d.alertMsg, sizeof(d.alertMsg), "Motion spike: %.2fg", d.totalAccel);
    Serial.println("[ALERT] " + String(d.alertMsg));
  }

  if (d.alert) {
    beep(150, 3);
  }
}