import { createContext, useContext, useState, useEffect, useRef, useCallback } from 'react';
import { SensorPayload, HistoryEntry, AlertEntry } from '../types';
import { generateMockPayload, generateHistorySeed, MOCK_ALERTS, setScenario } from '../services/mockDataService';
import AsyncStorage from '@react-native-async-storage/async-storage';

const HISTORY_KEY = '@scd_history';
const ALERT_KEY = '@scd_alerts';

interface SensorContextType {
  current: SensorPayload | null;
  history: SensorPayload[];
  alerts: AlertEntry[];
  isConnected: boolean;
  activeScenario: 'normal' | 'prodromal' | 'alert';
  setActiveScenario: (s: 'normal' | 'prodromal' | 'alert') => void;
}

const SensorContext = createContext<SensorContextType>({
  current: null,
  history: [],
  alerts: MOCK_ALERTS,
  isConnected: false,
  activeScenario: 'normal',
  setActiveScenario: () => {},
});

export function SensorProvider({ children }: { children: React.ReactNode }) {
  const [current, setCurrent] = useState<SensorPayload | null>(null);
  const [history, setHistory] = useState<SensorPayload[]>([]);
  const [alerts, setAlerts] = useState<AlertEntry[]>(MOCK_ALERTS);
  const [isConnected, setIsConnected] = useState(false);
  const [activeScenario, setActiveScenarioState] = useState<'normal' | 'prodromal' | 'alert'>('normal');
  const intervalRef = useRef<ReturnType<typeof setInterval> | null>(null);

  // Seed history on mount
  useEffect(() => {
    const seed = generateHistorySeed();
    setHistory(seed);
    // Simulate "connecting" to device after 1s
    setTimeout(() => setIsConnected(true), 1000);
  }, []);

  const setActiveScenario = useCallback((s: 'normal' | 'prodromal' | 'alert') => {
    setActiveScenarioState(s);
    setScenario(s);
  }, []);

  // Poll at 1 Hz
  useEffect(() => {
    if (!isConnected) return;
    intervalRef.current = setInterval(() => {
      const payload = generateMockPayload();
      setCurrent(payload);
      setHistory(prev => {
        const next = [...prev, payload];
        // Keep last 1800 readings (30 min at 1 Hz)
        return next.slice(-1800);
      });

      if (payload.alert) {
        const alertEntry: AlertEntry = {
          id: Date.now().toString(),
          timestamp: payload.timestamp,
          type: payload.spo2 < 94 ? 'LOW_SPO2' : payload.hrv_rmssd < 30 ? 'LOW_HRV' : 'VOC_WARNING',
          message: buildAlertMessage(payload),
          values: {
            spo2: payload.spo2,
            hr: payload.hr,
            hrv_rmssd: payload.hrv_rmssd,
            temp: payload.temp,
          },
        };
        setAlerts(prev => [alertEntry, ...prev].slice(0, 50));
      }
    }, 1000);

    return () => {
      if (intervalRef.current) clearInterval(intervalRef.current);
    };
  }, [isConnected]);

  return (
    <SensorContext.Provider value={{ current, history, alerts, isConnected, activeScenario, setActiveScenario }}>
      {children}
    </SensorContext.Provider>
  );
}

function buildAlertMessage(p: SensorPayload): string {
  if (p.spo2 < 94) return `SpO₂ at ${p.spo2}% — below safe threshold`;
  if (p.hrv_rmssd < 30) return `HRV RMSSD at ${p.hrv_rmssd} ms — autonomic stress`;
  return `Multiple prodromal indicators detected`;
}

export const useSensor = () => useContext(SensorContext);