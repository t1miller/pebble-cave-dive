#include "state.h"
#include <stdlib.h>

SceneState g_state;

enum {
  PERSIST_TEMP = 1,
  PERSIST_WEATHER,
  PERSIST_SUNRISE,
  PERSIST_SUNSET,
  PERSIST_LATITUDE,
  PERSIST_WEATHER_TS,
  PERSIST_FREEZING,
};

#define TWILIGHT_MIN 45
#define WEATHER_STALE_SEC (2 * 60 * 60)
#define NEW_MOON_REF 947182440    // 2000-01-06 18:14 UTC, a known new moon
#define SYNODIC_MONTH_SEC 2551443 // 29.530589 days

void state_init(void) {
  memset(&g_state, 0, sizeof(g_state));
  g_state.sunrise_min = 6 * 60 + 30;
  g_state.sunset_min = 18 * 60 + 30;
  g_state.latitude = 45;
  g_state.battery_pct = 100;
  g_state.anim_frame = -1;

  if (persist_exists(PERSIST_WEATHER_TS)) {
    g_state.has_weather = true;
    g_state.temp = persist_read_int(PERSIST_TEMP);
    g_state.weather = (Weather)persist_read_int(PERSIST_WEATHER);
    g_state.weather_ts = (time_t)persist_read_int(PERSIST_WEATHER_TS);
  }
  if (persist_exists(PERSIST_SUNRISE) && persist_exists(PERSIST_SUNSET)) {
    g_state.sunrise_min = persist_read_int(PERSIST_SUNRISE);
    g_state.sunset_min = persist_read_int(PERSIST_SUNSET);
  }
  g_state.freezing = persist_read_bool(PERSIST_FREEZING);
  if (persist_exists(PERSIST_LATITUDE)) {
    g_state.latitude = persist_read_int(PERSIST_LATITUDE);
  }
}

void state_save_weather(void) {
  persist_write_int(PERSIST_TEMP, g_state.temp);
  persist_write_int(PERSIST_WEATHER, g_state.weather);
  persist_write_int(PERSIST_WEATHER_TS, (int32_t)g_state.weather_ts);
  persist_write_int(PERSIST_SUNRISE, g_state.sunrise_min);
  persist_write_int(PERSIST_SUNSET, g_state.sunset_min);
  persist_write_int(PERSIST_LATITUDE, g_state.latitude);
  persist_write_bool(PERSIST_FREEZING, g_state.freezing);
}

static DayPhase prv_phase(int m, int sunrise, int sunset) {
  if (abs(m - sunrise) <= TWILIGHT_MIN) return PHASE_DAWN;
  if (abs(m - sunset) <= TWILIGHT_MIN) return PHASE_DUSK;
  if (m > sunrise && m < sunset) return PHASE_DAY;
  return PHASE_NIGHT;
}

static Season prv_season(int mon, int latitude) {
  Season s;
  if (mon >= 2 && mon <= 4) s = SEASON_SPRING;
  else if (mon >= 5 && mon <= 7) s = SEASON_SUMMER;
  else if (mon >= 8 && mon <= 10) s = SEASON_FALL;
  else s = SEASON_WINTER;
  if (latitude < 0) s = (Season)((s + 2) % 4);  // southern hemisphere
  return s;
}

static Holiday prv_holiday(int mon, int mday) {
  if (mon == 9 && mday >= 24) return HOLIDAY_HALLOWEEN;
  if (mon == 11 && mday >= 20 && mday <= 26) return HOLIDAY_XMAS;
  if ((mon == 11 && mday == 31) || (mon == 0 && mday == 1)) return HOLIDAY_NEWYEAR;
  return HOLIDAY_NONE;
}

static int prv_clamp(int v, int lo, int hi) {
  return v < lo ? lo : (v > hi ? hi : v);
}

void state_derive(void) {
  SceneState *s = &g_state;
  const int m = s->now.tm_hour * 60 + s->now.tm_min;
  s->minute_of_day = m;
  s->phase = prv_phase(m, s->sunrise_min, s->sunset_min);
  s->season = prv_season(s->now.tm_mon, s->latitude);
  s->holiday = prv_holiday(s->now.tm_mon, s->now.tm_mday);
  s->weather_stale = !s->has_weather || (s->now_ts - s->weather_ts) > WEATHER_STALE_SEC;

  // 32-bit math (no 64-bit division helpers): valid until 2068.
  const uint32_t age = (uint32_t)(s->now_ts - NEW_MOON_REF) % SYNODIC_MONTH_SEC;
  s->moon_phase = (uint8_t)(age * 256u / SYNODIC_MONTH_SEC);

  const int day_len = s->sunset_min - s->sunrise_min;
  if (s->phase == PHASE_NIGHT) {
    const int night_len = 1440 - day_len;
    const int t = (m - s->sunset_min + 1440) % 1440;
    s->sun_frac = night_len > 0 ? prv_clamp(t * 1000 / night_len, 0, 1000) : 500;
  } else {
    s->sun_frac = day_len > 0 ? prv_clamp((m - s->sunrise_min) * 1000 / day_len, 0, 1000) : 500;
  }

  // Screenshot overrides: CAVE_DEBUG="DEBUG_PHASE=0 DEBUG_WEATHER=6" pebble build
#ifdef DEBUG_PHASE
  s->phase = (DayPhase)DEBUG_PHASE;
#endif
#ifdef DEBUG_WEATHER
  s->weather = (Weather)DEBUG_WEATHER;
  s->has_weather = true;
  s->weather_stale = false;
#endif
#ifdef DEBUG_FREEZING
  s->freezing = DEBUG_FREEZING;
#endif
#ifdef DEBUG_TEMP
  s->temp = DEBUG_TEMP;
#endif
#ifdef DEBUG_SEASON
  s->season = (Season)DEBUG_SEASON;
#endif
#ifdef DEBUG_HOLIDAY
  s->holiday = (Holiday)DEBUG_HOLIDAY;
#endif
#ifdef DEBUG_MOON
  s->moon_phase = DEBUG_MOON;
#endif
}

int weather_cloud_count(Weather w) {
  switch (w) {
    case WX_PARTLY: return 1;
    case WX_CLOUDY:
    case WX_DRIZZLE:
    case WX_RAIN:
    case WX_SNOW: return 2;
    case WX_STORM: return 3;
    default: return 0;
  }
}

bool weather_is_overcast(Weather w) {
  return w == WX_CLOUDY || w == WX_FOG || w == WX_DRIZZLE || w == WX_RAIN ||
         w == WX_SNOW || w == WX_STORM;
}

bool weather_is_wet(Weather w) {
  return w == WX_DRIZZLE || w == WX_RAIN || w == WX_STORM;
}
