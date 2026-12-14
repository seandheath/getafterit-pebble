#include <pebble.h>
#include "workout.h"

#define STAT_SLOTS 6
#define MAP_SLOTS 5  // top left, top right, bottom left, bottom right, top centre
#define MAP_W 200
#define MAP_H 228
#define ZOOM_MIN 14
#define ZOOM_MAX 17
#define CORNER_MARGIN 4  // corner text hugs the screen's outer edges, growing inward
#define BOX_H 56
#define CENTRE_W 64  // the map's top centre field
#define CADENCE_WINDOW_S 15
#define GPS_STALE_S 10
#define HEADER_H 24
#define ACTION_BAR_W 30
// Companion (Android) command keys; fixed numbers outside the generated message keys.
#define CMD_START_KEY 1
#define CMD_STOP_KEY 2
#define ZOOM_KEY 3
#define SCROLL_X_KEY 4  // map dragged away from the runner, screen pixels
#define SCROLL_Y_KEY 5
#define MODE_KEY 6      // index of the activity picked on the watch
#define HELLO_KEY 7     // watchapp ready to receive; the companion replies with settings and run state
#define PAUSED_KEY 8    // 1 to pause the run, 0 to resume; sent when the runner changes it
#define WATCH_HR_KEY 10 // the wrist sensor's heart rate, every WATCH_HR_S while recording without a strap
#define FORWARDS_UP_KEY 11  // with every state: the map's orientation, which the phone draws it in
#define BOOKMARK_KEY 12  // Select pressed during a run; the phone marks the moment
#define INBOX_KEY 13     // with the hello: the most bytes a message to the watch can hold
#define STORAGE_KEY 14   // after new activities: the bytes of them that couldn't be kept, 0 when all were
#define WORKOUT_KEY 15   // a piece of a run's heart rate: uint16 offset, then its bytes
#define WORKOUT_END_KEY 16  // the queued workout's length, after its last piece; the ack means it's saved
#define QUEUED_KEY 17    // with the hello: runs still to send
#define LAP_KEY 18       // the runner asked for a new lap; the phone starts it and sends the lap number back
#define STOPPED_KEY 19   // with WORKOUT_END: the run was stopped, not sent while in progress
// The phone/watch protocol, major << 8 | minor, in every message to the phone. Majors must match;
// a minor only adds keys, which the other side ignores.
#define PROTOCOL_KEY 20
#define WANTS_MAP_KEY 21  // with every state: the activity in hand has a map screen, so the phone draws one
#define ACTIVITY_KEY 22   // until the activity in hand has its buttons: its name, for the config page to send them and its screens
#define ACTIVITIES_KEY 23 // the phone's activity records as received, for the config page to list
#define PROTOCOL_MAJOR 2
#define PROTOCOL_MINOR 0
#define WATCH_HR_S 5
#define DRAG_MIN_PX 6   // smaller finger movements are taps, not drags
// Companion → watch keys. Lengths in meters, pace in seconds per km.
#define CO_RUN_STARTED 110
#define CO_RUN_STOPPED 111
#define CO_RUN_PAUSED 117  // the phone's pause state, which the watch shows; with CO_RUN_STARTED and on each change
// Ski totals, sent with the run totals: downhill distance, run/lift state (SkiState on the phone),
// runs, vertical descent in meters and top speed in cm/s.
#define CO_SKI_DOWN 112
#define CO_SKI_STATE 113
#define CO_SKI_RUNS 137
#define CO_SKI_VERT 138
#define CO_SKI_TOP 139
#define CO_PACE 120
#define CO_MOVING 122
#define CO_DIST 123
#define CO_GAIN 124
#define CO_LOSS 125
// Companion map: GPS fix, course progress and the map image.
#define CO_FIX 126
#define CO_ELEV 127
#define CO_REMAIN 128      // meters to the end of the course, -1 without one
// Laps of the course, sent with CO_REMAIN: how many (0 to repeat until stopping) and meters to the end of this one.
#define CO_ROUTE_LAPS 115
#define CO_LAP_REMAIN 116
// Laps, which the phone keeps, with the run totals: the lap under way (from 1), seconds into it with pauses, and
// meters and moving seconds by its start; the last lap's seconds, meters and moving seconds once there is one.
#define CO_LAP 114
#define CO_LAP_S 118
#define CO_LAP_START_M 119
#define CO_LAP_START_MOVING 162
#define CO_LAST_LAP_S 121
#define CO_LAST_LAP_M 161
#define CO_LAST_LAP_MOVING 163
// Miles or km, with the run totals: moving seconds by the last whole one, and that one's moving seconds once done.
#define CO_SPLIT_START_MOVING 164
#define CO_LAST_SPLIT_S 165
// A workout timer, with the run totals while one runs: the round (from 1) of how many (0 for no limit), the phase
// (a TimerPhase), seconds left in it (-1 when nothing ends it), seconds into the round and the work so far.
#define CO_TIMER_ROUND 166
#define CO_TIMER_ROUNDS 167
#define CO_TIMER_PHASE 168
#define CO_TIMER_LEFT_S 169
#define CO_TIMER_WORK_S 172
#define CO_TIMER_ROUND_S 173
// With the run totals: seconds in the zone the heart rate is in now, and in zones 2+, 3+, 4+ and 5; the top speed
// (cm/s); the sunset (Unix seconds). As if skiing: the last run's drop, time, top speed and distance; the longest
// run, the tallest, the time on runs and on lifts; the highest elevation and the height above the lowest.
#define CO_ZONE_NOW_S 174
#define CO_ZONE_2_UP_S 175  // then 176, 177 and 178 for zones 3+, 4+ and 5
#define CO_MAX_SPEED 179
#define CO_CLIMB_TO_GO 180  // with the route's progress: meters of climb left
#define CO_SUNSET 181
#define CO_LAST_RUN_DROP 182
#define CO_LAST_RUN_S 183
#define CO_LAST_RUN_TOP 184
#define CO_LAST_RUN_M 185
#define CO_LONGEST_RUN 186
#define CO_TALLEST_RUN 187
#define CO_ON_RUNS_S 188
#define CO_ON_LIFTS_S 189
#define CO_PEAK_ALT 190
#define CO_ABOVE_BASE 191
#define CO_OFF_COURSE 129
#define CO_IMG_OFFSET 130
#define CO_IMG_DATA 131
#define CO_MARKER_X 132
#define CO_MARKER_Y 133
#define CO_MARKER_DIR 134
#define CO_ERROR 135
#define CO_HR 136          // chest-strap heart rate from the companion, bpm
#define CO_PROTOCOL 153    // the phone's protocol, with its settings
#define STRAP_HR_FRESH_S 30  // keep strap HR through brief dropouts before falling back to the wrist
// The companion sends settings as soon as the watchapp opens; silence after
// this long means it isn't installed (or can't be reached).
#define COMPANION_WAIT_MS 8000
// Settings from the companion: int32 scalars, slot lists as bytes.
#define SET_MILES_KEY 140
#define SET_BACKLIGHT_KEY 141
#define SET_MAX_HR_KEY 142
#define SET_OVERLAY_KEY 143
#define SET_ZONES_KEY 148  // the bpm each of the 5 heart rate zones starts at, rising
#define SET_ACTIVITIES_KEY 145  // the watch's activities, as Activity records one after another
#define SET_MODE_KEY 146        // index of the picked activity
#define SET_FORWARDS_UP_KEY 151
// From the config page (src/pkjs), which keeps the watch's own settings: 141, 143, 151, 157, 160, 171 together.
#define SET_SCREENS_KEY 152  // the screens of the activity named in SET_SCREENS_FOR
#define CFG_READY_KEY 156    // the config page's script started: it wants the activities and the one in hand
#define SET_OFF_ROUTE_KEY 157
#define SET_SCREENS_FOR_KEY 158
#define SET_SHOWN_KEY 159    // a byte per activity of the last ACTIVITIES, 1 when the picker lists it
#define SET_STOP_HOLD_KEY 160  // with the options: ms a held Stop takes
#define SET_BUTTONS_KEY 170    // with SET_SCREENS_FOR: the activity's buttons, a BUTTON_SLOTS layout
#define SET_DOUBLE_MS_KEY 171  // with the options: the most ms between the presses of a double press
#define RUN_KEY 1
#define SETTINGS_KEY 10  // 2-9 held earlier layouts
// Each kept as its length at the first key, then PERSIST_DATA_MAX_LENGTH pieces from the next.
#define ACT_KEY 50        // the activity records; 20-49 held earlier layouts
#define SHOWN_KEY 60      // SET_SHOWN as last received
#define QUEUE_KEY 200     // runs the phone missed some of, each a uint16 length then the record, until sent
// During a run the phone sends totals every 5 s; this long without them, it has missed some.
#define PHONE_MISSED_S 15
// Bytes of a workout in each message, leaving room in the outbox for the keys and offset.
#define WORKOUT_PIECE 900
#define OUTBOX_BYTES 1024
// The largest message is a 4000-byte piece of the map with its marker (4052 bytes). The most the watch allows
// (8200) takes heap the map and screens need: with it, opening the inbox fails once the app grows.
#define INBOX_BYTES 4400
#define SUMMARY_ROW_H 36

typedef enum {
  STAT_NONE,
  STAT_DIST,
  STAT_ELAPSED,
  STAT_MOVING,
  STAT_PACE,
  STAT_AVG_PACE,
  STAT_HR,
  STAT_AVG_HR,
  STAT_MAX_HR,
  STAT_HR_ZONE,
  STAT_ELEV,
  STAT_GAIN,
  STAT_LOSS,
  STAT_REMAIN,
  STAT_ETA,
  STAT_LAP_TIME,
  STAT_LAP_PACE,
  STAT_CADENCE,
  STAT_CLOCK,
  STAT_BATTERY,
  STAT_RUNS,
  STAT_VERT,
  STAT_TOP_SPEED,
  STAT_DOWN_DIST,
  STAT_SKI_STATE,
  STAT_LAP,
  STAT_LAP_REMAIN,
  STAT_LAP_ETA,
  STAT_SPEED,
  STAT_AVG_SPEED,
  STAT_LAP_SPEED,
  STAT_LAP_DIST,
  STAT_LAST_LAP_TIME,
  STAT_LAST_LAP_PACE,
  STAT_SPLIT_TIME,
  STAT_SPLIT_PACE,
  STAT_LAST_SPLIT_TIME,
  STAT_LAST_SPLIT_PACE,
  STAT_ZONE_NOW,
  STAT_ZONE_2_UP,
  STAT_ZONE_3_UP,
  STAT_ZONE_4_UP,
  STAT_ZONE_5,
  STAT_MAX_SPEED,
  STAT_CLIMB_TO_GO,
  STAT_DAYLIGHT,
  STAT_LAST_RUN_VERT,
  STAT_LAST_RUN_TIME,
  STAT_LAST_RUN_TOP,
  STAT_LAST_RUN_AVG,
  STAT_LAST_RUN_DIST,
  STAT_LONGEST_RUN,
  STAT_TALLEST_RUN,
  STAT_PEAK_ALT,
  STAT_AVG_VERT,
  STAT_ON_RUNS,
  STAT_ON_LIFTS,
  STAT_ABOVE_BASE,
  STAT_ROUND,  // the workout timer's
  STAT_WORK,
  STAT_COUNT,
} Stat;

// What a button does during a run; the config page's ACTION_NAMES follow this order.
typedef enum {
  ACT_NONE,
  ACT_BOOKMARK,
  ACT_LAP,
  ACT_PAUSE,
  ACT_RESUME,
  ACT_STOP,
  ACT_NEXT_SCREEN,
  ACT_PREV_SCREEN,
  ACT_ZOOM_IN,
  ACT_ZOOM_OUT,
  ACT_RECENTRE,
  ACT_FLIP,
  ACT_TOUCH_LOCK,
  ACT_BACKLIGHT,
  ACT_COUNT,
  ACT_START = ACT_COUNT,  // holding Select before the run, which no layout changes
} Action;

// A layout: for each place (map screen, stats screen, paused), each button (in ButtonId order: Back, Up,
// Select, Down) and each gesture (press, hold, double press), an Action.
enum { PLACE_MAP, PLACE_STATS, PLACE_PAUSED, PLACES };
enum { GESTURE_PRESS, GESTURE_HOLD, GESTURE_DOUBLE, GESTURES };
#define BUTTON_SLOTS (PLACES * NUM_BUTTONS * GESTURES)

typedef enum {
  TIMER_WORK,
  TIMER_REST,
  TIMER_DONE,
  TIMER_NONE,  // no timer runs
} TimerPhase;

typedef enum {
  KIND_GPS,      // the companion records a track
  KIND_WORKOUT,  // heart rate and time; the phone records heart rate at the start location
  KIND_SKI,      // a GPS track split into runs and lifts
} Kind;


typedef enum {
  OVERLAY_NONE,
  OVERLAY_BAR,      // slots 0-1 in a bar along the bottom
  OVERLAY_CORNERS,  // slots 0-3 in the corners
} Overlay;

typedef enum {
  SCREEN_STATS,  // a page of STAT_SLOTS
  SCREEN_MAP,    // a map with MAP_SLOTS fields over it
  SCREEN_HR,     // heart rate on a zone arc, with a row of two stats above (slots 0-1) and below (2-3), each optional
} ScreenType;

// One screen Up/Down steps to.
typedef struct {
  uint8_t type;
  uint8_t slots[STAT_SLOTS];
} Screen;

// An activity defined on the phone, pointing into its record: the name, NUL-terminated and in
// upper case, then its kind. The config page sends the picked one's screens on each pick.
typedef struct {
  const char *name;
  uint8_t kind;
} Activity;

typedef struct {
  bool miles;
  bool backlight;  // keep the backlight on while the app is open
  uint8_t max_hr;
  uint8_t zones[5];  // bpm each zone starts at
  uint8_t overlay;
  uint8_t mode;  // index into s_acts
  uint8_t act_count;
  bool forwards_up;
  bool off_route;  // vibrate on leaving the route
  uint16_t stop_hold_ms;  // a held Stop takes this long
  uint16_t double_ms;     // the most between the presses of a double press
} Settings;

static Settings s_settings = {
  .miles = true,
  .backlight = false,
  .max_hr = 190,
  .zones = {95, 114, 133, 152, 171},  // 50, 60, 70, 80 and 90% of 190
  .overlay = OVERLAY_CORNERS,
  .mode = 0,
  .act_count = 1,
  .stop_hold_ms = 2000,
  .double_ms = 300,
};

// Each kind's buttons until the config page sends the activity's; the same as DEFAULT_BUTTONS in src/pkjs/index.js.
// Rows are Back, Up, Select, Down; columns press, hold, double press.
static const uint8_t DEFAULT_BUTTONS[3][BUTTON_SLOTS] = {
  [KIND_GPS] = {
    ACT_RECENTRE, ACT_NONE, ACT_TOUCH_LOCK, ACT_PREV_SCREEN, ACT_ZOOM_IN, ACT_NONE,  // map
    ACT_BOOKMARK, ACT_PAUSE, ACT_LAP, ACT_NEXT_SCREEN, ACT_ZOOM_OUT, ACT_NONE,
    ACT_NONE, ACT_NONE, ACT_NONE, ACT_PREV_SCREEN, ACT_NONE, ACT_NONE,  // stats
    ACT_BOOKMARK, ACT_PAUSE, ACT_LAP, ACT_NEXT_SCREEN, ACT_NONE, ACT_NONE,
    ACT_NONE, ACT_NONE, ACT_NONE, ACT_NONE, ACT_STOP, ACT_NONE,  // paused
    ACT_FLIP, ACT_NONE, ACT_NONE, ACT_RESUME, ACT_NONE, ACT_NONE,
  },
  [KIND_WORKOUT] = {
    ACT_NONE, ACT_NONE, ACT_NONE, ACT_NONE, ACT_NONE, ACT_NONE,  // map, which a workout hasn't
    ACT_NONE, ACT_NONE, ACT_NONE, ACT_NONE, ACT_NONE, ACT_NONE,
    ACT_NONE, ACT_NONE, ACT_NONE, ACT_PREV_SCREEN, ACT_NONE, ACT_NONE,  // stats
    ACT_BOOKMARK, ACT_PAUSE, ACT_LAP, ACT_NEXT_SCREEN, ACT_NONE, ACT_NONE,
    ACT_NONE, ACT_NONE, ACT_NONE, ACT_NONE, ACT_STOP, ACT_NONE,  // paused
    ACT_NONE, ACT_NONE, ACT_NONE, ACT_RESUME, ACT_NONE, ACT_NONE,
  },
  // No laps on the slopes, so Select presses aren't held back waiting for a second.
  [KIND_SKI] = {
    ACT_RECENTRE, ACT_NONE, ACT_TOUCH_LOCK, ACT_PREV_SCREEN, ACT_ZOOM_IN, ACT_NONE,  // map
    ACT_BOOKMARK, ACT_PAUSE, ACT_NONE, ACT_NEXT_SCREEN, ACT_ZOOM_OUT, ACT_NONE,
    ACT_NONE, ACT_NONE, ACT_NONE, ACT_PREV_SCREEN, ACT_NONE, ACT_NONE,  // stats
    ACT_BOOKMARK, ACT_PAUSE, ACT_NONE, ACT_NEXT_SCREEN, ACT_NONE, ACT_NONE,
    ACT_NONE, ACT_NONE, ACT_NONE, ACT_NONE, ACT_STOP, ACT_NONE,  // paused
    ACT_FLIP, ACT_NONE, ACT_NONE, ACT_RESUME, ACT_NONE, ACT_NONE,
  },
};
static uint8_t s_buttons[BUTTON_SLOTS];  // the config page's, for the activity at s_buttons_mode
static int s_buttons_mode = -1;
// The activity whose screens the config page sent and the watch refused: not asked for again until it changes.
static int s_refused_mode = -1;
static Action action_of(ButtonId button, int gesture);

// Until the phone sends its activities, a plain run.
static const uint8_t DEFAULT_ACTS[] = {'R', 'U', 'N', 0, KIND_GPS};
static uint8_t *s_act_data;  // the records s_acts points into
static size_t s_act_len;
static Activity *s_acts;
static uint8_t *s_shown;  // a byte per activity, 1 when the picker lists it
static bool s_send_acts;  // the config page hasn't had the activities yet
// The picked activity's screens, as the config page last sent them for s_screens_mode; -1 for none yet.
static Screen *s_screens;
static int s_screen_count;
static int s_screens_mode = -1;

// Reads [len] bytes of activity records into [into] when given; their count, or 0 unless
// there's at least one and all are valid.
static int parse_activities(const uint8_t *data, size_t len, Activity *into) {
  int count = 0;
  size_t i = 0;
  while (i < len) {
    const uint8_t *nul = memchr(data + i, 0, len - i);
    if (!nul || (size_t)(nul - data) + 2 > len) return 0;
    const char *name = (const char *)data + i;
    i = nul - data + 1;
    uint8_t kind = data[i++];
    if (kind > KIND_SKI) return 0;
    if (into) into[count] = (Activity){name, kind};
    count++;
  }
  return count;
}

// Makes a copy of [data] the activities; their count, or 0 if they aren't valid or don't fit in memory.
static int set_activities(const uint8_t *data, size_t len) {
  int count = parse_activities(data, len, NULL);
  if (!count) return 0;
  uint8_t *copy = malloc(len);
  Activity *acts = malloc(count * sizeof(Activity));
  uint8_t *shown = malloc(count);
  if (!copy || !acts || !shown) {
    free(copy);
    free(acts);
    free(shown);
    return 0;
  }
  memcpy(copy, data, len);
  parse_activities(copy, len, acts);
  free(s_act_data);
  free(s_acts);
  free(s_shown);
  s_act_data = copy;
  s_act_len = len;
  s_acts = acts;
  // All listed until the config page says which, and screens and buttons again from it: the indexes may have moved.
  s_shown = shown;
  memset(s_shown, 1, count);
  s_screens_mode = -1;
  s_buttons_mode = -1;
  s_refused_mode = -1;
  s_send_acts = true;
  return count;
}

// Makes a copy of [len] bytes of screens those of activity [mode]; false if they aren't valid or don't fit.
static bool set_screens(int mode, const uint8_t *data, size_t len) {
  if (len % sizeof(Screen)) return false;
  const Screen *screens = (const Screen *)data;
  int count = len / sizeof(Screen);
  for (int j = 0; j < count; j++) {
    // A workout has no track to map.
    if (screens[j].type > SCREEN_HR || (screens[j].type == SCREEN_MAP && s_acts[mode].kind == KIND_WORKOUT)) return false;
    for (int k = 0; k < STAT_SLOTS; k++) {
      if (screens[j].slots[k] >= STAT_COUNT) return false;
    }
  }
  Screen *copy = malloc(len ? len : 1);
  if (!copy) return false;
  memcpy(copy, data, len);
  free(s_screens);
  s_screens = copy;
  s_screen_count = count;
  s_screens_mode = mode;
  return true;
}

// Keeps [len] bytes of [data] at [key] (see ACT_KEY); false if the watch's storage is full.
static int pieces_of(int len) {
  return (len + PERSIST_DATA_MAX_LENGTH - 1) / PERSIST_DATA_MAX_LENGTH;
}

// Deletes the pieces at [key] from [from] on: as many as were last kept, and any past a gap.
static void delete_pieces_from(uint32_t key, int from) {
  int kept = persist_exists(key) ? pieces_of(persist_read_int(key)) : 0;
  for (int p = from; p < kept || persist_exists(key + 1 + p); p++) persist_delete(key + 1 + p);
}

static void delete_pieces(uint32_t key) {
  delete_pieces_from(key, 0);
  persist_delete(key);
}

static bool write_pieces(uint32_t key, const uint8_t *data, int len) {
  int pieces = pieces_of(len);
  // Old pieces beyond the new ones go first, to make room, then the length until every piece is written.
  delete_pieces_from(key, pieces);
  persist_delete(key);
  for (int p = 0; p < pieces; p++) {
    int n = len - p * PERSIST_DATA_MAX_LENGTH;
    if (n > PERSIST_DATA_MAX_LENGTH) n = PERSIST_DATA_MAX_LENGTH;
    if (persist_write_data(key + 1 + p, data + p * PERSIST_DATA_MAX_LENGTH, n) != n) {
      delete_pieces(key);
      return false;
    }
  }
  return persist_write_int(key, len) >= 0;
}

// What write_pieces kept at [key], malloc'd, with its length in [len]; NULL when there's nothing or no memory.
static uint8_t *read_pieces(uint32_t key, int *len) {
  if (!persist_exists(key)) return NULL;
  *len = persist_read_int(key);
  uint8_t *data = malloc(*len ? *len : 1);
  if (!data) return NULL;
  for (int p = 0; p * PERSIST_DATA_MAX_LENGTH < *len; p++) {
    int n = *len - p * PERSIST_DATA_MAX_LENGTH;
    persist_read_data(key + 1 + p, data + p * PERSIST_DATA_MAX_LENGTH, n > PERSIST_DATA_MAX_LENGTH ? PERSIST_DATA_MAX_LENGTH : n);
  }
  return data;
}

// The kept activities' count, or 0 when there are none or they can't be read.
static int load_activities(void) {
  int len;
  uint8_t *data = read_pieces(ACT_KEY, &len);
  if (!data) return 0;
  int count = set_activities(data, len);
  free(data);
  if (count && persist_get_size(SHOWN_KEY) == count) persist_read_data(SHOWN_KEY, s_shown, count);
  return count;
}

static const Activity *act(void) {
  return &s_acts[s_settings.mode];
}

// The picker lists the activities the config page shows, and the one in hand, which the phone may have picked.
static bool listed(int m) {
  return s_shown[m] || m == s_settings.mode;
}

static bool workout(void) {
  return act()->kind == KIND_WORKOUT;
}

// The phone has sent the screens of the activity in hand.
static bool has_screens(void) {
  return s_screens_mode == s_settings.mode;
}

// Any of the activity's screens is a map, so the phone draws one.
static bool has_map(void) {
  if (!has_screens()) return false;
  for (int i = 0; i < s_screen_count; i++) {
    if (s_screens[i].type == SCREEN_MAP) return true;
  }
  return false;
}

static struct {
  bool started;
  bool running;
  int elapsed_s;
  int32_t dist_m;
  int32_t moving_s;
  int32_t pace_s_km;  // 0 when stopped
  int32_t pace_shown; // current pace as displayed, seconds per mile or km; 0 for "--"
  bool has_elev;
  int32_t elev_m;
  int32_t gain_m;
  int32_t loss_m;
  int32_t ski_runs;
  int32_t ski_down_m;
  int32_t ski_vert_m;
  int32_t ski_top_cms;
  uint8_t ski_state;  // 0 neither, 1 on a run, 2 on a lift
  bool has_course;
  int32_t remain_m;  // -1 when repeating laps without end
  int32_t route_laps;
  int32_t lap_remain_m;
  bool off_course;
  time_t last_fix;
  int hr;
  int strap_hr;
  time_t strap_hr_at;  // when strap_hr arrived; 0 for never
  int hr_max;
  uint32_t hr_sum;
  uint32_t hr_count;
  int32_t lap;          // 0 until the phone's first totals
  int32_t lap_s;        // seconds into the lap at lap_s_at
  time_t lap_s_at;
  time_t lap_pressed;   // when Lap was last pressed here, which already buzzed
  int32_t lap_start_m;
  int32_t lap_start_moving_s;
  int32_t last_lap_s;   // 0 or less until a lap has ended
  int32_t last_lap_m;
  int32_t last_lap_moving_s;
  int32_t split_start_moving_s;
  uint8_t timer_phase;  // a TimerPhase; the rest as the phone last sent them, at timer_at
  int32_t timer_round;
  int32_t timer_rounds;
  int32_t timer_left_s;
  int32_t timer_round_s;
  int32_t timer_work_s;
  time_t timer_at;
  bool has_zones;
  int32_t zone_now_s;
  int32_t zone_up_s[4];  // zones 2+, 3+, 4+ and 5
  int32_t max_speed_cms;
  int32_t climb_to_go_m;  // -1 when unknown
  int32_t sunset;         // 0 where the sun doesn't set
  bool has_last_run;
  int32_t last_run_drop_m, last_run_s, last_run_top_cms, last_run_m;
  int32_t longest_run_m, tallest_run_m, on_runs_s, on_lifts_s;
  bool has_alt;
  int32_t peak_alt_m, above_base_m;
  int32_t last_split_s;  // 0 or less until a mile or km is done
  int32_t steps[CADENCE_WINDOW_S];
  int steps_i;
  char error[64];
  int32_t scroll_x;  // how far the view is dragged from the runner; 0,0 follows them
  int32_t scroll_y;
  bool dragging;
  bool touch_locked;  // from launch, so a brushing hand can't scroll the map; double Back toggles it
  GPoint drag;       // current finger movement, applied to the shown image
  GPoint shift;      // drags the phone hasn't redrawn yet; cleared when a new image lands
  bool summary;      // run stopped, showing its stats until Back quits
  bool confirm_stop; // asking whether to stop on the watch alone, the phone being out of reach
  bool picking;      // the activity list shown when the app opens
  uint8_t pick;      // highlighted Mode in that list
  int summary_top;   // first row shown
  int screen;  // index into the activity's screens
  time_t workout_start;  // when the run in progress started, for its heart rate samples
  bool phone_missed;     // the phone missed some of it, so its samples are kept to send
  bool phone_recording;  // stopped while the phone was away, which goes on recording until it hears
  int zoom;
  bool has_marker;
  GPoint marker;
  int marker_dir;  // degrees clockwise from image up, -1 when unknown
} s = {.timer_phase = TIMER_NONE};

static const Screen *screen(void) {
  return &s_screens[s.screen];
}

// What survives the app closing mid-run; reopening the app resumes it.
typedef struct {
  bool running;
  int32_t elapsed_s;
  int32_t dist_m;
  int32_t moving_s;
  int32_t gain_m;
  int32_t loss_m;
  int32_t hr_max;
  uint32_t hr_sum;
  uint32_t hr_count;
  int32_t saved_at;
  int32_t workout_start;
  bool phone_missed;
  bool samples_lost;  // the workout's samples didn't fit in storage when the app closed
  bool worker;        // the background worker took over the workout's samples
} RunSave;

static bool s_companion_seen;
static bool s_strap_hr;  // strap readings are fresh, so the wrist sensor runs at its normal rate
// Screen dots and the header show briefly at run start and on screen change.
#define INDICATOR_MS 3000
static bool s_indicator;
static AppTimer *s_indicator_timer;
#define LOCK_SHOWN_MS 1500
static AppTimer *s_lock_timer;  // the padlock shows while this runs, after a lock or unlock
static AppTimer *s_notice_timer;  // s_notice shows while this runs, after a refused change
static const char *s_notice;
static AppTimer *s_note_timer;  // a bookmark, lap or stop note shows while this runs
static const char *s_note;
static ButtonId s_stop_button = NUM_BUTTONS;  // pressed again while the stop note shows, stops
static ButtonId s_hold_fired = NUM_BUTTONS;   // a hold that acted; its release isn't also a press
static bool s_light;  // the backlight kept on
static bool s_companion_missing;
static bool s_pause_changed;  // the runner paused or resumed, not yet sent to the phone
static const char *s_update;  // which app to update when the phone's protocol doesn't match
static time_t s_companion_at;  // last message from the companion
static time_t s_launched_at;
// After this long without hearing from the companion, nudge it: a companion
// restarted while the watchapp stays open doesn't know the app is open.
#define COMPANION_PING_S 15
// Long-press time for zoom and start/stop; the hold ring fills over it.
#define HOLD_MS 500
#define HOLD_SHOW_MS 120  // a quick tap ends sooner, so taps don't flash the ring
static ButtonId s_hold_button = NUM_BUTTONS;  // NUM_BUTTONS when nothing is held
static uint64_t s_hold_start_ms;
static uint32_t s_hold_ms = HOLD_MS;  // how long the current hold takes
static AppTimer *s_hold_timer;

static Window *s_window;
static Layer *s_layer;
// The phone streams a new map into the back buffer while the front one is shown.
static GBitmap *s_front;
static GBitmap *s_back;
static bool s_has_image;
static GPath *s_arrow;
static GPath *s_play;
static const GPathInfo ARROW_INFO = {3, (GPoint[]){{0, -15}, {6, -5}, {-6, -5}}};
static const GPathInfo PLAY_INFO = {3, (GPoint[]){{-6, -8}, {8, 0}, {-6, 8}}};

static int32_t unit_m(void) {
  return s_settings.miles ? 1609 : 1000;
}

static void format_duration(char *buf, size_t n, int secs) {
  if (secs >= 3600) {
    snprintf(buf, n, "%d:%02d:%02d", secs / 3600, secs / 60 % 60, secs % 60);
  } else {
    snprintf(buf, n, "%d:%02d", secs / 60, secs % 60);
  }
}

static void format_pace(char *buf, size_t n, int32_t s_per_km) {
  if (s_per_km <= 0 || s_per_km >= 3600) {
    snprintf(buf, n, "--");
    return;
  }
  format_duration(buf, n, s_per_km * unit_m() / 1000);
}

// Speed in miles or km an hour from seconds per km, to a tenth.
static void format_speed(char *buf, size_t n, int32_t s_per_km) {
  if (s_per_km <= 0) {
    snprintf(buf, n, "--");
    return;
  }
  int32_t tenths = 36000000 / (s_per_km * unit_m());
  snprintf(buf, n, "%ld.%ld", (long)(tenths / 10), (long)(tenths % 10));
}

static void format_distance(char *buf, size_t n, int32_t meters) {
  int32_t hundredths = meters * 100 / unit_m();
  snprintf(buf, n, "%ld.%02ld", (long)(hundredths / 100), (long)(hundredths % 100));
}

// Speed in miles or km an hour from cm/s, to a tenth.
static void format_cms(char *buf, size_t n, int32_t cms) {
  int32_t tenths = cms * 360 / unit_m();
  snprintf(buf, n, "%ld.%ld", (long)(tenths / 10), (long)(tenths % 10));
}

// Meters as feet with miles, else meters.
static int32_t height(int32_t m) {
  return s_settings.miles ? m * 3281 / 1000 : m;
}

static void format_int(char *buf, size_t n, int value, bool known) {
  if (known) {
    snprintf(buf, n, "%d", value);
  } else {
    snprintf(buf, n, "--");
  }
}

// 1-5 by the zone starts from the phone; below zone 1 counts as zone 1.
static int hr_zone(void) {
  int zone = 1;
  while (zone < 5 && s.hr >= s_settings.zones[zone]) zone++;
  return zone;
}

static int cadence_spm(void) {
  int newest = s.steps[(s.steps_i + CADENCE_WINDOW_S - 1) % CADENCE_WINDOW_S];
  int oldest = s.steps[s.steps_i];
  int spm = (newest - oldest) * 60 / (CADENCE_WINDOW_S - 1);
  return spm > 0 ? spm : 0;  // the step count resets at midnight
}

// Following a route for more than one lap.
static bool lapped(void) {
  return s.has_course && s.route_laps != 1;
}

// The workout timer from a totals message; a new round or phase buzzes: long for work, twice for rest, thrice at the end.
static void receive_timer(DictionaryIterator *iter) {
  Tuple *round = dict_find(iter, CO_TIMER_ROUND);
  if (!round) {
    s.timer_phase = TIMER_NONE;
    return;
  }
  uint8_t phase = dict_find(iter, CO_TIMER_PHASE)->value->uint8;
  bool changed = s.timer_phase != TIMER_NONE && (phase != s.timer_phase || round->value->uint16 != s.timer_round);
  if (changed && phase == TIMER_WORK) vibes_long_pulse();
  if (changed && phase == TIMER_REST) vibes_double_pulse();
  if (changed && phase == TIMER_DONE) {
    static const uint32_t THRICE[] = {200, 150, 200, 150, 200};
    vibes_enqueue_custom_pattern((VibePattern){.durations = THRICE, .num_segments = ARRAY_LENGTH(THRICE)});
  }
  s.timer_phase = phase;
  s.timer_round = round->value->uint16;
  s.timer_rounds = dict_find(iter, CO_TIMER_ROUNDS)->value->uint16;
  s.timer_left_s = dict_find(iter, CO_TIMER_LEFT_S)->value->int32;
  s.timer_round_s = dict_find(iter, CO_TIMER_ROUND_S)->value->uint32;
  s.timer_work_s = dict_find(iter, CO_TIMER_WORK_S)->value->uint32;
  s.timer_at = time(NULL);
}

// The rest of a totals message: the zone times, top speed, sunset and the ski day's figures. Each left out is unknown.
static void receive_more(DictionaryIterator *iter) {
  Tuple *t = dict_find(iter, CO_ZONE_NOW_S);
  s.has_zones = t != NULL;
  if (t) {
    s.zone_now_s = t->value->uint32;
    for (int i = 0; i < 4; i++) s.zone_up_s[i] = dict_find(iter, CO_ZONE_2_UP_S + i)->value->uint32;
  }
  s.max_speed_cms = dict_find(iter, CO_MAX_SPEED)->value->uint16;
  t = dict_find(iter, CO_SUNSET);
  s.sunset = t ? t->value->int32 : 0;
  t = dict_find(iter, CO_LAST_RUN_DROP);
  s.has_last_run = t != NULL;
  if (t) {
    s.last_run_drop_m = t->value->uint32;
    s.last_run_s = dict_find(iter, CO_LAST_RUN_S)->value->uint32;
    s.last_run_top_cms = dict_find(iter, CO_LAST_RUN_TOP)->value->uint16;
    s.last_run_m = dict_find(iter, CO_LAST_RUN_M)->value->uint32;
  }
  s.longest_run_m = dict_find(iter, CO_LONGEST_RUN)->value->uint32;
  s.tallest_run_m = dict_find(iter, CO_TALLEST_RUN)->value->uint32;
  s.on_runs_s = dict_find(iter, CO_ON_RUNS_S)->value->uint32;
  s.on_lifts_s = dict_find(iter, CO_ON_LIFTS_S)->value->uint32;
  t = dict_find(iter, CO_PEAK_ALT);
  s.has_alt = t != NULL;
  if (t) {
    s.peak_alt_m = t->value->int32;
    s.above_base_m = dict_find(iter, CO_ABOVE_BASE)->value->int32;
  }
}

// Seconds per km over [m] meters in [secs]; 0, shown as "--", over too short a way to say.
static int32_t per_km(int32_t secs, int32_t m) {
  return m < 10 ? 0 : secs * 1000 / m;
}

// Clock time [meters] from now at the run's average pace; "--" for negative meters (none).
static void format_eta(char *value, size_t n, int32_t meters) {
  if (meters < 0 || s.dist_m <= 0) {
    snprintf(value, n, "--");
    return;
  }
  time_t eta = time(NULL) + (time_t)((int64_t)meters * s.elapsed_s / s.dist_m);
  strftime(value, n, clock_is_24h_style() ? "%H:%M" : "%l:%M", localtime(&eta));
}

static bool paused(void) {
  return s.started && !s.running;
}

// Seconds since the phone last sent the timer, counted on between its messages, which come every few seconds and at
// each change of phase.
static int32_t timer_since(void) {
  return s.timer_phase != TIMER_NONE && !paused() ? time(NULL) - s.timer_at : 0;
}

static void format_stat(Stat stat, const char **label, char *value, size_t n) {
  switch (stat) {
    case STAT_NONE:
      *label = "";
      value[0] = '\0';
      return;
    case STAT_DIST:
      *label = s_settings.miles ? "DIST MI" : "DIST KM";
      format_distance(value, n, s.dist_m);
      return;
    case STAT_ELAPSED:
      *label = "TIME";
      format_duration(value, n, s.elapsed_s);
      return;
    case STAT_MOVING:
      *label = "MOVING";
      format_duration(value, n, s.moving_s);
      return;
    case STAT_PACE:
      if (s.pace_shown) {
        *label = s_settings.miles ? "PACE /MI" : "PACE /KM";
        format_duration(value, n, s.pace_shown);
      } else {
        *label = s_settings.miles ? "PACE /MI" : "PACE /KM";
        snprintf(value, n, "--");
      }
      return;
    case STAT_AVG_PACE:
      *label = s_settings.miles ? "AVG /MI" : "AVG /KM";
      format_pace(value, n, s.dist_m > 0 ? s.moving_s * 1000 / s.dist_m : 0);
      return;
    case STAT_SPEED:
      *label = s_settings.miles ? "MPH" : "KM/H";
      format_speed(value, n, s.pace_s_km);
      return;
    case STAT_AVG_SPEED:
      *label = s_settings.miles ? "AVG MPH" : "AVG KM/H";
      format_speed(value, n, s.dist_m > 0 ? s.moving_s * 1000 / s.dist_m : 0);
      return;
    case STAT_HR:
      *label = "HR";
      format_int(value, n, s.hr, s.hr > 0);
      return;
    case STAT_AVG_HR:
      *label = "AVG HR";
      format_int(value, n, s.hr_count ? (int)(s.hr_sum / s.hr_count) : 0, s.hr_count > 0);
      return;
    case STAT_MAX_HR:
      *label = "MAX HR";
      format_int(value, n, s.hr_max, s.hr_max > 0);
      return;
    case STAT_HR_ZONE: {
      *label = "ZONE";
      if (s.hr > 0) {
        snprintf(value, n, "Z%d", hr_zone());
      } else {
        snprintf(value, n, "--");
      }
      return;
    }
    case STAT_ELEV:
      *label = s_settings.miles ? "ELEV FT" : "ELEV M";
      format_int(value, n, s_settings.miles ? s.elev_m * 3281 / 1000 : s.elev_m, s.has_elev);
      return;
    case STAT_GAIN:
      *label = s_settings.miles ? "GAIN FT" : "GAIN M";
      format_int(value, n, s_settings.miles ? s.gain_m * 3281 / 1000 : s.gain_m, true);
      return;
    case STAT_LOSS:
      *label = s_settings.miles ? "LOSS FT" : "LOSS M";
      format_int(value, n, s_settings.miles ? s.loss_m * 3281 / 1000 : s.loss_m, true);
      return;
    case STAT_REMAIN:
      *label = s_settings.miles ? "TO GO MI" : "TO GO KM";
      if (s.has_course && s.remain_m >= 0) {
        format_distance(value, n, s.remain_m);
      } else {
        snprintf(value, n, "--");
      }
      return;
    case STAT_ETA:
      *label = "ETA";
      format_eta(value, n, s.has_course ? s.remain_m : -1);
      return;
    case STAT_LAP_TIME:
      *label = "LAP";
      if (s.lap == 0) snprintf(value, n, "--");
      else format_duration(value, n, s.lap_s + (time(NULL) - s.lap_s_at));
      return;
    case STAT_LAP_PACE:
      *label = s_settings.miles ? "LAP /MI" : "LAP /KM";
      format_pace(value, n, per_km(s.moving_s - s.lap_start_moving_s, s.dist_m - s.lap_start_m));
      return;
    case STAT_LAP_SPEED:
      *label = s_settings.miles ? "LAP MPH" : "LAP KM/H";
      format_speed(value, n, per_km(s.moving_s - s.lap_start_moving_s, s.dist_m - s.lap_start_m));
      return;
    case STAT_LAP_DIST:
      *label = s_settings.miles ? "LAP MI" : "LAP KM";
      format_distance(value, n, s.dist_m - s.lap_start_m);
      return;
    case STAT_LAST_LAP_TIME:
      *label = "LAST LAP";
      if (s.last_lap_s <= 0) snprintf(value, n, "--");
      else format_duration(value, n, s.last_lap_s);
      return;
    case STAT_LAST_LAP_PACE:
      *label = s_settings.miles ? "LAST LAP /MI" : "LAST LAP /KM";
      format_pace(value, n, s.last_lap_s <= 0 ? 0 : per_km(s.last_lap_moving_s, s.last_lap_m));
      return;
    case STAT_SPLIT_TIME:
      *label = s_settings.miles ? "THIS MI" : "THIS KM";
      format_duration(value, n, s.moving_s - s.split_start_moving_s);
      return;
    case STAT_SPLIT_PACE:
      *label = s_settings.miles ? "THIS MI /MI" : "THIS KM /KM";
      format_pace(value, n, per_km(s.moving_s - s.split_start_moving_s, s.dist_m % unit_m()));
      return;
    case STAT_LAST_SPLIT_TIME:
      *label = s_settings.miles ? "LAST MI" : "LAST KM";
      if (s.last_split_s <= 0) snprintf(value, n, "--");
      else format_duration(value, n, s.last_split_s);
      return;
    case STAT_LAST_SPLIT_PACE:
      *label = s_settings.miles ? "LAST MI /MI" : "LAST KM /KM";
      format_pace(value, n, s.last_split_s <= 0 ? 0 : per_km(s.last_split_s, unit_m()));
      return;
    case STAT_ZONE_NOW:
      *label = "IN ZONE";
      if (s.has_zones && s.hr > 0) format_duration(value, n, s.zone_now_s);
      else snprintf(value, n, "--");
      return;
    case STAT_ZONE_2_UP:
    case STAT_ZONE_3_UP:
    case STAT_ZONE_4_UP:
    case STAT_ZONE_5: {
      static const char *const LABELS[] = {"Z2+ TIME", "Z3+ TIME", "Z4+ TIME", "Z5 TIME"};
      *label = LABELS[stat - STAT_ZONE_2_UP];
      if (s.has_zones) format_duration(value, n, s.zone_up_s[stat - STAT_ZONE_2_UP]);
      else snprintf(value, n, "--");
      return;
    }
    case STAT_MAX_SPEED:
      *label = s_settings.miles ? "MAX MPH" : "MAX KM/H";
      format_cms(value, n, s.max_speed_cms);
      return;
    case STAT_CLIMB_TO_GO:
      *label = s_settings.miles ? "CLIMB LEFT FT" : "CLIMB LEFT M";
      format_int(value, n, height(s.climb_to_go_m), s.has_course && s.climb_to_go_m >= 0);
      return;
    case STAT_DAYLIGHT: {
      *label = "DAYLIGHT";
      int32_t left = s.sunset - time(NULL);
      if (s.sunset && left > 0) format_duration(value, n, left);
      else snprintf(value, n, "--");
      return;
    }
    case STAT_LAST_RUN_VERT:
      *label = s_settings.miles ? "LAST VERT FT" : "LAST VERT M";
      format_int(value, n, height(s.last_run_drop_m), s.has_last_run);
      return;
    case STAT_LAST_RUN_TIME:
      *label = "LAST RUN";
      if (s.has_last_run) format_duration(value, n, s.last_run_s);
      else snprintf(value, n, "--");
      return;
    case STAT_LAST_RUN_TOP:
      *label = s_settings.miles ? "LAST TOP MPH" : "LAST TOP KM/H";
      if (s.has_last_run) format_cms(value, n, s.last_run_top_cms);
      else snprintf(value, n, "--");
      return;
    case STAT_LAST_RUN_AVG:
      *label = s_settings.miles ? "LAST AVG MPH" : "LAST AVG KM/H";
      if (s.has_last_run && s.last_run_s > 0) format_cms(value, n, s.last_run_m * 100 / s.last_run_s);
      else snprintf(value, n, "--");
      return;
    case STAT_LAST_RUN_DIST:
      *label = s_settings.miles ? "LAST RUN MI" : "LAST RUN KM";
      if (s.has_last_run) format_distance(value, n, s.last_run_m);
      else snprintf(value, n, "--");
      return;
    case STAT_LONGEST_RUN:
      *label = s_settings.miles ? "LONGEST MI" : "LONGEST KM";
      format_distance(value, n, s.longest_run_m);
      return;
    case STAT_TALLEST_RUN:
      *label = s_settings.miles ? "TALLEST FT" : "TALLEST M";
      format_int(value, n, height(s.tallest_run_m), true);
      return;
    case STAT_PEAK_ALT:
      *label = s_settings.miles ? "PEAK FT" : "PEAK M";
      format_int(value, n, height(s.peak_alt_m), s.has_alt);
      return;
    case STAT_AVG_VERT:
      *label = s_settings.miles ? "AVG VERT FT" : "AVG VERT M";
      format_int(value, n, s.ski_runs ? height(s.ski_vert_m / s.ski_runs) : 0, s.ski_runs > 0);
      return;
    case STAT_ON_RUNS:
      *label = "ON RUNS";
      format_duration(value, n, s.on_runs_s);
      return;
    case STAT_ON_LIFTS:
      *label = "ON LIFTS";
      format_duration(value, n, s.on_lifts_s);
      return;
    case STAT_ABOVE_BASE:
      *label = s_settings.miles ? "ABOVE BASE FT" : "ABOVE BASE M";
      format_int(value, n, height(s.above_base_m), s.has_alt);
      return;
    case STAT_ROUND:
      *label = "ROUND";
      // Without a timer, each lap is a round.
      if (s.timer_phase == TIMER_NONE) {
        format_int(value, n, s.lap, s.lap > 0);
      } else if (s.timer_rounds && s.timer_left_s < 0) {
        // Only a countdown has a number of rounds with nothing timing them.
        *label = "ROUNDS LEFT";
        snprintf(value, n, "%ld", (long)(s.timer_rounds - s.timer_round + 1));
      } else if (s.timer_rounds) snprintf(value, n, "%ld/%ld", (long)s.timer_round, (long)s.timer_rounds);
      else snprintf(value, n, "%ld", (long)s.timer_round);
      return;
    case STAT_WORK:
      *label = "WORK";
      if (s.timer_phase == TIMER_NONE) snprintf(value, n, "--");
      else format_duration(value, n, s.timer_work_s + (s.timer_phase == TIMER_WORK ? timer_since() : 0));
      return;
    case STAT_CADENCE:
      *label = "CADENCE";
      format_int(value, n, cadence_spm(), true);
      return;
    case STAT_CLOCK: {
      *label = "CLOCK";
      time_t now = time(NULL);
      strftime(value, n, clock_is_24h_style() ? "%H:%M" : "%l:%M", localtime(&now));
      return;
    }
    case STAT_BATTERY:
      *label = "BATTERY";
      snprintf(value, n, "%d%%", battery_state_service_peek().charge_percent);
      return;
    case STAT_RUNS:
      *label = "RUNS";
      format_int(value, n, s.ski_runs, true);
      return;
    case STAT_VERT:
      *label = s_settings.miles ? "VERT FT" : "VERT M";
      format_int(value, n, s_settings.miles ? s.ski_vert_m * 3281 / 1000 : s.ski_vert_m, true);
      return;
    case STAT_TOP_SPEED:
      *label = s_settings.miles ? "TOP MPH" : "TOP KM/H";
      format_cms(value, n, s.ski_top_cms);
      return;
    case STAT_DOWN_DIST:
      *label = s_settings.miles ? "DOWNHILL MI" : "DOWNHILL KM";
      format_distance(value, n, s.ski_down_m);
      return;
    case STAT_SKI_STATE:
      *label = "NOW";
      snprintf(value, n, "%s", s.ski_state == 1 ? "RUN" : s.ski_state == 2 ? "LIFT" : "--");
      return;
    case STAT_LAP:
      *label = "LAP #";
      if (s.lap == 0) {
        snprintf(value, n, "--");
      } else if (lapped() && s.route_laps > 1) {
        snprintf(value, n, "%ld/%ld", (long)s.lap, (long)s.route_laps);
      } else {
        snprintf(value, n, "%ld", (long)s.lap);
      }
      return;
    case STAT_LAP_REMAIN:
      *label = s_settings.miles ? "LAP TO GO MI" : "LAP TO GO KM";
      if (lapped()) {
        format_distance(value, n, s.lap_remain_m);
      } else {
        snprintf(value, n, "--");
      }
      return;
    case STAT_LAP_ETA:
      *label = "LAP ETA";
      format_eta(value, n, lapped() ? s.lap_remain_m : -1);
      return;
    case STAT_COUNT:
      return;
  }
}

// [label_w] narrows the label alone (from the aligned edge), leaving room for the map's top centre field.
// Pebble can't draw translucent shapes, so the pixels behind text are lightened in the
// frame buffer instead, each channel halfway to white: dark map spots stay readable.
static void lighten(GContext *ctx, GRect r) {
  GBitmap *fb = graphics_capture_frame_buffer(ctx);
  GRect fb_bounds = gbitmap_get_bounds(fb);
  grect_clip(&r, &fb_bounds);
  for (int y = r.origin.y; y < r.origin.y + r.size.h; y++) {
    uint8_t *row = gbitmap_get_data_row_info(fb, y).data;
    for (int x = r.origin.x; x < r.origin.x + r.size.w; x++) {
      GColor c = (GColor){.argb = row[x]};
      c.r = (c.r + 4) / 2;
      c.g = (c.g + 4) / 2;
      c.b = (c.b + 4) / 2;
      row[x] = c.argb;
    }
  }
  graphics_release_frame_buffer(ctx, fb);
}

// Black text on a lightened patch the size of the text.
static void draw_text_lightened(GContext *ctx, const char *text, GFont font, GRect rect, GTextAlignment align) {
  if (!text[0]) return;
  GSize size = graphics_text_layout_get_content_size(text, font, rect, GTextOverflowModeTrailingEllipsis, align);
  int x = align == GTextAlignmentLeft ? rect.origin.x
        : align == GTextAlignmentRight ? rect.origin.x + rect.size.w - size.w
        : rect.origin.x + (rect.size.w - size.w) / 2;
  lighten(ctx, GRect(x - 2, rect.origin.y, size.w + 4, size.h + 2));
  graphics_context_set_text_color(ctx, GColorBlack);
  graphics_draw_text(ctx, text, font, rect, GTextOverflowModeTrailingEllipsis, align, NULL);
}

// A red heart with lobes of radius r, and to its right where the reading comes from: a
// Bluetooth rune for the strap, a watch for the wrist sensor.
static void draw_heart(GContext *ctx, GPoint c, int r) {
  graphics_context_set_fill_color(ctx, GColorRed);
  graphics_fill_circle(ctx, GPoint(c.x - r + 1, c.y - r / 2), r);
  graphics_fill_circle(ctx, GPoint(c.x + r - 1, c.y - r / 2), r);
  GPoint point[] = {{-2 * r + 1, -1}, {2 * r - 1, -1}, {0, 2 * r - 1}};
  GPath path = {.num_points = 3, .points = point, .offset = c};
  gpath_draw_filled(ctx, &path);

  int x = c.x + 3 * r + 2;
  graphics_context_set_fill_color(ctx, GColorBlack);
  graphics_context_set_stroke_color(ctx, GColorBlack);
  if (s_strap_hr) {
    int h = r + 3;
    int a = r / 2 + 2;
    graphics_context_set_stroke_width(ctx, r / 3);
    graphics_draw_line(ctx, GPoint(x, c.y - h), GPoint(x, c.y + h));
    graphics_draw_line(ctx, GPoint(x, c.y - h), GPoint(x + a, c.y - h / 2));
    graphics_draw_line(ctx, GPoint(x + a, c.y - h / 2), GPoint(x - a, c.y + h / 2));
    graphics_draw_line(ctx, GPoint(x, c.y + h), GPoint(x + a, c.y + h / 2));
    graphics_draw_line(ctx, GPoint(x + a, c.y + h / 2), GPoint(x - a, c.y - h / 2));
    graphics_context_set_stroke_width(ctx, 1);
    return;
  }
  // The case with a light face, and a strap stub above and below.
  GRect body = GRect(x - r, c.y - r - 1, 2 * r, 2 * r + 2);
  graphics_fill_rect(ctx, GRect(x - r / 2, body.origin.y - r / 2 - 1, r, body.size.h + r + 2), 0, GCornerNone);
  graphics_fill_rect(ctx, body, r / 3, GCornersAll);
  graphics_context_set_fill_color(ctx, GColorWhite);
  graphics_fill_rect(ctx, grect_inset(body, GEdgeInsets(r / 3)), 0, GCornerNone);
}

static void draw_stat(GContext *ctx, Stat stat, GRect box, GTextAlignment align, int label_w) {
  const char *label = "";
  char value[16];
  format_stat(stat, &label, value, sizeof(value));
  int label_x = align == GTextAlignmentRight ? box.origin.x + box.size.w - label_w : box.origin.x;
  if (stat == STAT_HR) {
    // The heart stands in for the HR label and shows where the reading comes from.
    int x = align == GTextAlignmentLeft ? label_x + 5
          : align == GTextAlignmentRight ? label_x + label_w - 15
          : label_x + label_w / 2 - 5;
    GPoint c = GPoint(x, box.origin.y + 12);
    lighten(ctx, GRect(c.x - 7, c.y - 7, 24, 15));
    draw_heart(ctx, c, 3);
  } else {
    draw_text_lightened(ctx, label, fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD),
                        GRect(label_x, box.origin.y + 4, label_w, 16), align);
  }
  draw_text_lightened(ctx, value, fonts_get_system_font(FONT_KEY_GOTHIC_28_BOLD),
                      GRect(box.origin.x, box.origin.y + 20, box.size.w, 34), align);
}

// During a run the header only shows with the screen dots, or for an alert.

static bool header_shown(void) {
  return !s.started || s_indicator || s.scroll_x || s.scroll_y || s.error[0] || s.off_course;
}

static void draw_header(GContext *ctx, GRect bounds) {
  if (!header_shown()) return;
  bool scrolled = s.scroll_x || s.scroll_y;
  GRect bar = GRect(0, 0, bounds.size.w, HEADER_H);
  bool gps_ok = s.last_fix && time(NULL) - s.last_fix <= GPS_STALE_S;
  const char *state = s.started && !s.running ? "PAUSED" : act()->name;
  if (s.error[0]) {
    graphics_context_set_fill_color(ctx, GColorRed);
    state = s.error;
  } else if (scrolled) {
    graphics_context_set_fill_color(ctx, GColorCobaltBlue);
    state = "MAP SCROLLED";
  } else if (s.off_course) {
    graphics_context_set_fill_color(ctx, GColorOrange);
    state = "OFF ROUTE";
  } else {
    graphics_context_set_fill_color(ctx, s.running ? GColorIslamicGreen : GColorBlack);
  }
  graphics_fill_rect(ctx, bar, 0, GCornerNone);
  graphics_context_set_text_color(ctx, GColorWhite);
  GFont font = fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD);
  graphics_draw_text(ctx, state, font, GRect(4, 0, bounds.size.w - 60, HEADER_H),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
  if (workout()) return;  // no GPS in a workout
  graphics_draw_text(ctx, gps_ok ? "GPS" : "NO GPS", font,
                     GRect(bounds.size.w - 64, 0, 60, HEADER_H),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentRight, NULL);
}

static void draw_box(GContext *ctx, Stat stat, GRect box, GTextAlignment align, int label_w) {
  if (stat == STAT_NONE) return;
  draw_stat(ctx, stat, box, align, label_w);
}

static bool showing_map(void) {
  return has_screens() && screen()->type == SCREEN_MAP;
}

// One dot per screen down the right edge, closer together when there are many; the current one is filled.
static void draw_screen_dots(GContext *ctx, GRect bounds) {
  int count = s_screen_count;
  if (count < 2) return;
  int gap = (bounds.size.h - 16) / (count - 1);
  if (gap > 16) gap = 16;
  int x = bounds.size.w - 8;
  int y = bounds.size.h / 2 - (count - 1) * gap / 2;
  for (int i = 0; i < count; i++) {
    GPoint c = GPoint(x, y);
    graphics_context_set_fill_color(ctx, GColorWhite);
    graphics_fill_circle(ctx, c, 6);
    graphics_context_set_fill_color(ctx, i == s.screen ? GColorBlack : GColorWhite);
    graphics_fill_circle(ctx, c, 4);
    graphics_context_set_stroke_color(ctx, GColorBlack);
    graphics_draw_circle(ctx, c, 4);
    y += gap;
  }
}

static void draw_map(GContext *ctx, GRect bounds) {
  GPoint off = GPoint(s.shift.x + s.drag.x, s.shift.y + s.drag.y);
  if (s_has_image) {
    if (off.x || off.y) {
      graphics_context_set_fill_color(ctx, GColorLightGray);
      graphics_fill_rect(ctx, bounds, 0, GCornerNone);
    }
    graphics_draw_bitmap_in_rect(ctx, s_front, GRect(off.x, off.y, MAP_W, MAP_H));
  } else {
    graphics_context_set_fill_color(ctx, GColorLightGray);
    graphics_fill_rect(ctx, bounds, 0, GCornerNone);
    graphics_context_set_text_color(ctx, GColorBlack);
    graphics_draw_text(ctx, "Waiting for map", fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD),
                       GRect(0, bounds.size.h / 2 - 12, bounds.size.w, 24),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
  }
  if (s.has_marker) {
    // The phone places the marker on the image it's sending, which already includes [shift].
    GPoint m = GPoint(s.marker.x + s.drag.x, s.marker.y + s.drag.y);
    graphics_context_set_fill_color(ctx, GColorRed);
    if (s.marker_dir >= 0) {
      gpath_rotate_to(s_arrow, DEG_TO_TRIGANGLE(s.marker_dir));
      gpath_move_to(s_arrow, m);
      gpath_draw_filled(ctx, s_arrow);
    }
    graphics_fill_circle(ctx, m, 6);
    graphics_context_set_stroke_color(ctx, GColorWhite);
    graphics_context_set_stroke_width(ctx, 2);
    graphics_draw_circle(ctx, m, 6);
    graphics_context_set_stroke_width(ctx, 1);
  }
  int w = bounds.size.w;
  int h = bounds.size.h;
  const uint8_t *slots = screen()->slots;
  if (s_settings.overlay == OVERLAY_BAR) {
    draw_box(ctx, slots[0], GRect(0, h - BOX_H, w / 2, BOX_H), GTextAlignmentCenter, w / 2);
    draw_box(ctx, slots[1], GRect(w / 2, h - BOX_H, w - w / 2, BOX_H), GTextAlignmentCenter, w - w / 2);
  } else if (s_settings.overlay == OVERLAY_CORNERS) {
    int top = header_shown() ? HEADER_H : 0;  // move up into the hidden header's space
    int half = w / 2 - CORNER_MARGIN;
    // The top centre field sits between the top corners' labels, above their values,
    // as a bare value like a status bar clock; the labels give it that room.
    Stat centre = slots[4];
    int label_w = centre == STAT_NONE ? half : w / 2 - CENTRE_W / 2 - CORNER_MARGIN;
    draw_box(ctx, slots[0], GRect(CORNER_MARGIN, top, half, BOX_H), GTextAlignmentLeft, label_w);
    draw_box(ctx, slots[1], GRect(w / 2, top, half, BOX_H), GTextAlignmentRight, label_w);
    draw_box(ctx, slots[2], GRect(CORNER_MARGIN, h - BOX_H, half, BOX_H), GTextAlignmentLeft, half);
    draw_box(ctx, slots[3], GRect(w / 2, h - BOX_H, half, BOX_H), GTextAlignmentRight, half);
    if (centre != STAT_NONE) {
      const char *label = "";
      char value[16];
      format_stat(centre, &label, value, sizeof(value));
      draw_text_lightened(ctx, value, fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD),
                          GRect(w / 2 - CENTRE_W / 2, top, CENTRE_W, 22), GTextAlignmentCenter);
    }
  }
  if (s_lock_timer) {
    // A padlock at the bottom centre, between the bottom fields; open, its shackle is
    // raised and swung right so one leg hangs free of the body.
    int x = w / 2 - 6;
    int y = h - 20;
    lighten(ctx, GRect(x - 3, y - 8, 24, 27));
    graphics_context_set_stroke_color(ctx, GColorBlack);
    graphics_context_set_stroke_width(ctx, 2);
    // The shackle is an arch: a half circle on two legs, the right one short and free when open.
    int sx = s.touch_locked ? x + 2 : x + 8;
    int top = s.touch_locked ? y : y - 5;
    graphics_draw_arc(ctx, GRect(sx, top, 9, 9), GOvalScaleModeFitCircle, DEG_TO_TRIGANGLE(-90), DEG_TO_TRIGANGLE(90));
    graphics_draw_line(ctx, GPoint(sx, top + 4), GPoint(sx, y + 7));
    graphics_draw_line(ctx, GPoint(sx + 8, top + 4), GPoint(sx + 8, s.touch_locked ? y + 7 : y + 1));
    graphics_context_set_fill_color(ctx, GColorBlack);
    graphics_fill_rect(ctx, GRect(x, y + 6, 12, 10), 1, GCornersAll);
    graphics_context_set_stroke_width(ctx, 1);
  }
  draw_header(ctx, bounds);
  if (s_indicator) draw_screen_dots(ctx, bounds);
}

static void draw_stats_page(GContext *ctx, GRect bounds, const uint8_t *slots) {
  graphics_context_set_fill_color(ctx, GColorWhite);
  graphics_fill_rect(ctx, bounds, 0, GCornerNone);
  draw_header(ctx, bounds);
  int rows = STAT_SLOTS / 2;
  int w = bounds.size.w / 2;
  int h = (bounds.size.h - HEADER_H) / rows;
  graphics_context_set_stroke_color(ctx, GColorLightGray);
  for (int i = 0; i < STAT_SLOTS; i++) {
    GRect box = GRect(i % 2 * w, HEADER_H + i / 2 * h, w, h);
    draw_stat(ctx, slots[i], box, GTextAlignmentCenter, box.size.w);
  }
  for (int r = 1; r < rows; r++) {
    graphics_draw_line(ctx, GPoint(0, HEADER_H + r * h), GPoint(bounds.size.w, HEADER_H + r * h));
  }
  graphics_draw_line(ctx, GPoint(w, HEADER_H), GPoint(w, bounds.size.h));
}

// Heart rate on a zone arc with the time inside it, between optional rows of two stats ([slots] 0-1 above, 2-3 below);
// the arc and what's inside it shrink to the space the rows leave.
static void draw_hr(GContext *ctx, GRect bounds, const uint8_t *slots) {
  static const GColor8 ZONE_COLORS[] = {
    {GColorVividCeruleanARGB8}, {GColorIslamicGreenARGB8}, {GColorChromeYellowARGB8},
    {GColorOrangeARGB8}, {GColorRedARGB8},
  };
  const int ROW_H = 46;
  int w = bounds.size.w;
  graphics_context_set_fill_color(ctx, GColorWhite);
  graphics_fill_rect(ctx, bounds, 0, GCornerNone);
  if (header_shown()) {
    draw_header(ctx, bounds);
  } else {
    char clock[8];
    time_t now = time(NULL);
    strftime(clock, sizeof(clock), clock_is_24h_style() ? "%H:%M" : "%l:%M", localtime(&now));
    graphics_context_set_text_color(ctx, GColorBlack);
    graphics_draw_text(ctx, clock, fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD), GRect(0, 0, w, HEADER_H),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
    if (s.running) {
      graphics_context_set_fill_color(ctx, GColorRed);
      graphics_fill_circle(ctx, GPoint(w / 2 - 34, HEADER_H / 2 + 1), 4);
    }
  }
  bool top_row = slots[0] != STAT_NONE || slots[1] != STAT_NONE;
  bool bottom_row = slots[2] != STAT_NONE || slots[3] != STAT_NONE;
  int top = HEADER_H + (top_row ? ROW_H : 0);
  int bottom = bounds.size.h - (bottom_row ? ROW_H : 0);
  graphics_context_set_stroke_color(ctx, GColorLightGray);
  for (int row = 0; row < 2; row++) {
    if (!(row ? bottom_row : top_row)) continue;
    int y = row ? bottom : HEADER_H;
    graphics_draw_line(ctx, GPoint(w / 2, y + 4), GPoint(w / 2, y + ROW_H - 4));
    for (int i = 0; i < 2; i++) {
      const char *label;
      char value[16];
      format_stat(slots[row * 2 + i], &label, value, sizeof(value));
      graphics_context_set_text_color(ctx, GColorRed);
      graphics_draw_text(ctx, label, fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD), GRect(i * w / 2, y, w / 2, 16),
                         GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
      graphics_context_set_text_color(ctx, GColorBlack);
      graphics_draw_text(ctx, value, fonts_get_system_font(FONT_KEY_GOTHIC_28_BOLD), GRect(i * w / 2, y + 12, w / 2, 34),
                         GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
    }
  }

  // Full size in a height of FULL, the space the bottom row alone leaves; centred in more, and smaller with smaller
  // fonts in less.
  const int FULL = 158;
  int h = bottom - top < FULL ? bottom - top : FULL;
  bool small = h < FULL;
  int radius = 80 * h / FULL;
  GPoint c = GPoint(w / 2, top + (bottom - top - h) / 2 + 8 * h / FULL + radius);
  // The arc spans zone 1's start to max HR over 270 degrees, open at the bottom; an equal part per zone.
  GRect ring = GRect(c.x - radius, c.y - radius, radius * 2, radius * 2);
  int32_t start = DEG_TO_TRIGANGLE(-135);
  int32_t span = DEG_TO_TRIGANGLE(270) / 5;
  graphics_context_set_stroke_width(ctx, small ? 6 : 8);
  for (int z = 0; z < 5; z++) {
    graphics_context_set_stroke_color(ctx, ZONE_COLORS[z]);
    graphics_draw_arc(ctx, ring, GOvalScaleModeFitCircle, start + z * span + DEG_TO_TRIGANGLE(2),
                      start + (z + 1) * span - DEG_TO_TRIGANGLE(2));
  }
  graphics_context_set_stroke_width(ctx, 1);
  bool has_hr = s.hr > 0;
  int zone = hr_zone();
  int dot_r = small ? 6 : 8;
  if (has_hr) {
    // Placed within its zone's part of the arc by how far through the zone the heart rate is.
    int lo = s_settings.zones[zone - 1];
    int hi = zone < 5 ? s_settings.zones[zone] : s_settings.max_hr;
    int hr = s.hr < lo ? lo : s.hr > hi ? hi : s.hr;
    int32_t angle = start + (zone - 1) * span + (hi > lo ? span * (hr - lo) / (hi - lo) : 0);
    GPoint dot = GPoint(c.x + sin_lookup(angle) * radius / TRIG_MAX_RATIO,
                        c.y - cos_lookup(angle) * radius / TRIG_MAX_RATIO);
    graphics_context_set_fill_color(ctx, GColorWhite);
    graphics_fill_circle(ctx, dot, dot_r);
    graphics_context_set_stroke_color(ctx, GColorBlack);
    graphics_context_set_stroke_width(ctx, 2);
    graphics_draw_circle(ctx, dot, dot_r);
    graphics_context_set_stroke_width(ctx, 1);
  }

  // Placed from the centre in parts of the radius, as when full size.
  char text[16];
  if (has_hr) {
    snprintf(text, sizeof(text), "ZONE %d", zone);
    graphics_context_set_text_color(ctx, ZONE_COLORS[zone - 1]);
    graphics_draw_text(ctx, text, fonts_get_system_font(small ? FONT_KEY_GOTHIC_14_BOLD : FONT_KEY_GOTHIC_18_BOLD),
                       GRect(0, c.y - radius * 56 / 80, w, 22), GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
  }
  draw_heart(ctx, GPoint(c.x - radius * 58 / 80, c.y - radius * 12 / 80), small ? 4 : 6);
  graphics_context_set_text_color(ctx, GColorBlack);
  format_int(text, sizeof(text), s.hr, has_hr);
  const char *hr_font = !has_hr ? FONT_KEY_GOTHIC_28_BOLD : small ? FONT_KEY_LECO_32_BOLD_NUMBERS : FONT_KEY_LECO_42_NUMBERS;
  graphics_draw_text(ctx, text, fonts_get_system_font(hr_font),
                     GRect(c.x - 32, c.y - radius * (has_hr ? 36 : 28) / 80, 76, 48),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
  // A timer's phase and the time left in it (or into the round, when nothing ends it) take the time's place.
  bool timer = s.timer_phase != TIMER_NONE;
  int32_t since = timer_since();
  static const char *const PHASES[] = {"WORK", "REST", "DONE"};
  if (timer) graphics_context_set_text_color(ctx, s.timer_phase == TIMER_REST ? GColorBlue : GColorIslamicGreen);
  graphics_draw_text(ctx, timer ? PHASES[s.timer_phase] : "HEART RATE", fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD),
                     GRect(0, c.y + radius * 12 / 80, w, 16), GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
  graphics_context_set_text_color(ctx, GColorBlack);
  int32_t shown = !timer ? s.elapsed_s
                : s.timer_phase == TIMER_DONE ? s.timer_work_s
                : s.timer_left_s >= 0 ? (s.timer_left_s > since ? s.timer_left_s - since : 0)
                : s.timer_round_s + since;
  format_duration(text, sizeof(text), shown);
  graphics_draw_text(ctx, text, fonts_get_system_font(small ? FONT_KEY_GOTHIC_24_BOLD : FONT_KEY_GOTHIC_28_BOLD),
                     GRect(0, c.y + radius * 26 / 80, w, 34), GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
}

// Room is left below the text for a QR code to the repo.
// An activity before the phone has sent screens it can show.
static void draw_waiting(GContext *ctx, GRect bounds) {
  graphics_context_set_text_color(ctx, GColorBlack);
  graphics_draw_text(ctx, s.error[0] ? s.error : "Waiting for phone", fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD),
                     GRect(10, bounds.size.h / 2 - 16, bounds.size.w - 20, 32),
                     GTextOverflowModeWordWrap, GTextAlignmentCenter, NULL);
}

static void draw_phone_notice(GContext *ctx, GRect bounds, const char *title, const char *text) {
  GRect box = GRect(10, HEADER_H + 10, bounds.size.w - 20, bounds.size.h - HEADER_H - 20);
  graphics_context_set_fill_color(ctx, GColorWhite);
  graphics_fill_rect(ctx, box, 6, GCornersAll);
  graphics_context_set_stroke_color(ctx, GColorBlack);
  graphics_draw_round_rect(ctx, box, 6);
  graphics_context_set_text_color(ctx, GColorBlack);
  graphics_draw_text(ctx, title, fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD),
                     GRect(box.origin.x + 6, box.origin.y + 8, box.size.w - 12, 30),
                     GTextOverflowModeWordWrap, GTextAlignmentCenter, NULL);
  graphics_draw_text(ctx, text, fonts_get_system_font(FONT_KEY_GOTHIC_18),
                     GRect(box.origin.x + 6, box.origin.y + 40, box.size.w - 12, 44),
                     GTextOverflowModeWordWrap, GTextAlignmentCenter, NULL);
}

static void draw_install_notice(GContext *ctx, GRect bounds) {
  if (s_companion_missing) draw_phone_notice(ctx, bounds, "Phone app needed", "Install Get After It on your phone.");
  else if (s_update) draw_phone_notice(ctx, bounds, "Update needed", s_update);
}

// A moment after a bookmark or lap during a run: whether it went to the phone.
static void draw_note(GContext *ctx, GRect bounds) {
  GRect box = GRect(20, bounds.size.h / 2 - 18, bounds.size.w - 40, 36);
  graphics_context_set_fill_color(ctx, GColorBlack);
  graphics_fill_rect(ctx, box, 6, GCornersAll);
  graphics_context_set_text_color(ctx, GColorWhite);
  graphics_draw_text(ctx, s_note, fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD),
                     GRect(box.origin.x, box.origin.y + 6, box.size.w, 24),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
}

// Shown beside the Select button until the run starts: hold starts.
static void draw_start_hint(GContext *ctx, GRect bounds) {
  GRect tab = GRect(bounds.size.w - 70, bounds.size.h / 2 - 16, 70, 32);
  graphics_context_set_fill_color(ctx, GColorBlack);
  graphics_fill_rect(ctx, tab, 6, GCornersLeft);
  graphics_context_set_text_color(ctx, GColorWhite);
  graphics_draw_text(ctx, "HOLD", fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD),
                     GRect(tab.origin.x + 6, tab.origin.y + 4, 44, 22),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
  graphics_context_set_fill_color(ctx, GColorWhite);
  gpath_move_to(s_play, GPoint(bounds.size.w - 14, bounds.size.h / 2));
  gpath_draw_filled(ctx, s_play);
}

// What [button] does while paused, for beside it: its press, else its hold or double press. Writes the label to
// [out] and returns the action, ACT_NONE for none.
static Action paused_label(ButtonId button, char *out, size_t n) {
  static const char *const LABELS[ACT_COUNT] = {
    "", "Bookmark", "Lap", "Pause", "Resume", "Stop & save", "Next screen", "Previous screen", "Zoom in", "Zoom out",
    "Recentre", "", "Touch lock", "Backlight",
  };
  static const char *const PREFIXES[GESTURES] = {"", "Hold: ", "Double: "};
  for (int g = 0; g < GESTURES; g++) {
    Action a = action_of(button, g);
    if (a == ACT_NONE || (a == ACT_FLIP && !has_map())) continue;
    const char *label = a != ACT_FLIP ? LABELS[a] : s_settings.forwards_up ? "Map: forwards up" : "Map: north up";
    snprintf(out, n, "%s%s", PREFIXES[g], label);
    return a;
  }
  out[0] = '\0';
  return ACT_NONE;
}

// Full-screen while paused; what Up, Select and Down do sits beside each, with the title above and time below.
static void draw_paused(GContext *ctx, GRect bounds) {
  int w = bounds.size.w - ACTION_BAR_W;
  graphics_context_set_fill_color(ctx, GColorWhite);
  graphics_fill_rect(ctx, bounds, 0, GCornerNone);
  graphics_context_set_fill_color(ctx, GColorBlack);
  graphics_fill_rect(ctx, GRect(w, 0, ACTION_BAR_W, bounds.size.h), 0, GCornerNone);
  graphics_context_set_text_color(ctx, GColorBlack);
  graphics_draw_text(ctx, "Paused", fonts_get_system_font(FONT_KEY_GOTHIC_28_BOLD), GRect(0, 0, w, 34),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
  const ButtonId rows[] = {BUTTON_ID_UP, BUTTON_ID_SELECT, BUTTON_ID_DOWN};
  for (int i = 0; i < 3; i++) {
    int y = bounds.size.h * (i + 1) / 4;
    char label[32];
    Action a = paused_label(rows[i], label, sizeof(label));
    if (a == ACT_NONE) continue;
    graphics_context_set_fill_color(ctx, GColorWhite);
    if (a == ACT_STOP) {
      graphics_fill_rect(ctx, GRect(w + 8, y - 7, 14, 14), 0, GCornerNone);
    } else if (a == ACT_RESUME) {
      gpath_move_to(s_play, GPoint(w + ACTION_BAR_W / 2, y));
      gpath_draw_filled(ctx, s_play);
    } else {
      graphics_fill_circle(ctx, GPoint(w + ACTION_BAR_W / 2, y), 5);
    }
    graphics_draw_text(ctx, label, fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD), GRect(0, y - 12, w - 6, 22),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentRight, NULL);
  }
  char elapsed[12];
  format_duration(elapsed, sizeof(elapsed), s.elapsed_s);
  graphics_draw_text(ctx, elapsed, fonts_get_system_font(FONT_KEY_GOTHIC_24), GRect(0, bounds.size.h - 34, w, 28),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
}

// Stopping while the phone can't hear: Up resumes, Down stops the watch alone.
static void draw_confirm_stop(GContext *ctx, GRect bounds) {
  int w = bounds.size.w - ACTION_BAR_W;
  int up_y = bounds.size.h / 4;
  int down_y = bounds.size.h * 3 / 4;
  graphics_context_set_fill_color(ctx, GColorWhite);
  graphics_fill_rect(ctx, bounds, 0, GCornerNone);
  graphics_context_set_fill_color(ctx, GColorBlack);
  graphics_fill_rect(ctx, GRect(w, 0, ACTION_BAR_W, bounds.size.h), 0, GCornerNone);
  graphics_context_set_fill_color(ctx, GColorWhite);
  gpath_move_to(s_play, GPoint(w + ACTION_BAR_W / 2, up_y));
  gpath_draw_filled(ctx, s_play);
  graphics_fill_rect(ctx, GRect(w + 8, down_y - 7, 14, 14), 0, GCornerNone);
  graphics_context_set_text_color(ctx, GColorBlack);
  GFont label = fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD);
  // From the paused screen, Up goes back to it, still paused.
  graphics_draw_text(ctx, paused() ? "Back" : "Resume", label, GRect(0, up_y - 12, w - 6, 22),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentRight, NULL);
  graphics_draw_text(ctx, "Phone unreachable", fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD),
                     GRect(6, up_y + 14, w - 12, 30), GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
  graphics_draw_text(ctx, "The watch stops now. The phone keeps recording, and stops at this time when they reconnect.",
                     fonts_get_system_font(FONT_KEY_GOTHIC_18), GRect(6, up_y + 44, w - 12, down_y - up_y - 56),
                     GTextOverflowModeWordWrap, GTextAlignmentLeft, NULL);
  graphics_draw_text(ctx, "Stop", label, GRect(0, down_y - 12, w - 6, 22),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentRight, NULL);
}

// Shown over any run screen for a moment when a change is refused.
static void draw_notice(GContext *ctx, GRect bounds) {
  graphics_context_set_fill_color(ctx, GColorRed);
  graphics_fill_rect(ctx, GRect(0, 0, bounds.size.w, HEADER_H), 0, GCornerNone);
  graphics_context_set_text_color(ctx, GColorWhite);
  graphics_draw_text(ctx, s_notice, fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD),
                     GRect(4, 0, bounds.size.w - 8, HEADER_H), GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
}

static const Stat RUN_SUMMARY[] = {
  STAT_DIST, STAT_ELAPSED, STAT_MOVING, STAT_AVG_PACE, STAT_AVG_HR, STAT_MAX_HR, STAT_GAIN, STAT_LOSS,
};
static const Stat WORKOUT_SUMMARY[] = {STAT_ELAPSED, STAT_AVG_HR, STAT_MAX_HR};
static const Stat SKI_SUMMARY[] = {
  STAT_RUNS, STAT_VERT, STAT_DOWN_DIST, STAT_TOP_SPEED, STAT_ELAPSED, STAT_AVG_HR, STAT_MAX_HR,
};

static const Stat *summary_stats(int *count) {
  if (workout()) {
    *count = ARRAY_LENGTH(WORKOUT_SUMMARY);
    return WORKOUT_SUMMARY;
  }
  if (act()->kind == KIND_SKI) {
    *count = ARRAY_LENGTH(SKI_SUMMARY);
    return SKI_SUMMARY;
  }
  *count = ARRAY_LENGTH(RUN_SUMMARY);
  return RUN_SUMMARY;
}

static int summary_visible_rows(void) {
  return (layer_get_bounds(s_layer).size.h - HEADER_H) / SUMMARY_ROW_H;
}

static void draw_summary(GContext *ctx, GRect bounds) {
  graphics_context_set_fill_color(ctx, GColorWhite);
  graphics_fill_rect(ctx, bounds, 0, GCornerNone);
  graphics_context_set_fill_color(ctx, GColorBlack);
  graphics_fill_rect(ctx, GRect(0, 0, bounds.size.w, HEADER_H), 0, GCornerNone);
  graphics_context_set_text_color(ctx, GColorWhite);
  int count;
  const Stat *stats = summary_stats(&count);
  char title[32];
  snprintf(title, sizeof(title), "%s SUMMARY", act()->name);
  if (s.error[0]) {
    graphics_context_set_fill_color(ctx, GColorRed);
    graphics_fill_rect(ctx, GRect(0, 0, bounds.size.w, HEADER_H), 0, GCornerNone);
  }
  graphics_draw_text(ctx, s.error[0] ? s.error : title, fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD),
                     GRect(4, 0, bounds.size.w - 8, HEADER_H),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
  graphics_context_set_text_color(ctx, GColorBlack);
  graphics_context_set_stroke_color(ctx, GColorLightGray);
  int rows = summary_visible_rows();
  for (int r = 0; r < rows && s.summary_top + r < count; r++) {
    const char *label = "";
    char value[16];
    format_stat(stats[s.summary_top + r], &label, value, sizeof(value));
    int y = HEADER_H + r * SUMMARY_ROW_H;
    graphics_draw_text(ctx, label, fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD),
                       GRect(6, y + 8, bounds.size.w / 2, 22),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
    graphics_draw_text(ctx, value, fonts_get_system_font(FONT_KEY_GOTHIC_28_BOLD),
                       GRect(bounds.size.w / 2, y, bounds.size.w / 2 - 6, 34),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentRight, NULL);
    graphics_draw_line(ctx, GPoint(0, y + SUMMARY_ROW_H - 1), GPoint(bounds.size.w, y + SUMMARY_ROW_H - 1));
  }
}

static uint64_t now_ms(void) {
  time_t secs;
  uint16_t ms;
  time_ms(&secs, &ms);
  return (uint64_t)secs * 1000 + ms;
}

// Fills beside the held button; full means the hold has done its thing.
static void draw_hold_ring(GContext *ctx, GRect bounds) {
  int y = s_hold_button == BUTTON_ID_UP ? bounds.size.h / 4
        : s_hold_button == BUTTON_ID_DOWN ? bounds.size.h * 3 / 4
        : bounds.size.h / 2;
  GPoint c = GPoint(bounds.size.w - 18, y);
  uint64_t held = now_ms() - s_hold_start_ms;
  int32_t angle = held >= s_hold_ms ? TRIG_MAX_ANGLE : (int32_t)(TRIG_MAX_ANGLE * held / s_hold_ms);
  graphics_context_set_fill_color(ctx, GColorWhite);
  graphics_fill_circle(ctx, c, 14);
  GRect ring = GRect(c.x - 10, c.y - 10, 21, 21);
  graphics_context_set_stroke_width(ctx, 4);
  graphics_context_set_stroke_color(ctx, GColorLightGray);
  graphics_draw_arc(ctx, ring, GOvalScaleModeFitCircle, 0, TRIG_MAX_ANGLE);
  graphics_context_set_stroke_color(ctx, GColorBlack);
  graphics_draw_arc(ctx, ring, GOvalScaleModeFitCircle, 0, angle);
  graphics_context_set_stroke_width(ctx, 1);
}

// The first screen: the activities the phone puts on the watch, one per row.
static void draw_picker(GContext *ctx, GRect bounds) {
  graphics_context_set_fill_color(ctx, GColorWhite);
  graphics_fill_rect(ctx, bounds, 0, GCornerNone);
  graphics_context_set_fill_color(ctx, GColorBlack);
  graphics_fill_rect(ctx, GRect(0, 0, bounds.size.w, HEADER_H), 0, GCornerNone);
  graphics_context_set_text_color(ctx, GColorWhite);
  graphics_draw_text(ctx, "CHOOSE ACTIVITY", fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD),
                     GRect(4, 0, bounds.size.w - 8, HEADER_H),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
  // Rows no taller than a sixth of the screen, so a short list doesn't sprawl.
  int rows = 0;
  for (int m = 0; m < s_settings.act_count; m++) rows += listed(m);
  int row_h = (bounds.size.h - HEADER_H) / (rows > 6 ? rows : 6);
  int y = HEADER_H;
  for (int m = 0; m < s_settings.act_count; m++) {
    if (!listed(m)) continue;
    bool picked = m == s.pick;
    if (picked) {
      graphics_context_set_fill_color(ctx, GColorIslamicGreen);
      graphics_fill_rect(ctx, GRect(0, y, bounds.size.w, row_h), 0, GCornerNone);
    }
    graphics_context_set_text_color(ctx, picked ? GColorWhite : GColorBlack);
    graphics_draw_text(ctx, s_acts[m].name, fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD),
                       GRect(10, y + (row_h - 30) / 2, bounds.size.w - 20, 30),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
    y += row_h;
  }
}

static void layer_update(Layer *layer, GContext *ctx) {
  GRect bounds = layer_get_bounds(layer);
  if (s.picking) {
    draw_picker(ctx, bounds);
    draw_install_notice(ctx, bounds);
    return;
  }
  if (s.summary) {
    draw_summary(ctx, bounds);
    return;
  }
  if (s.confirm_stop) {
    draw_confirm_stop(ctx, bounds);
    return;
  }
  if (paused()) {
    draw_paused(ctx, bounds);
    if (s_note_timer) draw_note(ctx, bounds);
    if (s_notice_timer) draw_notice(ctx, bounds);
    if (s_hold_button != NUM_BUTTONS && now_ms() - s_hold_start_ms >= HOLD_SHOW_MS) draw_hold_ring(ctx, bounds);
    return;
  }
  if (!has_screens()) {
    draw_waiting(ctx, bounds);
  } else if (showing_map()) {
    draw_map(ctx, bounds);
  } else {
    if (screen()->type == SCREEN_HR) draw_hr(ctx, bounds, screen()->slots);
    else draw_stats_page(ctx, bounds, screen()->slots);
    if (s_indicator) draw_screen_dots(ctx, bounds);
  }
  if (s_note_timer) draw_note(ctx, bounds);
  if (!s.started) draw_start_hint(ctx, bounds);
  if (s_notice_timer) draw_notice(ctx, bounds);
  draw_install_notice(ctx, bounds);
  if (s_hold_button != NUM_BUTTONS && now_ms() - s_hold_start_ms >= HOLD_SHOW_MS) draw_hold_ring(ctx, bounds);
}

static void send_state(uint32_t cmd);
static void rebind(void);

// When the phone was last heard from, counting the app's launch and the run's start as heard, since a phone
// that hasn't spoken since either hasn't had the chance.
static time_t last_heard(void) {
  time_t at = s_companion_at > s_launched_at ? s_companion_at : s_launched_at;
  return at > s.workout_start ? at : s.workout_start;
}

// The run in progress's heart rate samples (see WORKOUT_SAMPLE_S), kept in case the phone misses some.
static uint8_t *s_samples;
static int s_sample_count;
static int s_sample_cap;

// Runs the phone missed some of, each a uint16 length then [start uint32][name NUL][samples], oldest first.
static uint8_t *s_queue;
static int s_queue_len;
static int s_upload_offset = -1;  // how much of the oldest has gone, while sending it; -1 when not
static bool s_upload_sending;     // a message of an upload is out, so a new upload waits for it
static int s_pending_state = -1;  // a state message (its cmd) the busy outbox couldn't take; -1 for none

static bool add_sample(uint8_t v) {
  if (s_sample_count == s_sample_cap) {
    int cap = s_sample_cap ? s_sample_cap * 2 : 256;
    uint8_t *grown = realloc(s_samples, cap);
    if (!grown) return false;
    s_samples = grown;
    s_sample_cap = cap;
  }
  s_samples[s_sample_count++] = v;
  return true;
}

// Brings the samples up to now: this one for the current moment, and for any moment missed, 0 (or
// paused, if it was) since neither the app nor the worker sampled it.
static void take_sample(void) {
  int due = (time(NULL) - s.workout_start) / WORKOUT_SAMPLE_S + 1;
  uint8_t now = !s.running ? SAMPLE_PAUSED : s.hr > 0 && s.hr < SAMPLE_PAUSED ? s.hr : 0;
  while (s_sample_count < due) {
    if (!add_sample(s_sample_count == due - 1 || !s.running ? now : 0)) {
      strncpy(s.error, "Out of memory for the workout", sizeof(s.error) - 1);
      return;
    }
  }
}

static void forget_samples(void) {
  free(s_samples);
  s_samples = NULL;
  s_sample_count = 0;
  s_sample_cap = 0;
  delete_pieces(SAMPLES_KEY);
}

static int queued_count(void) {
  int n = 0;
  for (int i = 0; i < s_queue_len; i += 2 + (s_queue[i] | s_queue[i + 1] << 8)) n++;
  return n;
}

// The workout so far as the phone reads it, while sending it during the workout.
static uint8_t *s_live;
static int s_live_len;

static int record_len(void) {
  return 4 + strlen(act()->name) + 1 + s_sample_count;
}

// Writes the workout so far, record_len() bytes, at [p].
static void write_record(uint8_t *p) {
  int name_len = strlen(act()->name) + 1;
  uint32_t start = s.workout_start;
  memcpy(p, &start, 4);  // little-endian, as the phone reads it
  memcpy(p + 4, act()->name, name_len);
  memcpy(p + 4 + name_len, s_samples, s_sample_count);
}

// Adds the stopped workout to the queue to send, and keeps the queue; false if it doesn't fit.
static bool queue_workout(void) {
  int record = record_len();
  uint8_t *grown = realloc(s_queue, s_queue_len + 2 + record);
  if (!grown) return false;
  s_queue = grown;
  uint8_t *p = s_queue + s_queue_len;
  p[0] = record & 0xFF;
  p[1] = record >> 8;
  write_record(p + 2);
  if (write_pieces(QUEUE_KEY, s_queue, s_queue_len + 2 + record)) {
    s_queue_len += 2 + record;
    return true;
  }
  // The earlier runs still to send are kept, if they fit as they did.
  if (s_queue_len) write_pieces(QUEUE_KEY, s_queue, s_queue_len);
  return false;
}

// What's being sent: the run in progress, or the oldest queued one.
static const uint8_t *upload_data(int *len) {
  if (s_live) {
    *len = s_live_len;
    return s_live;
  }
  *len = s_queue[0] | s_queue[1] << 8;
  return s_queue + 2;
}

// Stops sending the run in progress; unless it was saved, the phone still lacks what it missed.
static void end_live(bool saved) {
  free(s_live);
  s_live = NULL;
  if (!saved) s.phone_missed = true;
}

// Every message carries the protocol, so a phone that restarted mid-run still knows the watch's.
static AppMessageResult outbox_begin(DictionaryIterator **out) {
  AppMessageResult result = app_message_outbox_begin(out);
  if (result == APP_MSG_OK) dict_write_uint16(*out, PROTOCOL_KEY, PROTOCOL_MAJOR << 8 | PROTOCOL_MINOR);
  return result;
}

// Sends the next piece of the oldest queued workout, or its end; the phone's ack of one sends the next.
static void send_upload(void) {
  if (s_upload_offset < 0) return;
  int record;
  const uint8_t *data = upload_data(&record);
  DictionaryIterator *out;
  if (outbox_begin(&out) != APP_MSG_OK) return;  // busy; outbox_sent of that one calls again
  if (s_upload_offset < record) {
    int n = record - s_upload_offset;
    if (n > WORKOUT_PIECE) n = WORKOUT_PIECE;
    uint8_t piece[2 + WORKOUT_PIECE];
    piece[0] = s_upload_offset & 0xFF;
    piece[1] = s_upload_offset >> 8;
    memcpy(piece + 2, data + s_upload_offset, n);
    dict_write_data(out, WORKOUT_KEY, piece, 2 + n);
  } else {
    dict_write_uint32(out, WORKOUT_END_KEY, record);
    if (!s_live) dict_write_uint8(out, STOPPED_KEY, 1);
  }
  s_upload_sending = app_message_outbox_send() == APP_MSG_OK;
}

// The outbox is free: a state message it was too busy for goes before the upload's next piece.
static void send_next(void) {
  if (s_pending_state >= 0) {
    uint32_t cmd = s_pending_state;
    s_pending_state = -1;
    send_state(cmd);
  } else {
    send_upload();
  }
}

// Once the phone is back, sends what it missed: the run in progress so far, or the queue once
// nothing is recorded.
static void start_upload(void) {
  if (s_upload_offset >= 0 || s_upload_sending) return;
  if (s.started) {
    if (!s.phone_missed) return;
    s_live_len = record_len();
    s_live = malloc(s_live_len);
    if (!s_live) return;  // tried again with the phone's next message
    write_record(s_live);
    // Cleared now so a miss while this is sent is sent again after it.
    s.phone_missed = false;
  } else if (!s_queue_len) {
    return;
  }
  s_upload_offset = 0;
  send_upload();
}

static void outbox_sent(DictionaryIterator *iter, void *context) {
  bool upload = dict_find(iter, WORKOUT_KEY) || dict_find(iter, WORKOUT_END_KEY);
  if (upload) s_upload_sending = false;
  // An upload given up since (offset -1) ignores the ack of its last message.
  if (upload && s_upload_offset >= 0) {
    Tuple *t;
    if ((t = dict_find(iter, WORKOUT_KEY))) {
      s_upload_offset += t->length - 2;
    } else if (dict_find(iter, WORKOUT_END_KEY) && s_live) {
      end_live(true);
      s_upload_offset = -1;
    } else if (dict_find(iter, WORKOUT_END_KEY)) {
      // Saved on the phone: let it go.
      int record = s_queue[0] | s_queue[1] << 8;
      s_queue_len -= 2 + record;
      memmove(s_queue, s_queue + 2 + record, s_queue_len);
      if (s_queue_len) write_pieces(QUEUE_KEY, s_queue, s_queue_len);
      else delete_pieces(QUEUE_KEY);
      // The phone has stopped the run it went on recording.
      if (s.phone_recording) {
        s.phone_recording = false;
        s.error[0] = 0;
        layer_mark_dirty(s_layer);
      }
      s_upload_offset = s_queue_len ? 0 : -1;
    }
  }
  send_next();
}

static void outbox_failed(DictionaryIterator *iter, AppMessageResult reason, void *context) {
  // Sent again from the start once the phone is heard from.
  if (dict_find(iter, WORKOUT_KEY) || dict_find(iter, WORKOUT_END_KEY)) {
    s_upload_sending = false;
    if (s_live) end_live(false);
    s_upload_offset = -1;
  }
  send_next();
}

static void send_watch_hr(void) {
  DictionaryIterator *out;
  if (outbox_begin(&out) != APP_MSG_OK) return;  // busy with another message; the next one carries on
  dict_write_uint16(out, WATCH_HR_KEY, s.hr);
  app_message_outbox_send();
}

static void tick_handler(struct tm *tick_time, TimeUnits units_changed) {
  time_t quiet = time(NULL) - s_companion_at;
  if (quiet >= COMPANION_PING_S && quiet % COMPANION_PING_S == 0) send_state(0);
  s.steps[s.steps_i] = (int)health_service_sum_today(HealthMetricStepCount);
  s.steps_i = (s.steps_i + 1) % CADENCE_WINDOW_S;
  // A recent chest-strap reading wins over the wrist sensor, which then drops
  // back to its normal background rate to save battery.
  bool strap = time(NULL) - s.strap_hr_at <= STRAP_HR_FRESH_S;
  if (strap != s_strap_hr) {
    s_strap_hr = strap;
    health_service_set_heart_rate_sample_period(strap ? 0 : 1);
  }
  s.hr = strap ? s.strap_hr : (int)health_service_peek_current_value(HealthMetricHeartRateBPM);
  if (s.started) {
    take_sample();
    if (time(NULL) - last_heard() > PHONE_MISSED_S) s.phone_missed = true;
  }
  // The phone records heart rate; without a strap it only has the wrist's.
  if (s.running && !strap && s.hr > 0 && time(NULL) % WATCH_HR_S == 0) send_watch_hr();
  if (s.running) {
    s.elapsed_s++;
    if (s.hr > s.hr_max) s.hr_max = s.hr;
    if (s.hr > 0) {
      s.hr_sum += s.hr;
      s.hr_count++;
    }
  }
  layer_mark_dirty(s_layer);
}

// cmd is CMD_START_KEY, CMD_STOP_KEY, HELLO_KEY or 0 for none.
static void send_state(uint32_t cmd) {
  DictionaryIterator *out;
  AppMessageResult result = outbox_begin(&out);
  if (result == APP_MSG_BUSY) {
    // Sent once the outbox is free (send_next), the latest state with any command asked for.
    if (cmd || s_pending_state < 0) s_pending_state = cmd;
    return;
  }
  if (result != APP_MSG_OK) {
    APP_LOG(APP_LOG_LEVEL_ERROR, "outbox_begin failed: %d", (int)result);
    return;
  }
  dict_write_int32(out, ZOOM_KEY, s.zoom);
  dict_write_int32(out, SCROLL_X_KEY, s.scroll_x);
  dict_write_int32(out, SCROLL_Y_KEY, s.scroll_y);
  // Every message after the pick carries the activity: the one sent on picking can be
  // dropped while the launch hello is still in flight, and the start must not lose it.
  if (!s.picking) dict_write_uint8(out, MODE_KEY, s_settings.mode);
  dict_write_uint8(out, FORWARDS_UP_KEY, s_settings.forwards_up);
  dict_write_uint8(out, WANTS_MAP_KEY, has_map());
  if (s_buttons_mode != s_settings.mode && s_refused_mode != s_settings.mode) dict_write_cstring(out, ACTIVITY_KEY, act()->name);
  if (s_send_acts) dict_write_data(out, ACTIVITIES_KEY, s_act_data, s_act_len);
  s_send_acts = false;
  if (cmd) dict_write_uint8(out, cmd, 1);
  if (cmd == HELLO_KEY) {
    dict_write_uint32(out, INBOX_KEY, INBOX_BYTES);
    dict_write_uint8(out, QUEUED_KEY, queued_count());
  }
  if (s_pause_changed) dict_write_uint8(out, PAUSED_KEY, !s.running);
  s_pause_changed = false;
  app_message_outbox_send();
}

static void hide_indicator(void *context) {
  s_indicator = false;
  s_indicator_timer = NULL;
  layer_mark_dirty(s_layer);
}

static void show_indicator(void) {
  s_indicator = true;
  if (s_indicator_timer) {
    app_timer_reschedule(s_indicator_timer, INDICATOR_MS);
  } else {
    s_indicator_timer = app_timer_register(INDICATOR_MS, hide_indicator, NULL);
  }
  layer_mark_dirty(s_layer);
}

// Starts the run's heart rate samples, which cover for the phone if it misses some.
static void begin_samples(void) {
  forget_samples();
  s.workout_start = time(NULL);
  s.phone_missed = false;  // a run only starts with the phone there
}

// The phone can hear the watch: connected, and during a run heard from lately, as it sends totals every few seconds.
static bool phone_reachable(void) {
  return connection_service_peek_pebble_app_connection() && (!s.started || time(NULL) - last_heard() <= PHONE_MISSED_S);
}

static void hide_notice(void *context) {
  s_notice_timer = NULL;
  layer_mark_dirty(s_layer);
}

// Says why a change was refused.
static void show_notice(const char *text) {
  s_notice = text;
  vibes_double_pulse();
  if (s_notice_timer) app_timer_cancel(s_notice_timer);
  s_notice_timer = app_timer_register(INDICATOR_MS, hide_notice, NULL);
  layer_mark_dirty(s_layer);
}

// The phone holds the recording, so a change it can't hear is refused.
static void show_disconnected(void) {
  show_notice("Watch disconnected");
}

// The companion records every activity; the watch keeps heart rate too, for when the phone misses some.
static void start_run(void) {
  if (!phone_reachable()) {
    show_disconnected();
    return;
  }
  // A run stopped while the phone was away must stop the phone's first, or the new one would join it.
  if (s_queue_len) {
    show_notice("Syncing with phone");
    return;
  }
  s.error[0] = 0;
  begin_samples();
  s.started = true;
  s.running = true;
  show_indicator();
  vibes_short_pulse();
  send_state(CMD_START_KEY);
  layer_mark_dirty(s_layer);
}

// Ends the run on the watch; the caller decides whether the companion needs telling.
// A run the phone missed some of is queued to send it.
static void end_run(void) {
  // A send of the workout so far that's still going may yet fail, so the whole workout is queued instead.
  if (s_live) {
    end_live(false);
    s_upload_offset = -1;
  }
  if (s.phone_missed) {
    take_sample();
    delete_pieces(SAMPLES_KEY);  // kept from a close; in memory now, and the queue needs the room
    if (!queue_workout()) strncpy(s.error, "Watch copy lost: storage full", sizeof(s.error) - 1);
  }
  forget_samples();
  s.started = false;
  s.running = false;
  s.confirm_stop = false;
  s.timer_phase = TIMER_NONE;
  s.summary = true;
  vibes_double_pulse();
  layer_mark_dirty(s_layer);
}

static void stop_run(void) {
  // A stop the phone can't hear (confirmed first): it records on until they reconnect, when the watch's copy
  // stops it at this time.
  if (!phone_reachable()) {
    s.phone_missed = true;
    s.phone_recording = true;
    strncpy(s.error, "Stop syncs on reconnect", sizeof(s.error) - 1);
  }
  end_run();
  send_state(CMD_STOP_KEY);
}

// Picks the highlighted activity on the first screen; the companion keeps the choice.
static void choose_activity(void) {
  s.picking = false;
  s_settings.mode = s.pick;
  persist_write_data(SETTINGS_KEY, &s_settings, sizeof(s_settings));
  s.screen = 0;
  rebind();
  send_state(0);
}

// Moves the first screen's highlight to the next listed activity, wrapping round.
static void move_pick(int step) {
  do s.pick = (s.pick + step + s_settings.act_count) % s_settings.act_count; while (!listed(s.pick));
}

static void show_running(bool running) {
  s.running = running;
  if (running) {
    show_indicator();
    vibes_short_pulse();
  } else {
    vibes_double_pulse();
  }
  layer_mark_dirty(s_layer);
}

// Pauses or resumes from the watch; the companion stops recording while paused.
static void set_running(bool running) {
  show_running(running);
  s_pause_changed = true;
  send_state(0);
}

// Flips the map between north up and forwards up; the phone redraws with it on the next fix.
static void flip_orientation(void) {
  s_settings.forwards_up = !s_settings.forwards_up;
  persist_write_data(SETTINGS_KEY, &s_settings, sizeof(s_settings));
  layer_mark_dirty(s_layer);
  send_state(0);
}

static void hide_note(void *context) {
  s_note_timer = NULL;
  s_stop_button = NUM_BUTTONS;
  layer_mark_dirty(s_layer);
}

static void show_note(const char *text, uint32_t ms) {
  s_note = text;
  if (s_note_timer) app_timer_cancel(s_note_timer);
  s_note_timer = app_timer_register(ms, hide_note, NULL);
  layer_mark_dirty(s_layer);
}

// Sends [key] to the phone, a bookmark or a lap of this moment, and says whether the message went: [sent] if it did.
static void mark(uint32_t key, const char *sent) {
  DictionaryIterator *out;
  AppMessageResult result = outbox_begin(&out);
  if (result == APP_MSG_OK) {
    dict_write_uint8(out, key, 1);
    app_message_outbox_send();
    vibes_short_pulse();
    show_note(sent, LOCK_SHOWN_MS);
  } else {
    APP_LOG(APP_LOG_LEVEL_ERROR, "mark outbox_begin failed: %d", (int)result);
    vibes_double_pulse();
    show_note("NOT SENT, TRY AGAIN", LOCK_SHOWN_MS);
  }
}

static void hide_lock(void *context) {
  s_lock_timer = NULL;
  layer_mark_dirty(s_layer);
}

static void zoom(int step) {
  int zoom = s.zoom + step;
  if (zoom < ZOOM_MIN || zoom > ZOOM_MAX) return;
  // Keep the scrolled-to spot: each zoom level doubles pixel distances.
  if (zoom > s.zoom) {
    s.scroll_x *= 2;
    s.scroll_y *= 2;
  } else {
    s.scroll_x /= 2;
    s.scroll_y /= 2;
  }
  s.zoom = zoom;
  send_state(0);
}

// The activity in hand's buttons: the config page's once it has sent them, its kind's until then.
static const uint8_t *buttons(void) {
  return s_buttons_mode == s_settings.mode ? s_buttons : DEFAULT_BUTTONS[act()->kind];
}

static bool offers(const uint8_t *b, int place, Action action) {
  for (int i = place * NUM_BUTTONS * GESTURES; i < (place + 1) * NUM_BUTTONS * GESTURES; i++) {
    if (b[i] == action) return true;
  }
  return false;
}

// Whether the layout [b] lets each kind of screen the activity in hand shows pause, and the paused screen resume
// and stop.
static bool buttons_ok(const uint8_t *b, size_t len) {
  if (len != BUTTON_SLOTS) return false;
  for (int i = 0; i < BUTTON_SLOTS; i++) {
    if (b[i] >= ACT_COUNT) return false;
  }
  bool map = false;
  bool stats = false;
  for (int i = 0; i < s_screen_count; i++) {
    if (s_screens[i].type == SCREEN_MAP) map = true;
    else stats = true;
  }
  return (!map || offers(b, PLACE_MAP, ACT_PAUSE)) && (!stats || offers(b, PLACE_STATS, ACT_PAUSE)) &&
         offers(b, PLACE_PAUSED, ACT_RESUME) && offers(b, PLACE_PAUSED, ACT_STOP);
}

static Action action_of(ButtonId button, int gesture) {
  int place = paused() ? PLACE_PAUSED : showing_map() ? PLACE_MAP : PLACE_STATS;
  return buttons()[(place * NUM_BUTTONS + button) * GESTURES + gesture];
}

// Does [action], [held] when it came from holding [button]. The run's own actions wait for it to start.
static void run_action(Action action, bool held, ButtonId button) {
  bool run = s.started && !paused();
  switch (action) {
    case ACT_NONE:
      return;
    case ACT_START:
      start_run();
      return;
    case ACT_BOOKMARK:
    case ACT_LAP:
      if (!run) return;
      if (!phone_reachable()) {
        show_disconnected();
      } else if (action == ACT_LAP) {
        s.lap_pressed = time(NULL);
        mark(LAP_KEY, "LAP");
      } else {
        mark(BOOKMARK_KEY, "BOOKMARKED");
      }
      return;
    case ACT_PAUSE:
      if (!run) return;
      // No pause without the phone; stopping is the one way out, once confirmed.
      if (phone_reachable()) set_running(false);
      else s.confirm_stop = true;
      break;
    case ACT_RESUME:
      if (!paused()) return;
      if (phone_reachable()) set_running(true);
      else show_disconnected();
      return;
    case ACT_STOP:
      if (!s.started) return;
      if (!phone_reachable()) {
        s.confirm_stop = true;
      } else if (held) {
        stop_run();
      } else {
        // A press or double press could be a bump: the same button pressed again stops.
        show_note("PRESS AGAIN TO STOP", INDICATOR_MS);
        s_stop_button = button;
      }
      break;
    case ACT_NEXT_SCREEN:
    case ACT_PREV_SCREEN:
      if (paused() || !has_screens() || s_screen_count < 2) return;
      s.screen = (s.screen + (action == ACT_PREV_SCREEN ? s_screen_count - 1 : 1)) % s_screen_count;
      show_indicator();
      break;
    case ACT_ZOOM_IN:
    case ACT_ZOOM_OUT:
      if (showing_map() && !paused()) zoom(action == ACT_ZOOM_IN ? 1 : -1);
      return;
    case ACT_RECENTRE:
      if (!s.scroll_x && !s.scroll_y) return;
      s.scroll_x = 0;
      s.scroll_y = 0;
      send_state(0);
      break;
    case ACT_FLIP:
      if (has_map()) flip_orientation();
      return;
    case ACT_TOUCH_LOCK:
      if (!showing_map() || paused()) return;
      s.touch_locked = !s.touch_locked;
      vibes_short_pulse();
      if (s_lock_timer) app_timer_cancel(s_lock_timer);
      s_lock_timer = app_timer_register(LOCK_SHOWN_MS, hide_lock, NULL);
      break;
    case ACT_BACKLIGHT:
      s_light = !s_light;
      light_enable(s_light);
      return;
  }
  layer_mark_dirty(s_layer);
}

// The controls no layout changes: the stop question, the activity list, the summary and Back or Select before the
// run. True when [button]'s press was one of them.
static bool fixed_press(ButtonId button) {
  bool up = button == BUTTON_ID_UP;
  if (s.confirm_stop) {
    // Up and Back go back, Down stops the watch alone.
    if (button != BUTTON_ID_SELECT) s.confirm_stop = false;
    if (button == BUTTON_ID_DOWN) stop_run();
  } else if (s.picking) {
    if (button == BUTTON_ID_SELECT) choose_activity();
    else if (button == BUTTON_ID_BACK) window_stack_pop(true);
    else move_pick(up ? -1 : 1);
  } else if (s.summary) {
    // The summary's totals aren't reset for another activity, so Back quits.
    if (button == BUTTON_ID_BACK) {
      window_stack_pop(true);
      return true;
    }
    if (button == BUTTON_ID_SELECT) return true;
    int count;
    summary_stats(&count);
    int top = s.summary_top + (up ? -1 : 1);
    if (top >= 0 && top <= count - summary_visible_rows()) s.summary_top = top;
  } else if (!s.started && button == BUTTON_ID_BACK && !s.scroll_x && !s.scroll_y) {
    s.picking = true;
    s.pick = s_settings.mode;
  } else {
    return !s.started && button == BUTTON_ID_SELECT;
  }
  layer_mark_dirty(s_layer);
  return true;
}

static void press_handler(ClickRecognizerRef recognizer, void *context) {
  ButtonId button = click_recognizer_get_button_id(recognizer);
  // The press that ended a hold, which has acted already.
  if (s_hold_fired == button) {
    s_hold_fired = NUM_BUTTONS;
    return;
  }
  if (fixed_press(button)) return;
  if (s_note_timer && s_stop_button == button) {
    hide_note(NULL);
    stop_run();
    return;
  }
  run_action(action_of(button, GESTURE_PRESS), false, button);
}

static void double_handler(ClickRecognizerRef recognizer, void *context) {
  ButtonId button = click_recognizer_get_button_id(recognizer);
  if (fixed_press(button)) return;
  run_action(action_of(button, GESTURE_DOUBLE), false, button);
}

// What holding [button] does now: a Stop takes the Hold to stop time, the rest HOLD_MS.
static Action hold_action(ButtonId button) {
  if (s.confirm_stop || s.picking || s.summary) return ACT_NONE;
  if (!s.started && button == BUTTON_ID_SELECT) return ACT_START;
  return action_of(button, GESTURE_HOLD);
}

static void hold_tick(void *context) {
  bool done = now_ms() - s_hold_start_ms >= s_hold_ms;
  s_hold_timer = done ? NULL : app_timer_register(40, hold_tick, NULL);
  if (done) {
    ButtonId button = s_hold_button;
    s_hold_button = NUM_BUTTONS;
    s_hold_fired = button;
    run_action(hold_action(button), true, button);
  }
  layer_mark_dirty(s_layer);
}

// Raw press and release time the holds, running alongside the click handlers, and drive the ring.
static void hold_down(ClickRecognizerRef recognizer, void *context) {
  ButtonId button = click_recognizer_get_button_id(recognizer);
  s_hold_fired = NUM_BUTTONS;
  Action action = hold_action(button);
  if (action == ACT_NONE) return;
  s_hold_ms = action == ACT_STOP ? s_settings.stop_hold_ms : HOLD_MS;
  s_hold_button = button;
  s_hold_start_ms = now_ms();
  if (!s_hold_timer) s_hold_timer = app_timer_register(40, hold_tick, NULL);
}

static void hold_up(ClickRecognizerRef recognizer, void *context) {
  s_hold_button = NUM_BUTTONS;
  if (s_hold_timer) {
    app_timer_cancel(s_hold_timer);
    s_hold_timer = NULL;
  }
  layer_mark_dirty(s_layer);
}

// Double presses are only listened for on buttons the layout gives one, since listening holds back single presses.
static void click_config(void *context) {
  const uint8_t *b = buttons();
  for (int button = 0; button < NUM_BUTTONS; button++) {
    window_single_click_subscribe(button, press_handler);
    window_raw_click_subscribe(button, hold_down, hold_up, NULL);
    for (int place = 0; place < PLACES; place++) {
      if (b[(place * NUM_BUTTONS + button) * GESTURES + GESTURE_DOUBLE]) {
        window_multi_click_subscribe(button, 2, 2, s_settings.double_ms, true, double_handler);
        break;
      }
    }
  }
}

// After the buttons or the activity in hand change.
static void rebind(void) {
  window_set_click_config_provider(s_window, click_config);
}

static void receive_chunk(int32_t offset, const uint8_t *data, uint16_t len) {
  if (offset < 0 || offset + len > MAP_W * MAP_H) {
    APP_LOG(APP_LOG_LEVEL_ERROR, "image chunk out of range: %ld+%u", (long)offset, len);
    return;
  }
  uint8_t *pixels = gbitmap_get_data(s_back);
  uint16_t stride = gbitmap_get_bytes_per_row(s_back);
  for (uint16_t i = 0; i < len; i++) {
    int32_t p = offset + i;
    pixels[p / MAP_W * stride + p % MAP_W] = data[i];
  }
  if (offset + len == MAP_W * MAP_H) {
    GBitmap *shown = s_front;
    s_front = s_back;
    s_back = shown;
    s_has_image = true;
    s.shift = GPoint(0, 0);  // the new image is drawn around the scrolled centre
  }
}

// Copies the 5 zone starts; false unless they rise and stay below [max_hr].
static bool read_zones(DictionaryIterator *iter, int32_t max_hr, uint8_t *into) {
  Tuple *t = dict_find(iter, SET_ZONES_KEY);
  if (t->length != 5) return false;
  const uint8_t *data = t->value->data;
  for (int i = 0; i < 5; i++) {
    into[i] = data[i];
    if ((i > 0 && into[i] <= into[i - 1]) || into[i] >= max_hr) return false;
  }
  return true;
}

static void apply_settings(DictionaryIterator *iter) {
  int32_t mode = dict_find(iter, SET_MODE_KEY)->value->int32;
  int32_t max_hr = dict_find(iter, SET_MAX_HR_KEY)->value->int32;
  Tuple *acts = dict_find(iter, SET_ACTIVITIES_KEY);
  int count = parse_activities(acts->value->data, acts->length, NULL);
  Settings next = s_settings;
  next.miles = dict_find(iter, SET_MILES_KEY)->value->int32;
  next.max_hr = max_hr;
  next.mode = mode;
  next.act_count = count;
  bool ok = count > 0 && mode >= 0 && mode < count && max_hr >= 100 && max_hr <= 250 &&
            read_zones(iter, max_hr, next.zones);
  if (!ok) {
    APP_LOG(APP_LOG_LEVEL_ERROR, "invalid settings message");
    strncpy(s.error, "Invalid settings", sizeof(s.error) - 1);
    return;
  }
  bool same = acts->length == s_act_len && !memcmp(acts->value->data, s_act_data, s_act_len);
  if (s.started || same) {
    // The activity can't change under one in progress.
    if (s.started) next.mode = s_settings.mode;
    next.act_count = s_settings.act_count;
  } else if (!set_activities(acts->value->data, acts->length)) {
    APP_LOG(APP_LOG_LEVEL_ERROR, "no memory for %d bytes of activities", (int)acts->length);
    strncpy(s.error, "Out of memory", sizeof(s.error) - 1);
    return;
  } else {
    bool kept = write_pieces(ACT_KEY, s_act_data, s_act_len);
    DictionaryIterator *out;
    if (outbox_begin(&out) == APP_MSG_OK) {
      dict_write_uint32(out, STORAGE_KEY, kept ? 0 : s_act_len);
      app_message_outbox_send();
    }
  }
  if (next.mode != s_settings.mode) {
    s_screens_mode = -1;
    s_buttons_mode = -1;
    s_refused_mode = -1;
  }
  s_settings = next;
  rebind();
  // Kept so the layout and units are right before the phone sends them again.
  persist_write_data(SETTINGS_KEY, &s_settings, sizeof(s_settings));
  if (s.picking) s.pick = s_settings.mode;
  // The config page sends the screens and buttons of the activity in hand, and lists the activities.
  if ((s_buttons_mode != s_settings.mode && s_refused_mode != s_settings.mode) || s_send_acts) send_state(0);
}

// A message from the config page (src/pkjs); false for one from the phone app.
static bool apply_config(DictionaryIterator *iter) {
  Tuple *t;
  if (dict_find(iter, CFG_READY_KEY)) {
    s_send_acts = true;
    send_state(0);
    return true;
  }
  if ((t = dict_find(iter, SET_OVERLAY_KEY))) {
    int32_t overlay = t->value->int32;
    int32_t stop_hold_ms = dict_find(iter, SET_STOP_HOLD_KEY)->value->int32;
    if (overlay < 0 || overlay > OVERLAY_CORNERS || stop_hold_ms < 100 || stop_hold_ms > 10000) return true;
    s_settings.overlay = overlay;
    s_settings.backlight = dict_find(iter, SET_BACKLIGHT_KEY)->value->int32;
    s_settings.forwards_up = dict_find(iter, SET_FORWARDS_UP_KEY)->value->int32;
    s_settings.off_route = dict_find(iter, SET_OFF_ROUTE_KEY)->value->int32;
    s_settings.double_ms = dict_find(iter, SET_DOUBLE_MS_KEY)->value->int32;
    s_settings.stop_hold_ms = stop_hold_ms;
    persist_write_data(SETTINGS_KEY, &s_settings, sizeof(s_settings));
    s_light = s_settings.backlight;
    light_enable(s_light);
    rebind();
    send_state(0);  // the orientation may have changed
  }
  if ((t = dict_find(iter, SET_SHOWN_KEY)) && t->length == s_settings.act_count) {
    memcpy(s_shown, t->value->data, t->length);
    persist_write_data(SHOWN_KEY, s_shown, t->length);
  }
  if ((t = dict_find(iter, SET_SCREENS_FOR_KEY)) && !strcmp(t->value->cstring, act()->name)) {
    // Kept for a run in progress too: they're only how it's shown and worked.
    Tuple *screens = dict_find(iter, SET_SCREENS_KEY);
    Tuple *b = dict_find(iter, SET_BUTTONS_KEY);
    bool ok = screens->length && set_screens(s_settings.mode, screens->value->data, screens->length);
    if (!ok) {
      APP_LOG(APP_LOG_LEVEL_ERROR, "invalid screens for %s", act()->name);
      strncpy(s.error, "Invalid screens", sizeof(s.error) - 1);
      s_refused_mode = s_settings.mode;
    } else if (!buttons_ok(b->value->data, b->length)) {
      APP_LOG(APP_LOG_LEVEL_ERROR, "invalid buttons for %s", act()->name);
      strncpy(s.error, "Invalid buttons", sizeof(s.error) - 1);
      s_refused_mode = s_settings.mode;
    } else {
      memcpy(s_buttons, b->value->data, BUTTON_SLOTS);
      s_buttons_mode = s_settings.mode;
      s.error[0] = 0;
      rebind();
      send_state(0);  // whether to draw a map may have changed
    }
    if (s.screen >= s_screen_count) s.screen = 0;
  }
  layer_mark_dirty(s_layer);
  return dict_find(iter, SET_OVERLAY_KEY) || dict_find(iter, SET_SHOWN_KEY) || dict_find(iter, SET_SCREENS_FOR_KEY);
}

static void companion_check(void *context) {
  s_companion_missing = !s_companion_seen;
  layer_mark_dirty(s_layer);
}

static void inbox_received(DictionaryIterator *iter, void *context) {
  if (apply_config(iter)) return;
  // Otherwise from the phone app.
  s_companion_seen = true;
  s_companion_missing = false;
  s_companion_at = time(NULL);
  // The phone's protocol comes with its settings; a phone from before the protocol sends settings without it.
  Tuple *protocol = dict_find(iter, CO_PROTOCOL);
  if (protocol || dict_find(iter, SET_MILES_KEY)) {
    int major = protocol ? protocol->value->uint16 >> 8 : 0;
    s_update = major == PROTOCOL_MAJOR ? NULL
             : major > PROTOCOL_MAJOR ? "Update the watch app." : "Update Get After It on the phone.";
  }
  if (s_update) {
    layer_mark_dirty(s_layer);
    return;
  }
  start_upload();
  // The phone has reset its track, so later stats would overwrite the stopped run's.
  if (s.summary) return;
  Tuple *t;
  if (dict_find(iter, SET_MILES_KEY)) apply_settings(iter);
  // Run started or stopped from the phone app.
  if (dict_find(iter, CO_RUN_STARTED) && !s.started) {
    s.picking = false;
    begin_samples();
    s.started = true;
    s.running = true;
    show_indicator();
    vibes_short_pulse();
  }
  if (dict_find(iter, CO_RUN_STOPPED) && s.started) {
    end_run();
    return;
  }
  // The phone's pause state wins: it may have been paused or resumed there.
  if ((t = dict_find(iter, CO_RUN_PAUSED)) && s.started && t->value->uint8 == s.running) show_running(!t->value->uint8);
  // Run totals from the companion. Pace is absent while stopped.
  if ((t = dict_find(iter, CO_DIST))) {
    s.dist_m = t->value->uint32;
    Tuple *pace = dict_find(iter, CO_PACE);
    s.pace_s_km = pace ? pace->value->uint16 : 0;
    // Shown rounded to 5 s, and only moved once the pace is 5 s away from what's
    // shown, so a pace sitting on a rounding boundary doesn't flicker.
    int32_t per_unit = s.pace_s_km * unit_m() / 1000;
    if (s.pace_s_km <= 0 || per_unit >= 3600) {
      s.pace_shown = 0;
    } else if (!s.pace_shown || (per_unit > s.pace_shown ? per_unit - s.pace_shown : s.pace_shown - per_unit) >= 5) {
      s.pace_shown = (per_unit + 2) / 5 * 5;
    }
    s.gain_m = dict_find(iter, CO_GAIN)->value->uint32;
    s.loss_m = dict_find(iter, CO_LOSS)->value->uint32;
    s.ski_runs = dict_find(iter, CO_SKI_RUNS)->value->uint32;
    s.ski_down_m = dict_find(iter, CO_SKI_DOWN)->value->uint32;
    s.ski_vert_m = dict_find(iter, CO_SKI_VERT)->value->uint32;
    s.ski_top_cms = dict_find(iter, CO_SKI_TOP)->value->uint16;
    s.ski_state = dict_find(iter, CO_SKI_STATE)->value->uint8;
  }
  if ((t = dict_find(iter, CO_MOVING))) s.moving_s = t->value->uint32;
  if ((t = dict_find(iter, CO_LAP))) {
    int32_t lap = t->value->uint16;
    // A lap from the route's start line or the phone; one pressed here buzzed already, and a timer's rounds buzz
    // as its phases change.
    if (s.lap && lap > s.lap && time(NULL) - s.lap_pressed > PHONE_MISSED_S && !dict_find(iter, CO_TIMER_ROUND)) {
      vibes_double_pulse();
    }
    s.lap = lap;
    s.lap_s = dict_find(iter, CO_LAP_S)->value->uint32;
    s.lap_s_at = time(NULL);
    s.lap_start_m = dict_find(iter, CO_LAP_START_M)->value->uint32;
    s.lap_start_moving_s = dict_find(iter, CO_LAP_START_MOVING)->value->uint32;
    Tuple *last = dict_find(iter, CO_LAST_LAP_S);
    s.last_lap_s = last ? (int32_t)last->value->uint32 : -1;
    if (last) {
      s.last_lap_m = dict_find(iter, CO_LAST_LAP_M)->value->uint32;
      s.last_lap_moving_s = dict_find(iter, CO_LAST_LAP_MOVING)->value->uint32;
    }
    // A mile or km means nothing on a ski day, half of it on lifts.
    int32_t split = dict_find(iter, CO_SPLIT_START_MOVING)->value->uint32;
    if (split > s.split_start_moving_s && act()->kind != KIND_SKI) vibes_short_pulse();
    s.split_start_moving_s = split;
    Tuple *last_split = dict_find(iter, CO_LAST_SPLIT_S);
    s.last_split_s = last_split ? (int32_t)last_split->value->uint32 : -1;
    receive_timer(iter);
    receive_more(iter);
  }
  if ((t = dict_find(iter, CO_HR))) {
    s.strap_hr = t->value->uint16;
    s.strap_hr_at = time(NULL);
  }
  if (dict_find(iter, CO_FIX)) {
    Tuple *elev = dict_find(iter, CO_ELEV);
    s.has_elev = elev != NULL;
    if (elev) s.elev_m = elev->value->int32;
    s.last_fix = time(NULL);
    s.error[0] = '\0';
  }
  if ((t = dict_find(iter, CO_REMAIN))) {
    Tuple *laps = dict_find(iter, CO_ROUTE_LAPS);
    s.has_course = laps != NULL;
    s.remain_m = t->value->int32;
    if (laps) {
      s.route_laps = laps->value->uint16;
      s.lap_remain_m = dict_find(iter, CO_LAP_REMAIN)->value->int32;
    }
    Tuple *climb = dict_find(iter, CO_CLIMB_TO_GO);
    s.climb_to_go_m = climb ? (int32_t)climb->value->uint32 : -1;
    bool off = s_settings.off_route && dict_find(iter, CO_OFF_COURSE)->value->uint8;
    if (off && !s.off_course && s.running) vibes_long_pulse();
    s.off_course = off;
  }
  if ((t = dict_find(iter, CO_IMG_DATA))) {
    receive_chunk(dict_find(iter, CO_IMG_OFFSET)->value->int32, t->value->data, t->length);
  }
  if ((t = dict_find(iter, CO_MARKER_X))) {
    s.has_marker = true;
    s.marker = GPoint(t->value->int32, dict_find(iter, CO_MARKER_Y)->value->int32);
    s.marker_dir = dict_find(iter, CO_MARKER_DIR)->value->int32;
  }
  if ((t = dict_find(iter, CO_ERROR))) {
    strncpy(s.error, t->value->cstring, sizeof(s.error) - 1);
  }
  layer_mark_dirty(s_layer);
}

static void inbox_dropped(AppMessageResult reason, void *context) {
  APP_LOG(APP_LOG_LEVEL_ERROR, "inbox dropped: %d", (int)reason);
}

// Dragging the map moves the shown image under the finger; on lift the phone
// redraws around the new centre.
static void touch_handler(const TouchEvent *event, void *context) {
  if (s.picking || !showing_map() || s.summary || paused() || s.touch_locked) return;
  static GPoint start;
  switch (event->type) {
    case TouchEvent_Touchdown:
      start = GPoint(event->x, event->y);
      s.dragging = false;
      return;
    case TouchEvent_PositionUpdate: {
      int dx = event->x - start.x;
      int dy = event->y - start.y;
      if (!s.dragging && (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy) < DRAG_MIN_PX) return;
      s.dragging = true;
      s.drag = GPoint(dx, dy);
      layer_mark_dirty(s_layer);
      return;
    }
    case TouchEvent_Liftoff:
      if (!s.dragging) return;
      // Dragging the map right moves the view's centre left.
      s.scroll_x -= s.drag.x;
      s.scroll_y -= s.drag.y;
      s.shift = GPoint(s.shift.x + s.drag.x, s.shift.y + s.drag.y);
      s.drag = GPoint(0, 0);
      s.dragging = false;
      send_state(0);
      layer_mark_dirty(s_layer);
      return;
  }
}

static void window_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  s_layer = layer_create(layer_get_bounds(root));
  layer_set_update_proc(s_layer, layer_update);
  layer_add_child(root, s_layer);
  if (touch_service_is_enabled()) touch_service_subscribe(touch_handler, NULL);
}

static void window_unload(Window *window) {
  if (touch_service_is_enabled()) touch_service_unsubscribe();
  layer_destroy(s_layer);
}

static void load_run(void) {
  if (!persist_exists(RUN_KEY)) return;
  RunSave r = {0};
  persist_read_data(RUN_KEY, &r, sizeof(r));
  s.started = true;
  s.running = r.running;
  s.elapsed_s = r.elapsed_s + (r.running ? time(NULL) - r.saved_at : 0);
  s.dist_m = r.dist_m;
  s.moving_s = r.moving_s;
  s.gain_m = r.gain_m;
  s.loss_m = r.loss_m;
  s.hr_max = r.hr_max;
  s.hr_sum = r.hr_sum;
  s.hr_count = r.hr_count;
  // A run saved before the watch kept workout samples has no start; its elapsed time gives one.
  s.workout_start = r.workout_start ? r.workout_start : time(NULL) - s.elapsed_s;
  s.phone_missed = r.phone_missed;
  s_samples = read_pieces(SAMPLES_KEY, &s_sample_count);
  s_sample_cap = s_samples ? s_sample_count : 0;
  if (!s_samples) s_sample_count = 0;
  if (r.samples_lost) strncpy(s.error, "Heart rate lost: storage full", sizeof(s.error) - 1);
  // The worker samples every second, so more than a sample short means it couldn't keep them all.
  int due = (time(NULL) - s.workout_start) / WORKOUT_SAMPLE_S + 1;
  if (r.worker && s_sample_count < due - 2) strncpy(s.error, "Heart rate missed while closed", sizeof(s.error) - 1);
}

static void save_run(void) {
  if (!s.started) {
    persist_delete(RUN_KEY);
    return;
  }
  RunSave r = {
    .running = s.running,
    .elapsed_s = s.elapsed_s,
    .dist_m = s.dist_m,
    .moving_s = s.moving_s,
    .gain_m = s.gain_m,
    .loss_m = s.loss_m,
    .hr_max = s.hr_max,
    .hr_sum = s.hr_sum,
    .hr_count = s.hr_count,
    .saved_at = time(NULL),
    .workout_start = s.workout_start,
    .phone_missed = s.phone_missed,
    // A workout's samples so far; reopening says so if they didn't fit.
    .samples_lost = s_sample_count && !write_pieces(SAMPLES_KEY, s_samples, s_sample_count),
  };
  // A running activity's heart rate goes on in the background worker, after the samples kept so far.
  if (s.running && !r.samples_lost && persist_write_int(WORKER_START_KEY, s.workout_start) >= 0) {
    r.worker = app_worker_launch() == APP_WORKER_RESULT_SUCCESS;
  }
  persist_write_data(RUN_KEY, &r, sizeof(r));
}

int main(void) {
  s_launched_at = time(NULL);
  // The worker only keeps the run's heart rate while the app is closed; without its key it stops at once,
  // even before the kill (which is asynchronous) lands.
  persist_delete(WORKER_START_KEY);
  if (app_worker_is_running()) app_worker_kill();
  load_run();
  for (int k = 2; k < SETTINGS_KEY; k++) persist_delete(k);  // earlier layouts of the settings
  for (int k = 20; k < 50; k++) persist_delete(k);  // earlier layouts of the activities, to free their room
  int queue_len;
  s_queue = read_pieces(QUEUE_KEY, &queue_len);
  s_queue_len = s_queue ? queue_len : 0;
  if (persist_exists(SETTINGS_KEY)) {
    persist_read_data(SETTINGS_KEY, &s_settings, sizeof(s_settings));
    s_light = s_settings.backlight;
    light_enable(s_light);
  }
  s_settings.act_count = load_activities();
  if (!s_settings.act_count) s_settings.act_count = set_activities(DEFAULT_ACTS, sizeof(DEFAULT_ACTS));
  if (s_settings.mode >= s_settings.act_count) s_settings.mode = 0;
  // The phone had none of the watch's heart rate while the app was closed, so the watch sends its own.
  if (s.started) s.phone_missed = true;
  s.zoom = 16;
  s.touch_locked = true;
  // Open on the activity list unless an activity is already under way.
  s.picking = !s.started;
  s.pick = s_settings.mode;
  s_front = gbitmap_create_blank(GSize(MAP_W, MAP_H), GBitmapFormat8Bit);
  s_back = gbitmap_create_blank(GSize(MAP_W, MAP_H), GBitmapFormat8Bit);
  s_arrow = gpath_create(&ARROW_INFO);
  s_play = gpath_create(&PLAY_INFO);
  int steps = (int)health_service_sum_today(HealthMetricStepCount);
  for (int i = 0; i < CADENCE_WINDOW_S; i++) s.steps[i] = steps;

  s_window = window_create();
  window_set_click_config_provider(s_window, click_config);
  window_set_window_handlers(s_window, (WindowHandlers){
    .load = window_load,
    .unload = window_unload,
  });
  window_stack_push(s_window, true);

  app_message_register_inbox_received(inbox_received);
  app_message_register_inbox_dropped(inbox_dropped);
  app_message_register_outbox_sent(outbox_sent);
  app_message_register_outbox_failed(outbox_failed);
  app_message_open(INBOX_BYTES, OUTBOX_BYTES);
  // The companion's sync on app open arrives before the inbox is open and is
  // rejected, so ask for it again now.
  send_state(HELLO_KEY);
  app_timer_register(COMPANION_WAIT_MS, companion_check, NULL);
  tick_timer_service_subscribe(SECOND_UNIT, tick_handler);
  health_service_set_heart_rate_sample_period(1);

  app_event_loop();
  light_enable(false);
  save_run();

  health_service_set_heart_rate_sample_period(0);
  window_destroy(s_window);
  gpath_destroy(s_arrow);
  gpath_destroy(s_play);
  gbitmap_destroy(s_back);
  gbitmap_destroy(s_front);
}
