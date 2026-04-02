import React from 'react';
import {
  View,
  Text,
  StyleSheet,
  FlatList,
  TouchableOpacity,
  SafeAreaView,
  StatusBar,
  Linking,
  Alert,
} from 'react-native';
import { useSensor } from '../context/SensorContext';
import { AlertEntry } from '../types';
import { Colors, Spacing } from '../services/theme';
import dayjs from 'dayjs';
import relativeTime from 'dayjs/plugin/relativeTime';

dayjs.extend(relativeTime);

// Emergency contacts — replace with real numbers in production
const EMERGENCY_CONTACTS = [
  { name: 'Dr. Wanjiku (Haematologist)', phone: '+254700000001', role: 'Specialist' },
  { name: 'Kenyatta Hospital SCD Unit', phone: '+254202726300', role: 'Hospital' },
  { name: 'Emergency Services', phone: '999', role: 'Emergency' },
];

const ALERT_ICON: Record<string, string> = {
  VOC_WARNING: '🆘',
  LOW_SPO2: '💧',
  LOW_HRV: '💓',
  TEMP_DROP: '🌡️',
  GSR_RISE: '⚡',
};

const ALERT_COLOR: Record<string, string> = {
  VOC_WARNING: Colors.critical,
  LOW_SPO2: Colors.spo2Color,
  LOW_HRV: Colors.hrColor,
  TEMP_DROP: Colors.tempColor,
  GSR_RISE: Colors.gsrColor,
};

function callContact(name: string, phone: string) {
  Alert.alert(
    `Call ${name}?`,
    phone,
    [
      { text: 'Cancel', style: 'cancel' },
      {
        text: 'Call Now',
        style: 'destructive',
        onPress: () => Linking.openURL(`tel:${phone}`),
      },
    ]
  );
}

export default function AlertsScreen({ navigation }: any) {
  const { alerts } = useSensor();

  const renderAlert = ({ item }: { item: AlertEntry }) => {
    const color = ALERT_COLOR[item.type] ?? Colors.warning;
    return (
      <View style={[styles.alertCard, { borderLeftColor: color }]}>
        <View style={styles.alertHeader}>
          <Text style={styles.alertIcon}>{ALERT_ICON[item.type]}</Text>
          <View style={styles.alertMeta}>
            <Text style={[styles.alertType, { color }]}>{item.type.replace('_', ' ')}</Text>
            <Text style={styles.alertTime}>{dayjs(item.timestamp).fromNow()}</Text>
          </View>
        </View>
        <Text style={styles.alertMessage}>{item.message}</Text>

        {/* Values */}
        <View style={styles.valuesRow}>
          {item.values.spo2 !== undefined && (
            <View style={styles.valueChip}>
              <Text style={[styles.valueChipText, { color: Colors.spo2Color }]}>SpO₂ {item.values.spo2}%</Text>
            </View>
          )}
          {item.values.hr !== undefined && (
            <View style={styles.valueChip}>
              <Text style={[styles.valueChipText, { color: Colors.hrColor }]}>{item.values.hr} bpm</Text>
            </View>
          )}
          {item.values.hrv_rmssd !== undefined && (
            <View style={styles.valueChip}>
              <Text style={[styles.valueChipText, { color: Colors.hrColor }]}>HRV {item.values.hrv_rmssd} ms</Text>
            </View>
          )}
          {item.values.temp !== undefined && (
            <View style={styles.valueChip}>
              <Text style={[styles.valueChipText, { color: Colors.tempColor }]}>{item.values.temp}°C</Text>
            </View>
          )}
        </View>

        <Text style={styles.fullTime}>{dayjs(item.timestamp).format('D MMM YYYY, HH:mm:ss')}</Text>
      </View>
    );
  };

  const renderHeader = () => (
    <View>
      {/* Navigation header */}
      <View style={styles.navHeader}>
        <TouchableOpacity onPress={() => navigation.goBack()} style={styles.backBtn}>
          <Text style={styles.backText}>← Back</Text>
        </TouchableOpacity>
        <Text style={styles.title}>Alerts</Text>
        <Text style={styles.subtitle}>{alerts.length} total events</Text>
      </View>

      {/* Emergency Contacts */}
      <View style={styles.section}>
        <Text style={styles.sectionTitle}>Emergency Contacts</Text>
        {EMERGENCY_CONTACTS.map(c => (
          <TouchableOpacity
            key={c.phone}
            style={styles.contactCard}
            onPress={() => callContact(c.name, c.phone)}
            activeOpacity={0.7}
          >
            <View style={styles.contactInfo}>
              <Text style={styles.contactName}>{c.name}</Text>
              <View style={[styles.roleBadge, c.role === 'Emergency' && styles.roleBadgeRed]}>
                <Text style={[styles.roleText, c.role === 'Emergency' && { color: Colors.critical }]}>{c.role}</Text>
              </View>
            </View>
            <View style={styles.callBtn}>
              <Text style={styles.callBtnIcon}>📞</Text>
              <Text style={styles.callBtnText}>Call</Text>
            </View>
          </TouchableOpacity>
        ))}
      </View>

      <Text style={styles.sectionTitle}>Alert History</Text>
    </View>
  );

  return (
    <SafeAreaView style={styles.safe}>
      <StatusBar barStyle="light-content" backgroundColor={Colors.bg} />
      <FlatList
        style={styles.list}
        contentContainerStyle={styles.container}
        data={alerts}
        keyExtractor={item => item.id}
        renderItem={renderAlert}
        ListHeaderComponent={renderHeader}
        showsVerticalScrollIndicator={false}
        ListEmptyComponent={
          <View style={styles.empty}>
            <Text style={styles.emptyIcon}>✅</Text>
            <Text style={styles.emptyText}>No alerts recorded</Text>
          </View>
        }
      />
    </SafeAreaView>
  );
}

const styles = StyleSheet.create({
  safe: { flex: 1, backgroundColor: Colors.bg },
  list: { flex: 1 },
  container: { padding: Spacing.md, paddingBottom: 40 },
  navHeader: { marginBottom: Spacing.lg },
  backBtn: { marginBottom: 8 },
  backText: { color: Colors.accent, fontSize: 14, fontWeight: '600' },
  title: { color: Colors.text, fontSize: 22, fontWeight: '800' },
  subtitle: { color: Colors.textMuted, fontSize: 13, marginTop: 2 },
  section: { marginBottom: Spacing.lg },
  sectionTitle: {
    color: Colors.textMuted,
    fontSize: 11,
    fontWeight: '700',
    letterSpacing: 1.2,
    textTransform: 'uppercase',
    marginBottom: Spacing.sm,
  },
  contactCard: {
    backgroundColor: Colors.surface,
    borderRadius: 14,
    padding: Spacing.md,
    flexDirection: 'row',
    justifyContent: 'space-between',
    alignItems: 'center',
    borderWidth: 1,
    borderColor: Colors.border,
    marginBottom: 8,
  },
  contactInfo: { flex: 1, gap: 4 },
  contactName: { color: Colors.text, fontSize: 14, fontWeight: '600' },
  roleBadge: {
    alignSelf: 'flex-start',
    backgroundColor: Colors.normalDim,
    borderRadius: 6,
    paddingHorizontal: 8,
    paddingVertical: 2,
    borderWidth: 1,
    borderColor: Colors.normal + '40',
  },
  roleBadgeRed: {
    backgroundColor: Colors.criticalDim,
    borderColor: Colors.critical + '40',
  },
  roleText: { color: Colors.normal, fontSize: 10, fontWeight: '700' },
  callBtn: {
    flexDirection: 'row',
    alignItems: 'center',
    gap: 6,
    backgroundColor: Colors.accent + '15',
    borderRadius: 10,
    paddingHorizontal: 14,
    paddingVertical: 8,
    borderWidth: 1,
    borderColor: Colors.accent + '50',
  },
  callBtnIcon: { fontSize: 14 },
  callBtnText: { color: Colors.accent, fontSize: 13, fontWeight: '700' },
  alertCard: {
    backgroundColor: Colors.surface,
    borderRadius: 14,
    padding: Spacing.md,
    marginBottom: 10,
    borderWidth: 1,
    borderColor: Colors.border,
    borderLeftWidth: 3,
  },
  alertHeader: { flexDirection: 'row', alignItems: 'center', marginBottom: 8, gap: 10 },
  alertIcon: { fontSize: 20 },
  alertMeta: { flex: 1 },
  alertType: { fontSize: 12, fontWeight: '700', letterSpacing: 0.5 },
  alertTime: { color: Colors.textMuted, fontSize: 11, marginTop: 1 },
  alertMessage: { color: Colors.text, fontSize: 14, lineHeight: 20, marginBottom: 10 },
  valuesRow: { flexDirection: 'row', flexWrap: 'wrap', gap: 6, marginBottom: 8 },
  valueChip: {
    backgroundColor: Colors.surfaceElevated,
    borderRadius: 6,
    paddingHorizontal: 8,
    paddingVertical: 3,
    borderWidth: 1,
    borderColor: Colors.border,
  },
  valueChipText: { fontSize: 11, fontWeight: '600' },
  fullTime: { color: Colors.textDim, fontSize: 10 },
  empty: { alignItems: 'center', paddingTop: 40, gap: 10 },
  emptyIcon: { fontSize: 40 },
  emptyText: { color: Colors.textMuted, fontSize: 16 },
});