import React, { useState, useCallback } from 'react';
import {
  View,
  Text,
  StyleSheet,
  ScrollView,
  TouchableOpacity,
  SafeAreaView,
  StatusBar,
} from 'react-native';
import { useSensor } from '../context/SensorContext';
import SensorCard from '../components/SensorCard';
import LiveChart from '../components/LiveChart';
import StatusBanner from '../components/StatusBanner';
import { Colors, Spacing } from '../services/theme';
import { SensorStatus } from '../types';
import dayjs from 'dayjs';

type ChartMetric = 'hr' | 'spo2' | 'temp';

function getHrStatus(hr: number): SensorStatus {
  if (hr < 50 || hr > 120) return 'critical';
  if (hr < 60 || hr > 100) return 'warning';
  return 'normal';
}
function getSpo2Status(v: number): SensorStatus {
  if (v < 94) return 'critical';
  if (v < 95) return 'warning';
  return 'normal';
}
function getTempStatus(v: number): SensorStatus {
  if (v < 35.0 || v > 38.5) return 'critical';
  if (v < 36.0 || v > 37.5) return 'warning';
  return 'normal';
}
function getGsrStatus(v: number): SensorStatus {
  if (v > 3.5) return 'critical';
  if (v > 2.8) return 'warning';
  return 'normal';
}

export default function HomeScreen({ navigation }: any) {
  const { current, history, isConnected, activeScenario, setActiveScenario } = useSensor();
  const [chartMetric, setChartMetric] = useState<ChartMetric>('hr');

  const p = current;

  const SCENARIOS: Array<{ key: 'normal' | 'prodromal' | 'alert'; label: string; color: string }> = [
    { key: 'normal', label: 'Normal', color: Colors.normal },
    { key: 'prodromal', label: 'Prodromal', color: Colors.warning },
    { key: 'alert', label: 'VOC Alert', color: Colors.critical },
  ];

  const CHART_METRICS: Array<{ key: ChartMetric; label: string; color: string }> = [
    { key: 'hr', label: 'HR', color: Colors.hrColor },
    { key: 'spo2', label: 'SpO₂', color: Colors.spo2Color },
    { key: 'temp', label: 'Temp', color: Colors.tempColor },
  ];

  return (
    <SafeAreaView style={styles.safe}>
      <StatusBar barStyle="light-content" backgroundColor={Colors.bg} />
      <ScrollView style={styles.scroll} contentContainerStyle={styles.container} showsVerticalScrollIndicator={false}>

        {/* Header */}
        <View style={styles.header}>
          <View>
            <Text style={styles.title}>SCD Watch</Text>
            <Text style={styles.subtitle}>{dayjs().format('ddd, D MMM YYYY · HH:mm')}</Text>
          </View>
          <TouchableOpacity style={styles.alertBell} onPress={() => navigation.navigate('Alerts')}>
            <Text style={styles.alertBellText}>🔔</Text>
          </TouchableOpacity>
        </View>

        {/* Status Banner */}
        <StatusBanner isAlert={p?.alert ?? false} isConnected={isConnected} />

        {/* Sensor Cards */}
        <View style={styles.cardsGrid}>
          <View style={styles.cardRow}>
            <SensorCard
              label="Heart Rate"
              value={p ? p.hr : '—'}
              unit="bpm"
              status={p ? getHrStatus(p.hr) : 'normal'}
              subLabel={p ? `HRV ${p.hrv_rmssd} ms` : undefined}
              accentColor={Colors.hrColor}
              icon="❤️"
            />
            <View style={styles.cardSpacer} />
            <SensorCard
              label="SpO₂"
              value={p ? p.spo2 : '—'}
              unit="%"
              status={p ? getSpo2Status(p.spo2) : 'normal'}
              subLabel={p ? `PI ${p.pi}%` : undefined}
              accentColor={Colors.spo2Color}
              icon="💧"
            />
          </View>
          <View style={styles.cardRow}>
            <SensorCard
              label="Temperature"
              value={p ? p.temp : '—'}
              unit="°C"
              status={p ? getTempStatus(p.temp) : 'normal'}
              subLabel="Skin surface"
              accentColor={Colors.tempColor}
              icon="🌡️"
            />
            <View style={styles.cardSpacer} />
            <SensorCard
              label="GSR"
              value={p ? p.gsr : '—'}
              unit="µS"
              status={p ? getGsrStatus(p.gsr) : 'normal'}
              subLabel="Stress proxy"
              accentColor={Colors.gsrColor}
              icon="⚡"
            />
          </View>
        </View>

        {/* Live Chart */}
        <View style={styles.section}>
          <View style={styles.sectionHeader}>
            <Text style={styles.sectionTitle}>Live Trends</Text>
            <View style={styles.metricTabs}>
              {CHART_METRICS.map(m => (
                <TouchableOpacity
                  key={m.key}
                  style={[styles.metricTab, chartMetric === m.key && { backgroundColor: m.color + '25', borderColor: m.color }]}
                  onPress={() => setChartMetric(m.key)}
                >
                  <Text style={[styles.metricTabText, chartMetric === m.key && { color: m.color }]}>{m.label}</Text>
                </TouchableOpacity>
              ))}
            </View>
          </View>
          <LiveChart history={history} activeMetric={chartMetric} />
        </View>

        {/* Scenario Simulator */}
        <View style={styles.section}>
          <Text style={styles.sectionTitle}>Simulate Scenario</Text>
          <Text style={styles.sectionSubtitle}>Test system response with mock physiological states</Text>
          <View style={styles.scenarioRow}>
            {SCENARIOS.map(s => (
              <TouchableOpacity
                key={s.key}
                style={[
                  styles.scenarioBtn,
                  { borderColor: s.color + '60' },
                  activeScenario === s.key && { backgroundColor: s.color + '20', borderColor: s.color },
                ]}
                onPress={() => setActiveScenario(s.key)}
              >
                <Text style={[styles.scenarioBtnText, activeScenario === s.key && { color: s.color }]}>
                  {s.label}
                </Text>
              </TouchableOpacity>
            ))}
          </View>
        </View>

        {/* Nav Shortcuts */}
        <View style={styles.navRow}>
          <TouchableOpacity style={styles.navCard} onPress={() => navigation.navigate('History')}>
            <Text style={styles.navCardIcon}>📊</Text>
            <Text style={styles.navCardText}>History</Text>
          </TouchableOpacity>
          <TouchableOpacity style={styles.navCard} onPress={() => navigation.navigate('Alerts')}>
            <Text style={styles.navCardIcon}>🚨</Text>
            <Text style={styles.navCardText}>Alerts</Text>
          </TouchableOpacity>
        </View>

        <View style={{ height: 32 }} />
      </ScrollView>
    </SafeAreaView>
  );
}

const styles = StyleSheet.create({
  safe: { flex: 1, backgroundColor: Colors.bg },
  scroll: { flex: 1 },
  container: { padding: Spacing.md },
  header: {
    flexDirection: 'row',
    justifyContent: 'space-between',
    alignItems: 'center',
    marginBottom: Spacing.lg,
  },
  title: {
    color: Colors.text,
    fontSize: 24,
    fontWeight: '800',
    letterSpacing: -0.5,
  },
  subtitle: {
    color: Colors.textMuted,
    fontSize: 12,
    marginTop: 2,
  },
  alertBell: {
    width: 40,
    height: 40,
    borderRadius: 20,
    backgroundColor: Colors.surface,
    justifyContent: 'center',
    alignItems: 'center',
    borderWidth: 1,
    borderColor: Colors.border,
  },
  alertBellText: { fontSize: 18 },
  cardsGrid: { gap: 12, marginBottom: Spacing.lg },
  cardRow: { flexDirection: 'row' },
  cardSpacer: { width: 12 },
  section: { marginBottom: Spacing.lg },
  sectionHeader: {
    flexDirection: 'row',
    justifyContent: 'space-between',
    alignItems: 'center',
    marginBottom: Spacing.sm,
  },
  sectionTitle: {
    color: Colors.text,
    fontSize: 16,
    fontWeight: '700',
  },
  sectionSubtitle: {
    color: Colors.textMuted,
    fontSize: 12,
    marginTop: 2,
    marginBottom: Spacing.sm,
  },
  metricTabs: { flexDirection: 'row', gap: 6 },
  metricTab: {
    paddingHorizontal: 10,
    paddingVertical: 5,
    borderRadius: 8,
    borderWidth: 1,
    borderColor: Colors.border,
  },
  metricTabText: { color: Colors.textMuted, fontSize: 12, fontWeight: '600' },
  scenarioRow: { flexDirection: 'row', gap: 10 },
  scenarioBtn: {
    flex: 1,
    paddingVertical: 12,
    borderRadius: 10,
    borderWidth: 1,
    alignItems: 'center',
    backgroundColor: Colors.surface,
  },
  scenarioBtnText: {
    color: Colors.textMuted,
    fontSize: 13,
    fontWeight: '600',
  },
  navRow: { flexDirection: 'row', gap: 12, marginBottom: Spacing.sm },
  navCard: {
    flex: 1,
    backgroundColor: Colors.surface,
    borderRadius: 14,
    paddingVertical: 18,
    alignItems: 'center',
    borderWidth: 1,
    borderColor: Colors.border,
    gap: 6,
  },
  navCardIcon: { fontSize: 24 },
  navCardText: { color: Colors.textMuted, fontSize: 13, fontWeight: '600' },
});