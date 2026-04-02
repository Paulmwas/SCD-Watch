import React, { useEffect, useRef } from 'react';
import { View, Text, StyleSheet, Animated } from 'react-native';
import { SensorStatus } from '../types';
import { Colors, Spacing } from '../services/theme';

interface Props {
  label: string;
  value: number | string;
  unit: string;
  status: SensorStatus;
  subLabel?: string;
  accentColor: string;
  icon: string;
  compact?: boolean;
}

const STATUS_COLOR: Record<SensorStatus, string> = {
  normal: Colors.normal,
  warning: Colors.warning,
  critical: Colors.critical,
};

const STATUS_BG: Record<SensorStatus, string> = {
  normal: Colors.normalDim,
  warning: Colors.warningDim,
  critical: Colors.criticalDim,
};

export default function SensorCard({ label, value, unit, status, subLabel, accentColor, icon, compact }: Props) {
  const pulseAnim = useRef(new Animated.Value(1)).current;
  const prevStatus = useRef(status);

  useEffect(() => {
    if (status === 'critical') {
      Animated.loop(
        Animated.sequence([
          Animated.timing(pulseAnim, { toValue: 1.15, duration: 600, useNativeDriver: true }),
          Animated.timing(pulseAnim, { toValue: 1, duration: 600, useNativeDriver: true }),
        ])
      ).start();
    } else {
      pulseAnim.setValue(1);
    }
  }, [status]);

  const ringColor = STATUS_COLOR[status];
  const ringBg = STATUS_BG[status];

  return (
    <View style={[styles.card, compact && styles.cardCompact]}>
      {/* Status ring accent bar */}
      <View style={[styles.accentBar, { backgroundColor: ringColor }]} />

      <View style={styles.content}>
        <View style={styles.header}>
          <Text style={styles.icon}>{icon}</Text>
          <Text style={styles.label}>{label}</Text>
          <View style={[styles.statusDot, { backgroundColor: ringColor }]} />
        </View>

        <Animated.View style={{ transform: [{ scale: pulseAnim }] }}>
          <Text style={[styles.value, { color: accentColor }]}>
            {value}
            <Text style={styles.unit}> {unit}</Text>
          </Text>
        </Animated.View>

        {subLabel ? (
          <Text style={styles.subLabel}>{subLabel}</Text>
        ) : null}

        <View style={[styles.statusBadge, { backgroundColor: ringBg, borderColor: ringColor + '50' }]}>
          <Text style={[styles.statusText, { color: ringColor }]}>
            {status.toUpperCase()}
          </Text>
        </View>
      </View>
    </View>
  );
}

const styles = StyleSheet.create({
  card: {
    backgroundColor: Colors.surface,
    borderRadius: 16,
    overflow: 'hidden',
    borderWidth: 1,
    borderColor: Colors.border,
    flex: 1,
    minWidth: 150,
  },
  cardCompact: {
    minWidth: 0,
  },
  accentBar: {
    height: 3,
    width: '100%',
  },
  content: {
    padding: Spacing.md,
  },
  header: {
    flexDirection: 'row',
    alignItems: 'center',
    marginBottom: Spacing.sm,
  },
  icon: {
    fontSize: 14,
    marginRight: 6,
  },
  label: {
    color: Colors.textMuted,
    fontSize: 11,
    fontWeight: '600',
    letterSpacing: 1,
    textTransform: 'uppercase',
    flex: 1,
  },
  statusDot: {
    width: 7,
    height: 7,
    borderRadius: 4,
  },
  value: {
    fontSize: 32,
    fontWeight: '700',
    letterSpacing: -1,
    lineHeight: 36,
  },
  unit: {
    fontSize: 14,
    fontWeight: '400',
    color: Colors.textMuted,
  },
  subLabel: {
    color: Colors.textMuted,
    fontSize: 11,
    marginTop: 2,
    marginBottom: 6,
  },
  statusBadge: {
    marginTop: 10,
    alignSelf: 'flex-start',
    paddingHorizontal: 8,
    paddingVertical: 3,
    borderRadius: 6,
    borderWidth: 1,
  },
  statusText: {
    fontSize: 9,
    fontWeight: '700',
    letterSpacing: 1.2,
  },
});