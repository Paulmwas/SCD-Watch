import React, { useEffect, useRef } from 'react';
import { View, Text, StyleSheet, Animated } from 'react-native';
import { Colors, Spacing } from '../services/theme';

interface Props {
  isAlert: boolean;
  isConnected: boolean;
}

export default function StatusBanner({ isAlert, isConnected }: Props) {
  const blinkAnim = useRef(new Animated.Value(1)).current;

  useEffect(() => {
    if (isAlert) {
      Animated.loop(
        Animated.sequence([
          Animated.timing(blinkAnim, { toValue: 0.3, duration: 500, useNativeDriver: true }),
          Animated.timing(blinkAnim, { toValue: 1, duration: 500, useNativeDriver: true }),
        ])
      ).start();
    } else {
      blinkAnim.setValue(1);
    }
  }, [isAlert]);

  if (!isConnected) {
    return (
      <View style={[styles.banner, styles.connecting]}>
        <Text style={styles.dot}>◎</Text>
        <Text style={styles.text}>Connecting to SCD-Watch…</Text>
      </View>
    );
  }

  if (isAlert) {
    return (
      <Animated.View style={[styles.banner, styles.alertBanner, { opacity: blinkAnim }]}>
        <Text style={styles.dot}>⚠</Text>
        <Text style={[styles.text, { color: Colors.critical }]}>VOC RISK DETECTED — SEEK CARE</Text>
      </Animated.View>
    );
  }

  return (
    <View style={[styles.banner, styles.normalBanner]}>
      <View style={styles.liveIndicator}>
        <View style={styles.liveDot} />
        <Text style={styles.liveText}>LIVE</Text>
      </View>
      <Text style={styles.text}>All parameters within normal range</Text>
    </View>
  );
}

const styles = StyleSheet.create({
  banner: {
    flexDirection: 'row',
    alignItems: 'center',
    paddingHorizontal: Spacing.md,
    paddingVertical: 10,
    borderRadius: 12,
    gap: 8,
    marginBottom: Spacing.md,
  },
  connecting: {
    backgroundColor: Colors.surfaceElevated,
    borderWidth: 1,
    borderColor: Colors.border,
  },
  normalBanner: {
    backgroundColor: Colors.normalDim,
    borderWidth: 1,
    borderColor: Colors.normal + '40',
  },
  alertBanner: {
    backgroundColor: Colors.criticalDim,
    borderWidth: 1,
    borderColor: Colors.critical + '60',
  },
  dot: {
    fontSize: 14,
    color: Colors.critical,
  },
  text: {
    color: Colors.text,
    fontSize: 13,
    fontWeight: '500',
    flex: 1,
  },
  liveIndicator: {
    flexDirection: 'row',
    alignItems: 'center',
    gap: 5,
  },
  liveDot: {
    width: 7,
    height: 7,
    borderRadius: 4,
    backgroundColor: Colors.normal,
  },
  liveText: {
    color: Colors.normal,
    fontSize: 10,
    fontWeight: '700',
    letterSpacing: 1.5,
  },
});