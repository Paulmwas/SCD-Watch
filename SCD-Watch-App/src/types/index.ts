export interface SensorPayload {
  hr: number;          // Heart Rate (bpm)
  spo2: number;        // Blood Oxygen Saturation (%)
  temp: number;        // Skin Temperature (°C)
  gsr: number;         // Galvanic Skin Response (µS)
  pi: number;          // Perfusion Index (%)
  hrv_rmssd: number;   // HRV RMSSD (ms)
  alert: boolean;
  timestamp: number;
}

export interface HistoryEntry extends SensorPayload {
  id: string;
}

export interface AlertEntry {
  id: string;
  timestamp: number;
  type: 'VOC_WARNING' | 'LOW_SPO2' | 'LOW_HRV' | 'TEMP_DROP' | 'GSR_RISE';
  message: string;
  values: Partial<SensorPayload>;
}

export type SensorStatus = 'normal' | 'warning' | 'critical';

export interface SensorCardData {
  label: string;
  value: number;
  unit: string;
  status: SensorStatus;
  min: number;
  max: number;
  icon: string;
}

export type RootStackParamList = {
  Home: undefined;
  History: undefined;
  Alerts: undefined;
};