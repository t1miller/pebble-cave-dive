#include "cave.h"

#ifndef MIN
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#endif
#ifndef MAX
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#endif

static uint32_t s_rng;

static int prv_rand(int n) {
  s_rng = s_rng * 1103515245u + 12345u;
  return n > 0 ? (int)((s_rng >> 16) % (uint32_t)n) : 0;
}

// Per cave type. Depths/heights in half-metres, chances in percent.
typedef struct {
  uint8_t c_min, c_max;   // passage centre depth
  uint8_t h_min, h_max;   // passage height
  uint8_t basin;          // basin floor depth
  uint8_t decor, silt, squeeze;
  uint8_t pen_min, pen_max;  // penetration, tens of metres
} Params;

static const Params PARAMS[CAVE_TYPE_COUNT] = {
  [CAVE_CENOTE]    = {20, 44, 16, 28, 24, 60, 15, 5, 30, 45},
  [CAVE_SPRING]    = {56, 84, 16, 30, 12, 15, 35, 5, 45, 60},
  [CAVE_BLUEHOLE]  = {64, 96, 16, 34, 76, 40, 15, 0, 30, 40},
  [CAVE_SIDEMOUNT] = {14, 30, 8, 14, 16, 25, 60, 30, 25, 35},
  [CAVE_GRAND]     = {34, 64, 26, 52, 24, 70, 20, 0, 40, 55},
};

static const uint8_t INCIDENTS[CAVE_TYPE_COUNT][2] = {
  [CAVE_CENOTE]    = {INC_LOST_LINE, INC_SILT_OUT},
  [CAVE_SPRING]    = {INC_AIR_SHARE, INC_ENTANGLE},
  [CAVE_BLUEHOLE]  = {INC_LIGHT_FAIL, INC_AIR_SHARE},
  [CAVE_SIDEMOUNT] = {INC_SILT_OUT, INC_ENTANGLE},
  [CAVE_GRAND]     = {INC_LIGHT_FAIL, INC_LOST_LINE},
};

static const char *const CENOTE_SYL[] = {"YAX", "XUN", "CHA", "KAN", "TUN", "BAL",
                                         "NAH", "KIN", "ZAC", "UAY", "CHEN", "KOH"};
static const char *const SPRING_W[] = {"CYPRESS", "OTTER", "HERON", "OSPREY",
                                       "GATOR", "TURTLE", "MOSS", "SILVERLEAF"};
static const char *const HOLE_W[] = {"MANGROVE", "CONCH", "TARPON", "SPONGE",
                                     "LIGNUM", "FLAMINGO", "SNAPPER"};
static const char *const SUMP_W[] = {"KEYHOLE", "BADGER", "NARROWS", "WORMHOLE",
                                     "LETTERBOX", "CORKSCREW"};
static const char *const GRAND_W[] = {"CATEDRAL", "GIGANTE", "PALACIO", "COLUMNAS",
                                      "ESTRELLA", "CRISTAL"};

#define PICK(list) (list[prv_rand(ARRAY_LENGTH(list))])

static void prv_name(Cave *c) {
  switch (c->type) {
    case CAVE_CENOTE: {
      const char *a = PICK(CENOTE_SYL);
      const char *b = PICK(CENOTE_SYL);
      snprintf(c->name, sizeof(c->name), "CENOTE %s%s", a, b);
      break;
    }
    case CAVE_SPRING: snprintf(c->name, sizeof(c->name), "%s SPRING", PICK(SPRING_W)); break;
    case CAVE_BLUEHOLE: snprintf(c->name, sizeof(c->name), "%s BLUE HOLE", PICK(HOLE_W)); break;
    case CAVE_SIDEMOUNT: snprintf(c->name, sizeof(c->name), "%s SUMP", PICK(SUMP_W)); break;
    default: snprintf(c->name, sizeof(c->name), "SISTEMA %s", PICK(GRAND_W)); break;
  }
}

// ---------------------------------------------------------------- queries

// Small roughness so rock edges aren't perfectly smooth (-3..4 dm).
static int prv_rough(int x, int salt) {
  const uint32_t v = (uint32_t)((x >> 3) + salt * 7919) * 2654435761u;
  return (int)((v >> 28) & 7) - 3;
}

static int prv_lerp_hm(const Cave *c, const uint8_t *arr, int x) {
  if (x < 0) x = 0;
  const int i = x / SEG_DM, fr = x % SEG_DM;
  if (i >= c->nsegs - 1) return arr[c->nsegs - 1] * 5;
  return (arr[i] * (SEG_DM - fr) + arr[i + 1] * fr) * 5 / SEG_DM;
}

// Smooth ceiling: open sky over the basin, then the entrance overhang slopes down.
static int prv_ceil_smooth(const Cave *c, int x) {
  if (x < 0) x = 0;
  int i = x / SEG_DM, fr = x % SEG_DM;
  if (i >= c->nsegs - 1) return c->ceil[c->nsegs - 1] * 5;
  const int a = c->ceil[i], b = c->ceil[i + 1];
  if (b == 0) return CEIL_SKY;
  if (a == 0) {
    const int start = SEG_DM - 30;
    return fr < start ? CEIL_SKY : b * 5 * (fr - start) / 30;
  }
  return (a * (SEG_DM - fr) + b * fr) * 5 / SEG_DM;
}

int cave_ceil(const Cave *c, int x) {
  const int ce = prv_ceil_smooth(c, x);
  return ce == CEIL_SKY ? ce : MAX(0, ce + prv_rough(x, 1));
}

int cave_floor(const Cave *c, int x) {
  return prv_lerp_hm(c, c->floor, x) + prv_rough(x, 2) * 2;
}

int cave_flags(const Cave *c, int x) {
  const int i = x / SEG_DM;
  return (x < 0 || i >= c->nsegs) ? 0 : c->flags[i];
}

int cave_line(const Cave *c, int x) {
  if (x < c->entrance) x = c->entrance;
  int ce = prv_ceil_smooth(c, x);
  if (ce == CEIL_SKY) ce = 0;
  const int fl = prv_lerp_hm(c, c->floor, x);
  return fl - MAX(8, (fl - ce) / 4);
}

int cave_diver_depth(const Cave *c, int x) {
  if (x < c->entrance) x = c->entrance;
  int ce = prv_ceil_smooth(c, x);
  if (ce == CEIL_SKY) ce = 0;
  const int fl = prv_lerp_hm(c, c->floor, x);
  int d = cave_line(c, x) - 14;  // swim a little above the line
  if (d < ce + 10) d = ce + 10;
  if (d > fl - 6) d = fl - 6;
  return d;
}

// ---------------------------------------------------------------- generation

void cave_generate(Cave *c, uint32_t seed, int force_type, int force_incident) {
  memset(c, 0, sizeof(*c));
  c->seed = seed;
  s_rng = seed * 2654435761u + 0x9E3779B9u;
  prv_rand(1);

  const int type_roll = prv_rand(CAVE_TYPE_COUNT);
  c->type = (CaveType)(force_type >= 0 ? force_type % CAVE_TYPE_COUNT : type_roll);
  const Params *p = &PARAMS[c->type];
  prv_name(c);

  const int nb = c->type == CAVE_BLUEHOLE ? 2 : 3;  // basin samples
  c->basin_w = nb * SEG_DM;
  c->entrance = c->basin_w + 40;
  c->land = 40 + prv_rand(30);
  c->pen_len = (p->pen_min + prv_rand(p->pen_max - p->pen_min + 1)) * 100;
  c->nsegs = MIN(MAX_SEGS, (c->entrance + c->pen_len) / SEG_DM + 5);
  c->daylight = c->basin_w + 250;
  c->team = 2 + prv_rand(2);

  // Basin: open to the sky, floor sloping down toward the entrance.
  for (int i = 0; i < nb; i++) {
    c->floor[i] = p->basin * (60 + 40 * (i + 1) / nb) / 100;
  }

  // Entrance: a wide overhang (cenote style) or a vent at the basin bottom.
  const bool vent = c->type == CAVE_SPRING || c->type == CAVE_BLUEHOLE;
  int ceil = vent ? p->basin - 3 : 4 + prv_rand(4);
  int h = vent ? 12 + prv_rand(6) : p->basin - ceil + 6 + prv_rand(8);
  int room = 0;
  for (int i = nb; i < c->nsegs; i++) {
    uint8_t fl = 0;
    if (i > nb) {
      int center = ceil + h / 2;
      const int target = p->c_min + prv_rand(p->c_max - p->c_min + 1);
      const int max_step = (vent && i < nb + 4) ? 12 : 4;  // steep throat, then meander
      center += MAX(-max_step, MIN(max_step, target - center));
      h = p->h_min + prv_rand(p->h_max - p->h_min + 1);
      if (room > 0) {
        h = MIN(h * 3 / 2 + 6, 70);
        room--;
        fl |= SEG_ROOM;
      } else if (prv_rand(100) < 12) {
        room = 1 + prv_rand(3);
      }
      if (prv_rand(100) < p->squeeze) {
        h = 5;
        fl |= SEG_RESTRICT;
      }
      if (prv_rand(100) < p->decor || ((fl & SEG_ROOM) && p->decor > 30)) fl |= SEG_DECOR;
      if (prv_rand(100) < p->silt) fl |= SEG_SILT;
      ceil = MAX(3, center - h / 2);
    }
    c->ceil[i] = ceil;
    c->floor[i] = MIN(250, ceil + h);
    c->flags[i] = fl;
  }

  // A gap in the line partway in, bridged with a jump spool.
  const int segs_in = c->pen_len / SEG_DM;
  if (prv_rand(100) < 60 && segs_in > 6) {
    const int seg = nb + segs_in * (35 + prv_rand(30)) / 100;
    c->junction_x = seg * SEG_DM + 50;
  }

  c->tannic = c->flow = c->type == CAVE_SPRING;
  c->sidemount = c->type == CAVE_SIDEMOUNT;
  if (c->type == CAVE_CENOTE) c->halocline = 110 + prv_rand(40);
  if (c->type == CAVE_BLUEHOLE) c->h2s = 200 + prv_rand(60);

  // Plan the gas from the deepest point of the planned penetration.
  for (int x = c->entrance; x <= c->entrance + c->pen_len; x += 50) {
    c->max_depth = MAX(c->max_depth, cave_diver_depth(c, x));
  }
  c->gas = c->max_depth <= 300 ? "EAN32" : c->max_depth <= 400 ? "TX30/30"
         : c->max_depth <= 500 ? "TX21/35" : "TX18/45";
  c->stage = c->pen_len >= 4500;
  c->deco_gas = c->max_depth > 300;

  // About one dive in three has an incident.
  const int roll = prv_rand(3), which = prv_rand(2);
  c->incident = force_incident >= 0 ? (Incident)force_incident
              : roll == 0 ? (Incident)INCIDENTS[c->type][which] : INC_NONE;
  const int jitter = force_incident >= 0 ? 0 : prv_rand(600);  // forced (testing): fixed start
  switch (c->incident) {
    case INC_SILT_OUT: c->inc_start = 3000 + jitter; c->inc_len = 300; break;
    case INC_LIGHT_FAIL: c->inc_start = 2000 + jitter / 2; c->inc_len = 2500 - c->inc_start; break;
    case INC_AIR_SHARE: c->inc_start = 2800 + jitter; c->inc_len = 4500 - c->inc_start; break;
    case INC_LOST_LINE: c->inc_start = 1200 + jitter; c->inc_len = 200; break;
    case INC_ENTANGLE: c->inc_start = 3000 + jitter; c->inc_len = 200; break;
    default: break;
  }
  c->inc_diver = 1 + prv_rand(c->team - 1);
}
