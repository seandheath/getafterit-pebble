#pragma once

// Shared with the background worker, which keeps a running activity's heart rate samples while the app is closed.
// Samples are kept as the app's write_pieces does: their count at SAMPLES_KEY, then PERSIST_DATA_MAX_LENGTH
// bytes at each key from SAMPLES_KEY + 1.
#define SAMPLES_KEY 100
#define WORKER_START_KEY 99  // the run's start, for the worker to line its samples up with the app's
// A run's heart rate every WORKOUT_SAMPLE_S, a byte each: bpm, 0 for none, or SAMPLE_PAUSED.
#define WORKOUT_SAMPLE_S 5
#define SAMPLE_PAUSED 255

// Live per-sample wrist HR; falls back to the 1-minute filtered metric while raw has no reading yet.
static inline int wrist_hr(void) {
  int hr = (int)health_service_peek_current_value(HealthMetricHeartRateRawBPM);
  return hr > 0 ? hr : (int)health_service_peek_current_value(HealthMetricHeartRateBPM);
}
