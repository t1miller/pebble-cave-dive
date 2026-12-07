#pragma once
#include <pebble.h>

// Weather kinds, in the same order as WX in src/pkjs/index.js.
typedef enum {
  WX_UNKNOWN = 0,
  WX_CLEAR,
  WX_PARTLY,
  WX_CLOUDY,
  WX_FOG,
  WX_DRIZZLE,
  WX_RAIN,
  WX_SNOW,
  WX_STORM,
} Weather;

typedef enum { PHASE_NIGHT, PHASE_DAWN, PHASE_DAY, PHASE_DUSK } DayPhase;
typedef enum { SEASON_SPRING, SEASON_SUMMER, SEASON_FALL, SEASON_WINTER } Season;
// ANIM_BUBBLES: the 1.5 s glide each minute. ANIM_LIVE: after a wrist flick, the dive
// plays continuously in real time for LIVE_FRAMES (the first FLICK_FRAMES are a kick burst).
typedef enum { ANIM_NONE, ANIM_BUBBLES, ANIM_LIVE } AnimKind;
#define FLICK_FRAMES 20
typedef enum { HOLIDAY_NONE, HOLIDAY_HALLOWEEN, HOLIDAY_XMAS, HOLIDAY_NEWYEAR } Holiday;

typedef struct {
  // Inputs
  struct tm now;
  time_t now_ts;
  int battery_pct;
  bool charging;
  bool has_weather;
  int temp;
  Weather weather;
  time_t weather_ts;
  int sunrise_min;  // minutes after local midnight
  int sunset_min;
  int latitude;     // whole degrees; only the sign matters (hemisphere)
  bool freezing;    // at or below 0 C: the basin freezes over

  // Derived by state_derive()
  int minute_of_day;
  DayPhase phase;
  Season season;
  Holiday holiday;
  uint8_t moon_phase;  // 0 = new, 128 = full
  bool weather_stale;
  int sun_frac;        // 0..1000 across the sky (sun by day, moon by night)

  // Animation: -1 when idle, else the current frame of anim_frames.
  AnimKind anim_kind;
  int anim_frame;
  int anim_frames;
} SceneState;

extern SceneState g_state;

void state_init(void);
void state_save_weather(void);
void state_derive(void);

int weather_cloud_count(Weather w);
bool weather_is_overcast(Weather w);
bool weather_is_wet(Weather w);
