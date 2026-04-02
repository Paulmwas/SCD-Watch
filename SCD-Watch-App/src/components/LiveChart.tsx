import React, { useMemo } from 'react';
import { View, Text, StyleSheet, Dimensions, ScrollView } from 'react-native';
import { LineChart } from 'react-native-chart-kit';
import { SensorPayload } from '../types';
import { Colors, Spacing } from '../services/theme';

interface Props {
  history: SensorPayload[];
  activeMetric: 'hr' | 'spo2' | 'temp';
}

const METRIC_CONFIG = {
  hr: {
    label: 'Heart Rate',
    unit: 'bpm',
    color: Colors.hrColor,
    min: 40,
    max: 180,
    normalMin: 60,
    normalMax: 100,
  },
  spo2: {
    label: 'SpO₂',
    unit: '%',
    color: Colors.spo2Color,
    min: 85,
    max: 100,
    normalMin: 95,
    normalMax: 100,
  },
  temp: {
    label: 'Temperature',
    unit: '°C',
    color: Colors.tempColor,
    min: 34,
    max: 40,
    normalMin: 36.1,
    normalMax: 37.5,
  },
};

const SCREEN_W = Dimensions.get('window').width;
const CHART_W = SCREEN_W - 32;

export default function LiveChart({ history, activeMetric }: Props) {
  const cfg = METRIC_CONFIG[activeMetric];

  // Sample last 30 points for chart (1 per minute or all if <30)
  const dataPoints = useMemo(() => {
    if (history.length === 0) return [0];
    const step = Math.max(1, Math.floor(history.length / 30));
    const sampled = history.filter((_, i) => i % step === 0).slice(-30);
    return sampled.map(p => parseFloat(String(p[activeMetric])));
  }, [history, activeMetric]);

  // Labels: every 5th point gets a time label
  const labels = useMemo(() => {
    return dataPoints.map((_, i) => {
      if (i === 0 || i === dataPoints.length - 1 || i % 10 === 0) {
        const minsAgo = Math.round(((dataPoints.length - 1 - i) * (history.length / dataPoints.length)) / 60);
        return minsAgo === 0 ? 'now' : `-${minsAgo}m`;
      }
      return '';
    });
  }, [dataPoints, history.length]);

  const currentVal = dataPoints[dataPoints.length - 1] ?? 0;
  const minVal = Math.min(...dataPoints);
  const maxVal = Math.max(...dataPoints);

  return (
    <View style={styles.container}>
      <View style={styles.header}>
        <View>
          <Text style={styles.metricLabel}>{cfg.label}</Text>
          <Text style={[styles.currentValue, { color: cfg.color }]}>
            {currentVal.toFixed(activeMetric === 'temp' ? 1 : 0)}
            <Text style={styles.unit}> {cfg.unit}</Text>
          </Text>
        </View>
        <View style={styles.rangeInfo}>
          <Text style={styles.rangeText}>↑ {maxVal.toFixed(1)}</Text>
          <Text style={styles.rangeText}>↓ {minVal.toFixed(1)}</Text>
        </View>
      </View>

      <LineChart
        data={{ labels, datasets: [{ data: dataPoints, color: () => cfg.color, strokeWidth: 2 }] }}
        width={CHART_W}
        height={140}
        withDots={false}
        withInnerLines={true}
        withOuterLines={false}
        withVerticalLines={false}
        withHorizontalLabels={true}
        fromZero={false}
        chartConfig={{
          backgroundColor: Colors.surfaceElevated,
          backgroundGradientFrom: Colors.surfaceElevated,
          backgroundGradientTo: Colors.surfaceElevated,
          decimalPlaces: activeMetric === 'temp' ? 1 : 0,
          color: () => cfg.color,
          labelColor: () => Colors.textMuted,
          propsForBackgroundLines: {
            stroke: Colors.border,
            strokeDasharray: '4',
            strokeWidth: 1,
          },
          propsForLabels: { fontSize: 9 },
          fillShadowGradientFrom: cfg.color,
          fillShadowGradientTo: Colors.surfaceElevated,
          fillShadowGradientOpacity: 0.15,
        }}
        bezier
        style={styles.chart}
      />

      <View style={styles.normalRange}>
        <View style={[styles.normalDot, { backgroundColor: Colors.normal }]} />
        <Text style={styles.normalText}>
          Normal: {cfg.normalMin}–{cfg.normalMax} {cfg.unit}
        </Text>
      </View>
    </View>
  );
}

const styles = StyleSheet.create({
  container: {
    backgroundColor: Colors.surfaceElevated,
    borderRadius: 16,
    padding: Spacing.md,
    borderWidth: 1,
    borderColor: Colors.border,
  },
  header: {
    flexDirection: 'row',
    justifyContent: 'space-between',
    alignItems: 'flex-start',
    marginBottom: Spacing.sm,
  },
  metricLabel: {
    color: Colors.textMuted,
    fontSize: 11,
    fontWeight: '600',
    letterSpacing: 1,
    textTransform: 'uppercase',
  },
  currentValue: {
    fontSize: 28,
    fontWeight: '700',
    letterSpacing: -0.5,
  },
  unit: { fontSize: 14, fontWeight: '400', color: Colors.textMuted },
  rangeInfo: { alignItems: 'flex-end', gap: 2 },
  rangeText: { color: Colors.textMuted, fontSize: 11 },
  chart: { borderRadius: 12, marginLeft: -12 },
  normalRange: {
    flexDirection: 'row',
    alignItems: 'center',
    marginTop: Spacing.xs,
    gap: 6,
  },
  normalDot: { width: 6, height: 6, borderRadius: 3 },
  normalText: { color: Colors.textMuted, fontSize: 10 },
});