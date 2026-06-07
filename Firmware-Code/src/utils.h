#pragma once

#include <Arduino.h>
#include <math.h>
#include "config.h"

// ─── Digital low-pass filter (IIR first-order) ───────────────
// alpha: 0–1 (higher = faster response / less smoothing)
inline float lowPass(float input, float prev, float alpha) {
    return alpha * input + (1.0f - alpha) * prev;
}

// ─── Hard clamp ──────────────────────────────────────────────
inline float clamp(float val, float minVal, float maxVal) {
    return (val < minVal) ? minVal : (val > maxVal) ? maxVal : val;
}

// ─── Ring buffer for HRV RR-interval collection ──────────────
// Stores up to HRV_WINDOW_SIZE RR intervals (ms) and computes RMSSD.
struct RingBuffer {
    float  data[HRV_WINDOW_SIZE];
    int    head;
    int    count;

    RingBuffer() : head(0), count(0) {
        for (int i = 0; i < HRV_WINDOW_SIZE; i++) data[i] = 0.0f;
    }

    void push(float val) {
        data[head] = val;
        head = (head + 1) % HRV_WINDOW_SIZE;
        if (count < HRV_WINDOW_SIZE) count++;
    }

    void reset() {
        head = 0;
        count = 0;
        for (int i = 0; i < HRV_WINDOW_SIZE; i++) data[i] = 0.0f;
    }

    // RMSSD = sqrt( mean( (RR[i+1] - RR[i])^2 ) ) over consecutive pairs
    float rmssd() const {
        if (count < 2) return 0.0f;

        float sumSq = 0.0f;
        int pairs = 0;
        for (int i = 1; i < count; i++) {
            // Walk the buffer in insertion order
            int idx1 = (head - count + i - 1 + HRV_WINDOW_SIZE) % HRV_WINDOW_SIZE;
            int idx2 = (head - count + i     + HRV_WINDOW_SIZE) % HRV_WINDOW_SIZE;
            float diff = data[idx2] - data[idx1];
            sumSq += diff * diff;
            pairs++;
        }
        if (pairs == 0) return 0.0f;
        return sqrtf(sumSq / (float)pairs);
    }

    bool full() const { return count >= HRV_WINDOW_SIZE; }
    bool empty() const { return count == 0; }
};

// ─── Simple moving average (last N values) ───────────────────
template<int N>
struct MovingAvg {
    float buf[N];
    int   idx;
    int   cnt;

    MovingAvg() : idx(0), cnt(0) {
        for (int i = 0; i < N; i++) buf[i] = 0.0f;
    }

    void push(float v) {
        buf[idx] = v;
        idx = (idx + 1) % N;
        if (cnt < N) cnt++;
    }

    float average() const {
        if (cnt == 0) return 0.0f;
        float s = 0.0f;
        for (int i = 0; i < cnt; i++) s += buf[i];
        return s / (float)cnt;
    }

    void reset() { idx = 0; cnt = 0; for (int i = 0; i < N; i++) buf[i] = 0.0f; }
    bool ready() const { return cnt >= N; }
};
