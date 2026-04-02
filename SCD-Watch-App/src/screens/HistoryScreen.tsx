import React, { useMemo, useState } from 'react';
import {
  View,
  Text,
  StyleSheet,
  FlatList,
  TouchableOpacity,
  SafeAreaView,
  StatusBar,
  Dimensions,
} from 'react-native';
import { LineChart } from 'react-native-chart-kit';
import { useSensor } from '../context/SensorContext';
import { Colors, Spacing } from '../services/theme';
import { SensorPayload } from '../types';
import dayjs from 'dayjs';
import relativeTime from 'dayjs/plugin/relativeTime';

dayjs.extend(relativeTime);

const SCREEN_W = Dimensions.get('window').width;

type Filter = '10m' | '30m' | '1h';

export default function HistoryScreen({ navigation }: any) {
  const { history } = useSensor();
  const [filter, setFilter] = useState<Filter>('30m');

  const filterMs: Record<Filter, number> = {
    '10m': 10 * 60 * 1000,
    '30m': 30 * 60 * 1000,
    '1h': 60 * 60 * 1000,
  };

  const filtered = useMemo(() => {
    const cutoff = Date.now() - filterMs[filter];
    return history.filter(p => p.timestamp >= cutoff).slice(-120);
  }, [history, filter]);

  const chartDataHr = useMemo(() => {
    if (filtered.length === 0) return [0];
    const step = Math.max(1, Math.floor(filtered.length / 20));
    return filtered.filter((_, i) => i % step === 0).map(p => p.hr);
  }, [filtered]);

  const chartDataSpo2 = useMemo(() => {
    if (filtered.length === 0) return [0];
    const step = Math.max(1, Math.floor(filtered.length / 20));
    return filtered.filter((_, i) => i % step === 0).map(p => p.spo2);
  }, [filtered]);

  const avgHr = filtered.length ? Math.round(filtered.reduce((a, b) => a + b.hr, 0) / filtered.length) : 0;
  const avgSpo2 = filtered.length ? (filtered.reduce((a, b) => a + b.spo2, 0) / filtered.length).toFixed(1) : '0';
  const avgTemp = filtered.length ? (filtered.reduce((a, b) => a + b.temp, 0) / filtered.length).toFixed(1) : '0';
  const alertCount = filtered.filter(p => p.alert).length;

  const labels = Array(chartDataHr.length).fill('').map((_, i) =>
    i === 0 ? `-${filter}` : i === chartDataHr.length - 1 ? 'now' : ''
  );

  const renderRow = ({ item }: { item: SensorPayload }) => (
    <View style={[styles.row, item.alert && styles.rowAlert]}>
      <View style={styles.rowLeft}>
        <Text style={styles.rowTime}>{dayjs(item.timestamp).format('HH:mm:ss')}</Text>
        {item.alert && <Text style={styles.alertTag}>⚠ VOC</Text>}
      </View>
      <View style={styles.rowVals}>
        <Text style={[styles.rowVal, { color: Colors.hrColor }]}>{item.hr} bpm</Text>
        <Text style={[styles.rowVal, { color: Colors.spo2Color }]}>{item.spo2}%</Text>
        <Text style={[styles.rowVal, { color: Colors.tempColor }]}>{item.temp}°C</Text>
      </View>
    </View>
  );

  return (
    <SafeAreaView style={styles.safe}>
      <StatusBar barStyle="light-content" backgroundColor={Colors.bg} />
      <View style={styles.container}>
        {/* Header */}
        <View style={styles.header}>
          <TouchableOpacity onPress={() => navigation.goBack()} style={styles.backBtn}>
            <Text style={styles.backText}>← Back</Text>
          </TouchableOpacity>
          <Text style={styles.title}>History</Text>
          <View style={styles.filterRow}>
            {(['10m', '30m', '1h'] as Filter[]).map(f => (
              <TouchableOpacity
                key={f}
                style={[styles.filterBtn, filter === f && styles.filterBtnActive]}
                onPress={() => setFilter(f)}
              >
                <Text style={[styles.filterText, filter === f && styles.filterTextActive]}>{f}</Text>
              </TouchableOpacity>
            ))}
          </View>
        </View>

        {/* Summary Cards */}
        <View style={styles.summaryRow}>
          <View style={styles.summaryCard}>
            <Text style={[styles.summaryVal, { color: Colors.hrColor }]}>{avgHr}</Text>
            <Text style={styles.summaryLabel}>Avg HR</Text>
          </View>
          <View style={styles.summaryCard}>
            <Text style={[styles.summaryVal, { color: Colors.spo2Color }]}>{avgSpo2}%</Text>
            <Text style={styles.summaryLabel}>Avg SpO₂</Text>
          </View>
          <View style={styles.summaryCard}>
            <Text style={[styles.summaryVal, { color: Colors.tempColor }]}>{avgTemp}°</Text>
            <Text style={styles.summaryLabel}>Avg Temp</Text>
          </View>
          <View style={styles.summaryCard}>
            <Text style={[styles.summaryVal, { color: alertCount > 0 ? Colors.critical : Colors.normal }]}>{alertCount}</Text>
            <Text style={styles.summaryLabel}>Alerts</Text>
          </View>
        </View>

        {/* Dual chart */}
        <View style={styles.chartContainer}>
          <Text style={styles.chartTitle}>HR & SpO₂ Trend</Text>
          <LineChart
            data={{
              labels,
              datasets: [
                { data: chartDataHr, color: () => Colors.hrColor, strokeWidth: 2 },
                { data: chartDataSpo2, color: () => Colors.spo2Color, strokeWidth: 2 },
              ],
            }}
            width={SCREEN_W - 32}
            height={130}
            withDots={false}
            withInnerLines={true}
            withOuterLines={false}
            withVerticalLines={false}
            chartConfig={{
              backgroundColor: Colors.surfaceElevated,
              backgroundGradientFrom: Colors.surfaceElevated,
              backgroundGradientTo: Colors.surfaceElevated,
              decimalPlaces: 0,
              color: () => Colors.text,
              labelColor: () => Colors.textMuted,
              propsForBackgroundLines: { stroke: Colors.border, strokeDasharray: '4' },
              propsForLabels: { fontSize: 9 },
            }}
            bezier
            style={{ borderRadius: 12, marginLeft: -12 }}
          />
        </View>

        {/* Data log */}
        <Text style={styles.logTitle}>Readings ({filtered.length})</Text>
        <FlatList
          data={[...filtered].reverse()}
          keyExtractor={(item) => item.timestamp.toString()}
          renderItem={renderRow}
          style={styles.list}
          showsVerticalScrollIndicator={false}
          initialNumToRender={20}
        />
      </View>
    </SafeAreaView>
  );
}

const styles = StyleSheet.create({
  safe: { flex: 1, backgroundColor: Colors.bg },
  container: { flex: 1, padding: Spacing.md },
  header: { marginBottom: Spacing.md },
  backBtn: { marginBottom: 8 },
  backText: { color: Colors.accent, fontSize: 14, fontWeight: '600' },
  title: { color: Colors.text, fontSize: 22, fontWeight: '800', marginBottom: 10 },
  filterRow: { flexDirection: 'row', gap: 8 },
  filterBtn: {
    paddingHorizontal: 14,
    paddingVertical: 6,
    borderRadius: 8,
    borderWidth: 1,
    borderColor: Colors.border,
    backgroundColor: Colors.surface,
  },
  filterBtnActive: { backgroundColor: Colors.accent + '20', borderColor: Colors.accent },
  filterText: { color: Colors.textMuted, fontSize: 12, fontWeight: '600' },
  filterTextActive: { color: Colors.accent },
  summaryRow: { flexDirection: 'row', gap: 8, marginBottom: Spacing.md },
  summaryCard: {
    flex: 1,
    backgroundColor: Colors.surface,
    borderRadius: 12,
    padding: 10,
    alignItems: 'center',
    borderWidth: 1,
    borderColor: Colors.border,
  },
  summaryVal: { fontSize: 18, fontWeight: '700' },
  summaryLabel: { color: Colors.textMuted, fontSize: 10, marginTop: 2 },
  chartContainer: {
    backgroundColor: Colors.surfaceElevated,
    borderRadius: 16,
    padding: Spacing.md,
    borderWidth: 1,
    borderColor: Colors.border,
    marginBottom: Spacing.md,
  },
  chartTitle: { color: Colors.textMuted, fontSize: 11, fontWeight: '600', letterSpacing: 1, textTransform: 'uppercase', marginBottom: 8 },
  logTitle: { color: Colors.textMuted, fontSize: 11, fontWeight: '600', letterSpacing: 1, textTransform: 'uppercase', marginBottom: 8 },
  list: { flex: 1 },
  row: {
    flexDirection: 'row',
    justifyContent: 'space-between',
    alignItems: 'center',
    paddingVertical: 10,
    paddingHorizontal: 12,
    backgroundColor: Colors.surface,
    borderRadius: 10,
    marginBottom: 6,
    borderWidth: 1,
    borderColor: Colors.border,
  },
  rowAlert: {
    borderColor: Colors.critical + '60',
    backgroundColor: Colors.criticalDim,
  },
  rowLeft: { gap: 2 },
  rowTime: { color: Colors.textMuted, fontSize: 12, fontFamily: 'monospace' },
  alertTag: { color: Colors.critical, fontSize: 10, fontWeight: '700' },
  rowVals: { flexDirection: 'row', gap: 12 },
  rowVal: { fontSize: 13, fontWeight: '600' },
});