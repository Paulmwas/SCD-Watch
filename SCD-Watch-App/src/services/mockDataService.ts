import { SensorPayload, AlertEntry } from '../types';

// Realistic baseline for SCD patient
const BASELINE = {
  hr: 78,
  spo2: 97,
  temp: 36.6,
  gsr: 2.1,
  pi: 4.2,
  hrv_rmssd: 42,
};

let tick = 0;
let lastTemp = BASELINE.temp;
let lastGsr = BASELINE.gsr;
let scenario: 'normal' | 'prodromal' | 'alert' = 'normal';
let scenarioTick = 0;

export function setScenario(s: typeof scenario) {
  scenario = s;
  scenarioTick = 0;
}

function noise(range: number): number {
  return (Math.random() - 0.5) * 2 * range;
}

function clamp(val: number, min: number, max: number): number {
  return Math.max(min, Math.min(max, val));
}

export function generateMockPayload(): SensorPayload {
  tick++;
  scenarioTick++;

  let hrTarget = BASELINE.hr;
  let spo2Target = BASELINE.spo2;
  let tempDelta = 0;
  let gsrDelta = 0;
  let alertFlag = false;

  if (scenario === 'prodromal') {
    // Gradual degradation over ~60 ticks
    const progress = Math.min(scenarioTick / 60, 1);
    hrTarget = BASELINE.hr + progress * 18;       // HR rises
    spo2Target = BASELINE.spo2 - progress * 4;    // SpO2 drops
    tempDelta = -progress * 1.2;                  // temp drops
    gsrDelta = progress * 0.6;                    // GSR rises
  } else if (scenario === 'alert') {
    hrTarget = BASELINE.hr + 22;
    spo2Target = 92;
    tempDelta = -1.8;
    gsrDelta = 0.9;
    alertFlag = true;
  }

  // Low-pass smoothing (alpha = 0.3)
  const alpha = 0.3;
  lastTemp = alpha * (BASELINE.temp + tempDelta) + (1 - alpha) * lastTemp;
  lastGsr = alpha * (BASELINE.gsr + gsrDelta) + (1 - alpha) * lastGsr;

  const hr = clamp(hrTarget + noise(3), 40, 180);
  const spo2 = clamp(spo2Target + noise(0.5), 70, 100);
  const temp = clamp(lastTemp + noise(0.05), 34, 40);
  const gsr = clamp(lastGsr + noise(0.05), 0.5, 8);
  const pi = clamp(BASELINE.pi + noise(0.3) + (scenario === 'alert' ? -1.5 : 0), 0.5, 20);
  const hrv_rmssd = clamp(
    BASELINE.hrv_rmssd + noise(4) + (scenario === 'prodromal' ? -scenarioTick * 0.2 : 0),
    10, 120
  );

  // Threshold logic (Figure 3-2)
  const thresholdBreach =
    spo2 < 94 ||
    hrv_rmssd < 30 ||
    (BASELINE.temp - temp) > 1.5 ||
    gsr > BASELINE.gsr * 1.2;

  return {
    hr: Math.round(hr),
    spo2: parseFloat(spo2.toFixed(1)),
    temp: parseFloat(temp.toFixed(1)),
    gsr: parseFloat(gsr.toFixed(2)),
    pi: parseFloat(pi.toFixed(1)),
    hrv_rmssd: Math.round(hrv_rmssd),
    alert: alertFlag || thresholdBreach,
    timestamp: Date.now(),
  };
}

// Seed 30 minutes of history
export function generateHistorySeed(): SensorPayload[] {
  const history: SensorPayload[] = [];
  const now = Date.now();
  for (let i = 30; i >= 0; i--) {
    const base = generateMockPayload();
    history.push({ ...base, timestamp: now - i * 60_000 });
  }
  return history;
}

export const MOCK_ALERTS: AlertEntry[] = [
  {
    id: '1',
    timestamp: Date.now() - 2 * 60 * 60 * 1000,
    type: 'LOW_SPO2',
    message: 'SpO₂ dropped to 92% — below safe threshold of 94%',
    values: { spo2: 92, hr: 96 },
  },
  {
    id: '2',
    timestamp: Date.now() - 5 * 60 * 60 * 1000,
    type: 'LOW_HRV',
    message: 'HRV RMSSD fell to 24 ms — autonomic stress detected',
    values: { hrv_rmssd: 24, hr: 102 },
  },
  {
    id: '3',
    timestamp: Date.now() - 26 * 60 * 60 * 1000,
    type: 'TEMP_DROP',
    message: 'Skin temperature dropped 1.7°C — possible vasoconstriction',
    values: { temp: 34.9 },
  },
  {
    id: '4',
    timestamp: Date.now() - 50 * 60 * 60 * 1000,
    type: 'VOC_WARNING',
    message: 'Multiple prodromal indicators — VOC risk elevated',
    values: { spo2: 93, hrv_rmssd: 27, temp: 35.1, gsr: 3.2 },
  },
];