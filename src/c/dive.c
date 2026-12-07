#include "dive.h"

#ifndef MIN
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#endif

#define T_DESC 200
#define T_PEN 400
#define T_DROP 1000
#define T_TURN 2500
#define T_EXIT 4500
#define T_SURF 5800
#define SPACING 45  // dm between divers on the line

#ifndef DEBUG_CAVE
#define DEBUG_CAVE (-1)
#endif
#ifndef DEBUG_INCIDENT
#define DEBUG_INCIDENT (-1)
#endif

Cave g_cave;
DiveSnap g_dive;

typedef struct {
  int16_t t, d;
} Key;

static uint32_t s_seed = 0xFFFFFFFFu;
static int16_t s_reached, s_stage_x, s_pick_t, s_ean_t, s_o2_t;
static Key s_keys[14];
static int s_nkeys;

static int prv_lerp(int a, int b, int num, int den) {
  if (den <= 0 || num >= den) return b;
  if (num <= 0) return a;
  return a + (b - a) * num / den;
}

// Percent of normal swim speed while an incident is being handled.
static int prv_incident_speed(Incident inc) {
  switch (inc) {
    case INC_SILT_OUT: return 50;
    case INC_AIR_SHARE: return 70;
    default: return 0;  // stopped
  }
}

// Effective swim time in [t0, t1]: incidents slow or stop the team.
static int prv_eff(const Cave *c, int t, int t0, int t1) {
  if (c->incident == INC_NONE) return t;
  const int s = c->inc_start, e = s + c->inc_len;
  if (s < t0 || s >= t1 || t <= s) return t;
  return t - (MIN(t, e) - s) * (100 - prv_incident_speed(c->incident)) / 100;
}

// Leader's distance along the line during penetration and exit.
static int prv_track_x(const Cave *c, int t) {
  if (t < T_TURN) {
    return c->entrance + c->pen_len * (prv_eff(c, t, T_PEN, T_TURN) - T_PEN) / (T_TURN - T_PEN);
  }
  // The exit is paced to reach the entrance by :45, whatever happened.
  const int span = prv_eff(c, T_EXIT, T_TURN, T_EXIT) - T_TURN;
  const int done = span > 0 ? s_reached * (prv_eff(c, t, T_TURN, T_EXIT) - T_TURN) / span : s_reached;
  return c->entrance + s_reached - done;
}

static void prv_add_key(int t, int d) {
  if (s_nkeys < (int)ARRAY_LENGTH(s_keys)) s_keys[s_nkeys++] = (Key){(int16_t)t, (int16_t)d};
}

// Ascent: 9 m/min between stops, gas switches at 21 m (EAN50) and 6 m (O2).
static void prv_build_deco(const Cave *c) {
  static const int16_t DEEP[][2] = {{210, 4750}, {150, 4900}, {120, 5000}, {90, 5150}, {60, 5500}, {30, 5750}};
  static const int16_t MID[][2] = {{210, 4700}, {90, 5000}, {60, 5450}, {30, 5750}};
  static const int16_t SHALLOW[][2] = {{60, 4900}, {50, 5450}, {30, 5750}};
  const int16_t(*stops)[2] = SHALLOW;
  int n = ARRAY_LENGTH(SHALLOW);
  if (c->deco_gas && c->max_depth > 400) {
    stops = DEEP;
    n = ARRAY_LENGTH(DEEP);
  } else if (c->deco_gas) {
    stops = MID;
    n = ARRAY_LENGTH(MID);
  }

  int t = T_EXIT, d = cave_diver_depth(c, c->entrance);
  s_nkeys = 0;
  s_ean_t = s_o2_t = -1;
  prv_add_key(t, d);
  for (int i = 0; i < n; i++) {
    const int sd = stops[i][0], end = stops[i][1];
    if (sd >= d) continue;
    const int arrive = t + (d - sd) * 100 / 90;
    if (arrive >= end) continue;
    prv_add_key(arrive, sd);
    prv_add_key(end, sd);
    if (c->deco_gas && s_ean_t < 0 && sd <= 210) s_ean_t = arrive;
    if (c->deco_gas && s_o2_t < 0 && sd <= 60) s_o2_t = arrive;
    t = end;
    d = sd;
  }
  prv_add_key(T_SURF, 0);
}

static void prv_prepare(const Cave *c) {
  s_reached = c->pen_len * (prv_eff(c, T_TURN, T_PEN, T_TURN) - T_PEN) / (T_TURN - T_PEN);
  s_stage_x = c->stage ? prv_track_x(c, T_DROP) : 0;
  s_pick_t = T_EXIT;
  if (c->stage) {
    for (int t = T_TURN; t < T_EXIT; t += 10) {
      if (prv_track_x(c, t) <= s_stage_x) {
        s_pick_t = t;
        break;
      }
    }
  }
  prv_build_deco(c);
}

static int prv_deco_depth(int t) {
  for (int i = 1; i < s_nkeys; i++) {
    if (t < s_keys[i].t) {
      return prv_lerp(s_keys[i - 1].d, s_keys[i].d, t - s_keys[i - 1].t, s_keys[i].t - s_keys[i - 1].t);
    }
  }
  return 0;
}

// Where to hang at a given deco depth: the shallowest spot from the basin
// toward the cave throat that is deep enough (deep stops happen in the cavern).
static int prv_deco_x(const Cave *c, int depth) {
  const int from = c->basin_w * 55 / 100;
  for (int x = from; x < c->entrance + 400; x += 20) {
    if (cave_floor(c, x) - 12 > depth) return x;
  }
  return c->entrance;
}

// Keep a diver in open water between ceiling and floor.
static int prv_clamp_depth(const Cave *c, int x, int depth) {
  const int ce = cave_ceil(c, x);
  const int top = ce == CEIL_SKY ? 0 : ce + 8;
  const int bot = cave_floor(c, x) - 8;
  return depth < top ? top : (depth > bot ? bot : depth);
}

static bool prv_at_stop(int t, int *depth, int *remain) {
  for (int i = 1; i < s_nkeys; i++) {
    if (t >= s_keys[i - 1].t && t < s_keys[i].t) {
      if (s_keys[i - 1].d != s_keys[i].d || s_keys[i].d == 0) return false;
      *depth = s_keys[i].d;
      *remain = s_keys[i].t - t;
      return true;
    }
  }
  return false;
}

// ---------------------------------------------------------------- gas

static int prv_back_pressure(const Cave *c, int t) {
  // The exit uses a bit less than a third, so the team surfaces just above reserve.
  const int at_pick = c->stage ? 147 - 52 * (s_pick_t - T_TURN) / (T_EXIT - T_TURN) : 95;
  if (t < T_PEN) return prv_lerp(220, 214, t, T_PEN);
  if (t < T_TURN) {
    const int start = c->stage ? T_DROP : T_PEN;  // breathe the stage first
    return t < start ? 214 : prv_lerp(214, 147, t - start, T_TURN - start);  // thirds
  }
  if (t < T_EXIT) {
    const int end = c->stage ? s_pick_t : T_EXIT;
    return prv_lerp(147, at_pick, t - T_TURN, end - T_TURN);
  }
  return c->deco_gas ? at_pick : prv_lerp(at_pick, at_pick - 12, t - T_EXIT, T_SURF - T_EXIT);
}

static void prv_gas(DiveSnap *s, const Cave *c, int t) {
  s->gas = GAS_BACK;
  s->gas_label = c->gas;
  s->full = 220;
  s->pressure = prv_back_pressure(c, t);
  if (t >= T_SURF) return;
  if (c->stage && ((t >= T_PEN && t < T_DROP) || (t >= s_pick_t && t < T_EXIT))) {
    s->gas = GAS_STAGE;
    s->full = 200;
    s->pressure = t < T_DROP ? prv_lerp(200, 133, t - T_PEN, T_DROP - T_PEN)
                             : prv_lerp(133, 90, t - s_pick_t, T_EXIT - s_pick_t);
  }
  if (s_o2_t >= 0 && t >= s_o2_t) {
    s->gas = GAS_O2;
    s->gas_label = "O2";
    s->full = 200;
    s->pressure = prv_lerp(200, 150, t - s_o2_t, T_SURF - s_o2_t);
  } else if (s_ean_t >= 0 && t >= s_ean_t) {
    s->gas = GAS_EAN50;
    s->gas_label = "EAN50";
    s->full = 200;
    s->pressure = prv_lerp(200, 165, t - s_ean_t, (s_o2_t > 0 ? s_o2_t : T_SURF) - s_ean_t);
  }
}

// ---------------------------------------------------------------- status

static const char *const INCIDENT_TEXT[] = {
  [INC_SILT_OUT] = "SILT OUT! ON LINE",
  [INC_LIGHT_FAIL] = "PRIMARY FAILED!",
  [INC_AIR_SHARE] = "OUT OF GAS! SHARE",
  [INC_LOST_LINE] = "LINE LOST! SEARCH",
  [INC_ENTANGLE] = "TANGLED! CUTTING",
};

static void prv_status(DiveSnap *s, const Cave *c, int t, bool incident_now) {
  const int lx = s->divers[0].x;
  const char *msg = NULL;
  s->status_warn = false;
  int depth, remain;

  if (incident_now && !(c->incident == INC_AIR_SHARE && t > c->inc_start + 500)) {
    msg = INCIDENT_TEXT[c->incident];
    s->status_warn = true;
  } else if (t < 120) {
    msg = c->name;
  } else if (t < T_DESC) {
    msg = "BUBBLE CHECK";
  } else if (t < T_PEN) {
    msg = "PRIMARY TIE-IN";
  } else if (t < T_PEN + 100) {
    msg = c->stage ? "BREATHING STAGE" : "CAVERN ZONE";
  } else if (c->stage && t >= T_DROP && t < T_DROP + 100) {
    msg = "STAGES DROPPED";
  } else if (c->junction_x && t < T_EXIT && lx > c->junction_x - 60 && lx < c->junction_x + 60) {
    msg = t < T_TURN ? "JUMP + COOKIES" : "REELING IN JUMP";
  } else if (t >= T_TURN && t < T_TURN + 100) {
    msg = c->incident == INC_LIGHT_FAIL ? "EXIT ON BACKUPS" : "TURN! THIRDS";
  } else if (c->stage && t >= s_pick_t && t < s_pick_t + 100) {
    msg = "STAGE PICKUP";
  } else if (t >= T_EXIT - 200 && t < T_EXIT) {
    msg = "REEL IN PRIMARY";
  } else if (t >= T_EXIT && t < T_SURF) {
    if (s_ean_t >= 0 && t >= s_ean_t && t < s_ean_t + 80) {
      msg = "SWITCH EAN50 21m";
    } else if (s_o2_t >= 0 && t >= s_o2_t && t < s_o2_t + 80) {
      msg = "SWITCH O2 6m";
    } else if (prv_at_stop(t, &depth, &remain)) {
      snprintf(s->status, sizeof(s->status), "%s %dm  %d:%02d",
               depth == 50 ? "SAFETY" : (c->deco_gas ? "DECO" : "STOP"), depth / 10,
               remain / 100, (remain % 100) * 60 / 100);
      return;
    } else {
      msg = "ASCENT 9m/min";
    }
  } else if (t >= T_SURF) {
    snprintf(s->status, sizeof(s->status), "LOG %dm %d' OK", c->max_depth / 10, T_SURF / 100);
    return;
  }
  if (msg) {
    strncpy(s->status, msg, sizeof(s->status) - 1);
  } else {
    s->status[0] = '\0';
  }
}

// ---------------------------------------------------------------- snapshot

static int prv_dive_time(const SceneState *st) {
  int m = st->now.tm_min;
#ifdef DEBUG_MINUTE
  m = DEBUG_MINUTE;
#endif
  const int base = m * 100;
  // Live mode: the dive runs on the real seconds, so the team swims smoothly.
  if (st->anim_kind == ANIM_LIVE && st->anim_frame >= 0) {
    time_t now;
    uint16_t ms;
    time_ms(&now, &ms);
    const struct tm *lt = localtime(&now);
#ifndef DEBUG_MINUTE
    m = lt->tm_min;
#endif
    return m * 100 + (lt->tm_sec * 1000 + ms) / 600;
  }
  // The minute animation glides the team from last minute's position to now.
  if (st->anim_kind == ANIM_BUBBLES && st->anim_frame >= 0 && st->anim_frames > 0 && m > 0) {
    return base - 100 + 100 * (st->anim_frame + 1) / st->anim_frames;
  }
  return base;
}

static void prv_compute(DiveSnap *s, const Cave *c, int t, int battery, bool charging) {
  memset(s, 0, sizeof(*s));
  s->t = t;
  s->team = c->team;
  s->hose_a = s->hose_b = -1;

  const int basin_a = c->basin_w * 35 / 100, basin_b = c->basin_w * 55 / 100;
  const int entry_depth = cave_diver_depth(c, c->entrance);
  int lx, ld, dir = 1;
  if (t < T_DESC) {
    s->phase = DP_PREDIVE;
    lx = basin_a;
    ld = 3;
  } else if (t < T_PEN) {
    s->phase = DP_DESCENT;
    lx = prv_lerp(basin_a, c->entrance, t - T_DESC, T_PEN - T_DESC);
    ld = prv_lerp(3, entry_depth, t - T_DESC, T_PEN - T_DESC - 50);
  } else if (t < T_TURN) {
    s->phase = DP_PENETRATE;
    lx = prv_track_x(c, t);
    ld = cave_diver_depth(c, lx);
  } else if (t < T_EXIT) {
    s->phase = DP_EXIT;
    dir = -1;
    lx = prv_track_x(c, t);
    ld = cave_diver_depth(c, lx);
  } else if (t < T_SURF) {
    s->phase = DP_DECO;
    dir = -1;
    ld = prv_deco_depth(t);
    lx = prv_lerp(c->entrance, prv_deco_x(c, ld), t - T_EXIT, 150);
  } else {
    s->phase = DP_SURFACE;
    lx = basin_b;
    ld = 3;
  }

  const bool on_line = s->phase == DP_PENETRATE || s->phase == DP_EXIT;
  for (int i = 0; i < c->team; i++) {
    DiverPos *d = &s->divers[i];
    d->dir = dir;
    if (on_line) {
      d->x = lx - i * SPACING;  // spatial order stays; on exit the last diver in leads out
      d->depth = cave_diver_depth(c, d->x);
    } else {
      d->x = s->phase == DP_DECO ? lx + i * 30 : lx - i * 35;  // deco: spread toward deeper water
      d->depth = ld + (s->phase == DP_PREDIVE || s->phase == DP_SURFACE ? 0 : (i % 2) * 8);
      if (s->phase == DP_DECO || s->phase == DP_DESCENT) d->depth = prv_clamp_depth(c, d->x, d->depth);
      if (s->phase == DP_DECO && t > T_EXIT + 200) d->dir = (i % 2) ? 1 : -1;
    }
  }

  // Incidents
  const bool active = c->incident != INC_NONE && t >= c->inc_start && t < c->inc_start + c->inc_len;
  const int k = c->inc_diver;
  if (c->incident == INC_LIGHT_FAIL && t >= c->inc_start && t < T_SURF) s->divers[k].backup_light = true;
  if (active) {
    DiverPos *d = &s->divers[k];
    switch (c->incident) {
      case INC_AIR_SHARE: {
        // Out-of-gas diver goes first, breathing the donor's 2 m long hose.
        const DiverPos *donor = &s->divers[k - 1];
        d->x = donor->x + dir * 32;
        d->depth = prv_clamp_depth(c, d->x, donor->depth - 10);
        s->hose_a = k - 1;
        s->hose_b = k;
        break;
      }
      case INC_LOST_LINE: {
        const int32_t ang = TRIG_MAX_ANGLE * (t - c->inc_start) / 120;
        d->lost = true;
        d->x += sin_lookup(ang) * 25 / TRIG_MAX_RATIO;
        d->depth -= 22 + cos_lookup(ang) * 8 / TRIG_MAX_RATIO;
        break;
      }
      case INC_ENTANGLE: d->tangled = true; break;
      case INC_SILT_OUT: s->silt_cloud = true; break;
      default: break;
    }
  }
  // The watch battery is the leader's primary light battery.
  if (battery < 20 && !charging && t < T_SURF) s->divers[0].backup_light = true;

  int sx = 0, sd = 0;
  for (int i = 0; i < c->team; i++) {
    sx += s->divers[i].x;
    sd += s->divers[i].depth;
  }
  s->cam_x = sx / c->team;
  s->cam_depth = sd / c->team;

  s->stage_x = s_stage_x;
  s->stage_on_line = c->stage && t >= T_DROP && t < s_pick_t;
  s->stage_carried = c->stage && t < T_EXIT && !s->stage_on_line;
  s->primary_laid = t >= 300 && t < T_EXIT - 100;
  s->jump_laid = c->junction_x && on_line && lx >= c->junction_x;

  prv_gas(s, c, t);
  prv_status(s, c, t, active);
}

void dive_update(const SceneState *st) {
  uint32_t seed = ((uint32_t)st->now.tm_year * 400u + (uint32_t)st->now.tm_yday) * 24u + (uint32_t)st->now.tm_hour;
#ifdef DEBUG_SEED
  seed = DEBUG_SEED;
#endif
  if (seed != s_seed) {
    cave_generate(&g_cave, seed, DEBUG_CAVE, DEBUG_INCIDENT);
    prv_prepare(&g_cave);
    s_seed = seed;
  }
  prv_compute(&g_dive, &g_cave, prv_dive_time(st), st->battery_pct, st->charging);
}
