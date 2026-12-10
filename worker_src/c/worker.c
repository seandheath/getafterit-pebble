#include <pebble_worker.h>
#include "../../src/c/workout.h"

// Appends heart rate samples to the run the app left going, until the app reopens and stops it.
static time_t s_start;
static int s_count;
static uint8_t s_piece[PERSIST_DATA_MAX_LENGTH];  // the last, partly filled piece

static bool append(uint8_t v) {
  int at = s_count % PERSIST_DATA_MAX_LENGTH;
  s_piece[at] = v;
  if (persist_write_data(SAMPLES_KEY + 1 + s_count / PERSIST_DATA_MAX_LENGTH, s_piece, at + 1) != at + 1) return false;
  if (persist_write_int(SAMPLES_KEY, s_count + 1) < 0) return false;
  s_count++;
  return true;
}

// Sampling ends, so a worker the app can't stop (the run ended on the phone) costs nothing.
static void stop(void) {
  tick_timer_service_unsubscribe();
  health_service_set_heart_rate_sample_period(0);
}

static void tick(struct tm *tick_time, TimeUnits units_changed) {
  // The app deletes the key on opening, so a worker it's still killing doesn't write over its samples.
  if (!persist_exists(WORKER_START_KEY)) {
    stop();
    return;
  }
  int due = (time(NULL) - s_start) / WORKOUT_SAMPLE_S + 1;
  int hr = (int)health_service_peek_current_value(HealthMetricHeartRateBPM);
  while (s_count < due) {
    if (!append(s_count == due - 1 && hr > 0 && hr < SAMPLE_PAUSED ? hr : 0)) {
      // Storage full: the app finds the samples short when it reopens, and says so.
      stop();
      return;
    }
  }
}

int main(void) {
  if (!persist_exists(WORKER_START_KEY)) return 0;
  s_start = persist_read_int(WORKER_START_KEY);
  s_count = persist_exists(SAMPLES_KEY) ? persist_read_int(SAMPLES_KEY) : 0;
  int filled = s_count % PERSIST_DATA_MAX_LENGTH;
  if (filled) persist_read_data(SAMPLES_KEY + 1 + s_count / PERSIST_DATA_MAX_LENGTH, s_piece, filled);
  health_service_set_heart_rate_sample_period(WORKOUT_SAMPLE_S);
  tick_timer_service_subscribe(SECOND_UNIT, tick);
  worker_event_loop();
  health_service_set_heart_rate_sample_period(0);
}
