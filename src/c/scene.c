// The cave view: a scrolling cross-section that follows the dive team.
// World units are decimetres; 1 m = 4 px on a 144 px wide screen.
#include "scene.h"
#include "cave.h"
#include "dive.h"
#include "layout.h"
#include "palette.h"
#include "state.h"

#ifndef MIN
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#endif
#ifndef MAX
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#endif

#define STRATA PBL_IF_COLOR_ELSE(4, 3)

// The original Pebble has 24 KB for everything: skip a few extras there.
#if defined(PBL_PLATFORM_APLITE)
#define EXTRAS 0
#else
#define EXTRAS 1
#endif
#define NONE (-32000)

static Layer *s_layer;
static int s_cam_x, s_top, s_W, s_H;

#define PX(dm) ((dm) * s_W / 360)

static int prv_sx(int x) { return s_W / 2 + PX(x - s_cam_x); }
static int prv_sy(int d) { return PX(d - s_top); }
static int prv_wx(int px) { return s_cam_x + (px - s_W / 2) * 360 / s_W; }
static int prv_wd(int py) { return s_top + py * 360 / s_W; }

// ---------------------------------------------------------------- helpers

static uint32_t s_rng;
static void prv_seed(uint32_t seed) { s_rng = seed * 2654435761u + 0x9E3779B9u; }
static int prv_rand(int n) {
  s_rng = s_rng * 1103515245u + 12345u;
  return n > 0 ? (int)((s_rng >> 16) % (uint32_t)n) : 0;
}
static uint32_t prv_hash(int a, int b) {
  uint32_t v = (uint32_t)a * 73856093u ^ (uint32_t)b * 19349663u;
  v ^= v >> 13;
  v *= 0x5bd1e995u;
  return v ^ (v >> 15);
}

static bool prv_flicking(const SceneState *st) {
  return st->anim_kind == ANIM_LIVE && st->anim_frame >= 0 && st->anim_frame < FLICK_FRAMES;
}

static bool prv_live(const SceneState *st) {
  return st->anim_kind == ANIM_LIVE && st->anim_frame >= 0;
}

// A sine wave over the flick animation: `half_turns` humps, peak `amp` px.
static int prv_flick_wave(const SceneState *st, int half_turns, int amp) {
  if (!prv_flicking(st)) return 0;
  const int32_t ang = TRIG_MAX_ANGLE / 2 * half_turns * st->anim_frame / FLICK_FRAMES;
  return sin_lookup(ang) * amp / TRIG_MAX_RATIO;
}

static void prv_vline(GContext *ctx, int x, int y0, int y1) {
  if (y0 < 0) y0 = 0;
  if (y1 > s_H - 1) y1 = s_H - 1;
  if (y1 >= y0) graphics_draw_line(ctx, GPoint(x, y0), GPoint(x, y1));
}

static void prv_fill_poly(GContext *ctx, GPoint *pts, int n) {
  GPath path = {.num_points = (uint32_t)n, .points = pts, .rotation = 0, .offset = GPointZero};
  gpath_draw_filled(ctx, &path);
}

// Single pixels every `step` px: B&W stand-in for translucent light.
static void prv_dotted_line(GContext *ctx, GPoint a, GPoint b, int step) {
  const int dx = b.x - a.x, dy = b.y - a.y;
  const int adx = dx < 0 ? -dx : dx, ady = dy < 0 ? -dy : dy;
  const int len = adx > ady ? adx : ady;
  if (len == 0) return;
  for (int i = 0; i <= len; i += step) {
    graphics_draw_pixel(ctx, GPoint(a.x + dx * i / len, a.y + dy * i / len));
  }
}

// A rect between two x offsets from cx, mirrored when the diver faces left.
static GRect prv_mrect(int cx, int dir, int dx0, int dx1, int y, int h) {
  int a = cx + dir * dx0, b = cx + dir * dx1;
  if (a > b) {
    const int t = a;
    a = b;
    b = t;
  }
  return GRect(a, y, b - a, h);
}

// ---------------------------------------------------------------- rock + water

static void prv_draw_rock_bg(GContext *ctx, const Palette *p) {
  graphics_context_set_fill_color(ctx, p->rock);
  graphics_fill_rect(ctx, GRect(0, 0, s_W, s_H), 0, GCornerNone);
  // Broken strata lines anchored to the world, so they scroll with the cave.
  graphics_context_set_stroke_color(ctx, p->rock_dark);
  const int off = PX(s_top);
  const int cam = PX(s_cam_x) - s_W / 2;
  for (int y = ((-off) % STRATA + STRATA) % STRATA; y < s_H; y += STRATA) {
    const int row = (y + off) / STRATA;
    for (int x = -(((cam % 16) + 16) % 16); x < s_W; x += 16) {
      const int len = 5 + (int)(prv_hash(row, (x + cam) >> 4) % 12);
      graphics_draw_line(ctx, GPoint(x, y), GPoint(x + len, y));
    }
  }
}

static GColor prv_water(const Palette *p, const Cave *c, bool lit, int d) {
  if (lit) {
    if (c->tannic && d < 90) return p->tannic;
    if (c->halocline && d >= c->halocline) return p->water_halo;
    return d < 80 ? p->water_hi : (d < 200 ? p->water_mid : p->water_deep);
  }
  return (c->halocline && d >= c->halocline) ? p->water_cave2 : p->water_cave;
}

static void prv_water_column(GContext *ctx, const Palette *p, const Cave *c, int px, bool lit, int d0, int d1) {
  const int cuts[4] = {80, 90, 200, c->halocline};
  int a = d0;
  while (a < d1) {
    int b = d1;
    for (int k = 0; k < 4; k++) {
      if (cuts[k] > a && cuts[k] < b) b = cuts[k];
    }
    graphics_context_set_stroke_color(ctx, prv_water(p, c, lit, a));
    prv_vline(ctx, px, prv_sy(a), prv_sy(b));
    a = b;
  }
}

// Sky, water and rock edges, one screen column at a time.
static void prv_draw_world(GContext *ctx, const Palette *p, const Cave *c, const SceneState *st, bool flash) {
  const int land_y = prv_sy(-c->land), surf_y = prv_sy(0);
  const GColor sky = flash ? GColorWhite : p->sky;
  const int shimmer = st->minute_of_day + MAX(0, st->anim_frame);
  int prev_ce = NONE, prev_fl = NONE;
  bool prev_wall = true;

  for (int px = 0; px < s_W; px++) {
    const int x = prv_wx(px);
    if (x < 0) {  // solid rock behind the basin
      graphics_context_set_stroke_color(ctx, sky);
      prv_vline(ctx, px, 0, land_y - 1);
      graphics_context_set_stroke_color(ctx, p->ground);
      prv_vline(ctx, px, land_y, land_y + S(1));
      prev_ce = prev_fl = NONE;
      prev_wall = true;
      continue;
    }
    const int ce = cave_ceil(c, x), fl = cave_floor(c, x);
    const bool open = ce == CEIL_SKY;
    const int top_d = open ? 0 : ce;
    const int fl_y = prv_sy(fl);

    graphics_context_set_stroke_color(ctx, sky);
    prv_vline(ctx, px, 0, (open ? surf_y : land_y) - 1);
    if (!open) {
      graphics_context_set_stroke_color(ctx, p->ground);
      prv_vline(ctx, px, land_y, land_y + S(1));
    }

    // Daylight fades out (dithered) past the cavern zone.
    const int fade = x - c->daylight;
    const bool lit = fade < 0 || (fade < 80 && px % (fade < 40 ? 2 : 4) == 0);
    prv_water_column(ctx, p, c, px, lit, top_d, fl);

    // Hydrogen sulfide: a hazy purple band in blue holes.
    if (c->h2s && c->h2s + 30 > top_d && c->h2s < fl) {
      graphics_context_set_stroke_color(ctx, p->h2s);
      const int y1 = prv_sy(MIN(c->h2s + 30, fl));
      for (int y = prv_sy(MAX(c->h2s, top_d)); y < y1; y++) {
        if ((y + px) % 3 == 0) graphics_draw_pixel(ctx, GPoint(px, y));
      }
    }
    // Halocline: a shimmering boundary where fresh water sits on salt.
    if (c->halocline && c->halocline > top_d && c->halocline < fl && (px + shimmer) % 5 < 3) {
      graphics_context_set_stroke_color(ctx, p->surface);
      graphics_draw_pixel(ctx, GPoint(px, prv_sy(c->halocline) + ((px / 7 + shimmer) & 1)));
    }
    // Soft silt and clay on the floor
    if (cave_flags(c, x) & SEG_SILT) {
      graphics_context_set_stroke_color(ctx, p->silt_floor);
      prv_vline(ctx, px, fl_y - S(1), fl_y - 1);
    }

    // Rock edges
    graphics_context_set_stroke_color(ctx, p->rock_edge);
    if (prev_wall) prv_vline(ctx, px, open ? surf_y : land_y, fl_y);
    if (!open) {
      const int ce_y = prv_sy(ce);
      graphics_draw_line(ctx, GPoint(px - 1, prev_ce == NONE ? ce_y : prev_ce), GPoint(px, ce_y));
      prev_ce = ce_y;
    } else {
      prev_ce = NONE;
    }
    graphics_draw_line(ctx, GPoint(px - 1, prev_fl == NONE ? fl_y : prev_fl), GPoint(px, fl_y));
    prev_fl = fl_y;
    prev_wall = false;
  }
}

// ---------------------------------------------------------------- sky + land

static void prv_draw_moon(GContext *ctx, const Palette *p, GColor sky, GPoint c, uint8_t phase) {
  const int r = S(3) + 1;
  graphics_context_set_fill_color(ctx, p->moon);
  graphics_fill_circle(ctx, c, r);
  const int span = 2 * r + 2;
  const int off = phase < 128 ? -span * phase / 128 : span * (256 - phase) / 128;
  graphics_context_set_fill_color(ctx, sky);
  graphics_fill_circle(ctx, GPoint(c.x + off, c.y), r);
  if (phase < 16 || phase > 240) {
    graphics_context_set_stroke_color(ctx, p->moon);
    graphics_draw_circle(ctx, c, r);
  }
}

static void prv_draw_cloud(GContext *ctx, const Palette *p, GPoint c) {
  const int r = S(3);
  const GPoint pts[3] = {GPoint(c.x - S(4), c.y + 1), GPoint(c.x, c.y - S(1)), GPoint(c.x + S(4), c.y + 1)};
  graphics_context_set_fill_color(ctx, p->cloud_edge);
  for (int i = 0; i < 3; i++) graphics_fill_circle(ctx, pts[i], r + (i == 1) + 1);
  graphics_context_set_fill_color(ctx, p->cloud);
  for (int i = 0; i < 3; i++) graphics_fill_circle(ctx, pts[i], r + (i == 1));
}

static bool prv_is_sky(const Cave *c, int px, int py, int land_y, int surf_y) {
  if (py < land_y) return true;
  return py < surf_y && cave_ceil(c, prv_wx(px)) == CEIL_SKY;
}

static void prv_draw_sky(GContext *ctx, const Palette *p, const SceneState *st, const Cave *c, bool flash) {
  const int land_y = prv_sy(-c->land), surf_y = prv_sy(0);
  if (surf_y <= 0) return;
  const bool night = st->phase == PHASE_NIGHT;
  const Weather wx = st->weather;
  const bool clear_ish = !weather_is_overcast(wx);

  if (land_y > S(12)) {
    if (night && clear_ish && !flash) {
      prv_seed(st->now.tm_yday + 11);
      graphics_context_set_stroke_color(ctx, p->star);
      for (int i = 0; i < 9; i++) graphics_draw_pixel(ctx, GPoint(prv_rand(s_W), prv_rand(land_y - S(3))));
    }
    if (clear_ish || wx == WX_PARTLY) {
      const int f = st->sun_frac;
      const int off = f > 500 ? f - 500 : 500 - f;
      const GPoint c0 = GPoint(S(12) + (s_W - S(24)) * f / 1000, land_y / 2 - S(2) + S(4) * off / 500);
      if (night) {
        prv_draw_moon(ctx, p, flash ? GColorWhite : p->sky, c0, st->moon_phase);
      } else {
        graphics_context_set_fill_color(ctx, p->sun);
        graphics_fill_circle(ctx, c0, S(4));
      }
    }
    const int clouds = weather_cloud_count(wx);
    for (int i = 0; i < clouds; i++) {
      const int travel = s_W + S(24);
      const int x = (st->minute_of_day * S(2) + i * travel * 2 / 5) % travel - S(12);
      prv_draw_cloud(ctx, p, GPoint(x, MIN(S(5) + i * S(4), land_y - S(4))));
    }
  }

  if (weather_is_wet(wx) || wx == WX_SNOW) {
    prv_seed(st->minute_of_day * 3 + 1);
    graphics_context_set_stroke_color(ctx, p->precip);
    graphics_context_set_fill_color(ctx, p->precip);
    const int drop = st->anim_frame > 0 ? (st->anim_frame % 3) * S(2) : 0;
    for (int i = 0; i < (wx == WX_DRIZZLE ? 10 : 22); i++) {
      const int x = prv_rand(s_W), y = prv_rand(surf_y) + drop;
      if (!prv_is_sky(c, x, y, land_y, surf_y)) continue;
      if (wx == WX_SNOW) {
        graphics_fill_rect(ctx, GRect(x, y, S(1) + 1, S(1) + 1), 0, GCornerNone);
      } else {
        graphics_draw_line(ctx, GPoint(x, y), GPoint(x - S(1), y + S(3)));
      }
    }
  }
  if (EXTRAS && wx == WX_FOG) {
    graphics_context_set_stroke_color(ctx, PBL_IF_COLOR_ELSE(GColorWhite, p->precip));
    for (int y = 1; y < MIN(surf_y + S(4), s_H); y += 3) {
      for (int x = y % 2; x < s_W; x += 3) {
        if (y >= surf_y || prv_is_sky(c, x, y, land_y, surf_y)) graphics_draw_pixel(ctx, GPoint(x, y));
      }
    }
  }
  if (flash && land_y > S(12)) {
    const int x = s_W * 2 / 3;
    GPoint bolt[] = {GPoint(x, 0), GPoint(x - S(4), land_y / 2), GPoint(x + S(1), land_y / 2), GPoint(x - S(3), land_y)};
    graphics_context_set_stroke_color(ctx, p->bolt);
    graphics_context_set_stroke_width(ctx, 2);
    for (int i = 0; i < 3; i++) graphics_draw_line(ctx, bolt[i], bolt[i + 1]);
    graphics_context_set_stroke_width(ctx, 1);
  }
}

static void prv_draw_land(GContext *ctx, const Palette *p, const Cave *c) {
  const int land_y = prv_sy(-c->land);
  if (land_y < S(8) || land_y > s_H) return;
  const int xs[] = {-90, -25, c->basin_w + 25, c->basin_w + 120, c->basin_w + 260, c->basin_w + 400};
  const bool palm = c->type == CAVE_CENOTE || c->type == CAVE_BLUEHOLE || c->type == CAVE_GRAND;
  for (int i = 0; i < (int)ARRAY_LENGTH(xs); i++) {
    const int px = prv_sx(xs[i]);
    if (px < -S(10) || px > s_W + S(10)) continue;
    const GPoint top = GPoint(px + (palm ? S(2) : 0), land_y - S(12));
    graphics_context_set_stroke_color(ctx, p->trunk);
    graphics_draw_line(ctx, GPoint(px, land_y), top);
    graphics_context_set_stroke_color(ctx, p->canopy);
    graphics_context_set_fill_color(ctx, p->canopy);
    if (palm) {
      for (int k = -1; k <= 1; k += 2) {
        graphics_draw_line(ctx, top, GPoint(top.x + k * S(6), top.y + S(3)));
        graphics_draw_line(ctx, top, GPoint(top.x + k * S(5), top.y - S(2)));
      }
    } else {
      GPoint tri[3] = {GPoint(px - S(5), land_y - S(3)), GPoint(px + S(5), land_y - S(3)), GPoint(px, land_y - S(16))};
      prv_fill_poly(ctx, tri, 3);
    }
  }
}

// The open-water basin: surface dressing, light shafts and fish.
static void prv_draw_basin(GContext *ctx, const Palette *p, const SceneState *st, const Cave *c) {
  const int surf_y = prv_sy(0);
  if (surf_y > s_H || surf_y < -S(60)) return;
  const int l = prv_sx(0), r = prv_sx(c->basin_w - 30), w = r - l;
  if (r < 0 || l > s_W) return;

  if (st->phase != PHASE_NIGHT && !weather_is_overcast(st->weather)) {
    const int slant = (500 - st->sun_frac) * S(30) / 500;
    graphics_context_set_fill_color(ctx, p->shaft);
    graphics_context_set_stroke_color(ctx, p->shaft);
    for (int i = 0; i < 3; i++) {
      const int x0 = l + w * (2 * i + 1) / 6;
      const int by = prv_sy(cave_floor(c, prv_wx(x0))) - S(2);
      const int bx = x0 + slant, bw = S(5) + i * S(2);
      if (PALETTE_DOTTED_FX) {
        prv_dotted_line(ctx, GPoint(x0, surf_y + 1), GPoint(bx, by), 4);
      } else {
        GPoint pts[4] = {GPoint(x0 - S(2), surf_y), GPoint(x0 + S(2), surf_y), GPoint(bx + bw, by), GPoint(bx - bw, by)};
        prv_fill_poly(ctx, pts, 4);
      }
    }
  }

  graphics_context_set_stroke_color(ctx, p->surface);
  graphics_draw_line(ctx, GPoint(l, surf_y), GPoint(r, surf_y));
  prv_seed(st->now.tm_yday * 5 + 2);
  if (st->freezing) {
    graphics_context_set_fill_color(ctx, p->ice);
    graphics_fill_rect(ctx, GRect(l, surf_y - S(1), w, S(3) + 1), 0, GCornerNone);
  } else if (st->season == SEASON_FALL) {
    graphics_context_set_fill_color(ctx, PBL_IF_COLOR_ELSE(GColorOrange, GColorWhite));
    for (int i = 0; i < 5; i++) graphics_fill_rect(ctx, GRect(l + prv_rand(w), surf_y - S(1), S(2), S(1) + 1), 0, GCornerNone);
  } else if (st->season != SEASON_WINTER && (c->type == CAVE_CENOTE || c->type == CAVE_SPRING)) {
    for (int i = 0; i < 2; i++) {
      const int x = l + w * (1 + 2 * i) / 4;
      graphics_context_set_fill_color(ctx, p->lily);
      graphics_fill_rect(ctx, GRect(x - S(3), surf_y - S(1), S(6), S(2)), S(1), GCornersAll);
      if (i == 0 && st->season == SEASON_SPRING) {
        graphics_context_set_fill_color(ctx, p->flower);
        graphics_fill_rect(ctx, GRect(x, surf_y - S(3), S(2), S(2)), 0, GCornerNone);
      }
    }
  }
  if (weather_is_wet(st->weather)) {
    graphics_context_set_stroke_color(ctx, p->surface);
    for (int i = 0; i < 3; i++) {
      const int x = l + prv_rand(w);
      graphics_draw_line(ctx, GPoint(x, surf_y + S(2)), GPoint(x + S(4), surf_y + S(2)));
    }
  }

  // Fish in the daylit basin
  if (st->phase != PHASE_NIGHT && !st->freezing) {
    graphics_context_set_fill_color(ctx, p->fish);
    for (int i = 0; i < (st->season == SEASON_SUMMER ? 3 : 2); i++) {
      bool right = prv_rand(2);
      int x = l + S(6) + prv_rand(MAX(1, w - S(12)));
      const int y = surf_y + S(6) + prv_rand(MAX(1, prv_sy(c->floor[0] * 5) - surf_y - S(10)));
      if (prv_live(st)) {  // scattered by the flick, then they keep swimming off
        x += (right ? 1 : -1) * (MIN(st->anim_frame, FLICK_FRAMES) * S(3) + MAX(0, st->anim_frame - FLICK_FRAMES) * S(1) / 2);
      }
      graphics_fill_rect(ctx, GRect(x - S(2), y - S(1), S(4), S(2)), S(1), GCornersAll);
      const int t = right ? x - S(2) : x + S(2), d = right ? -S(2) : S(2);
      GPoint tail[3] = {GPoint(t, y), GPoint(t + d, y - S(1) - 1), GPoint(t + d, y + S(1) + 1)};
      prv_fill_poly(ctx, tail, 3);
    }
  }

  if (EXTRAS && st->holiday == HOLIDAY_NEWYEAR) {
#if defined(PBL_COLOR)
    const GColor conf[] = {GColorRed, GColorYellow, GColorGreen, GColorMagenta, GColorCyan};
#endif
    prv_seed(st->minute_of_day + 2026);
    for (int i = 0; i < 20; i++) {
      graphics_context_set_fill_color(ctx, PBL_IF_COLOR_ELSE(conf[i % 5], GColorWhite));
      graphics_fill_rect(ctx, GRect(l + prv_rand(w), surf_y + S(2) + prv_rand(S(40)), S(2), S(2)), 0, GCornerNone);
    }
  }
}

// ---------------------------------------------------------------- cave dressing

static void prv_draw_speleothems(GContext *ctx, const Palette *p, const Cave *c) {
  const int x0 = MAX(c->basin_w, prv_wx(0) - 40), x1 = prv_wx(s_W) + 40;
  graphics_context_set_fill_color(ctx, p->speleo);
  for (int x = x0 - x0 % 25; x < x1; x += 25) {
    if (!(cave_flags(c, x) & SEG_DECOR)) continue;
    const uint32_t h = prv_hash(x, 77);
    const int kind = h % 8;
    if (kind >= 6) continue;
    const int ce = cave_ceil(c, x);
    if (ce == CEIL_SKY) continue;
    const int px = prv_sx(x), top = prv_sy(ce), bot = prv_sy(cave_floor(c, x));
    const int gap = bot - top;
    const int len = MIN(PX(8 + (int)((h >> 8) % 22)), gap * 2 / 3);
    const int hw = S(1) + (int)((h >> 16) % 2);
    if (kind == 5 && gap < S(30)) {  // column: stalactite and stalagmite grown together
      graphics_fill_rect(ctx, GRect(px - hw / 2, top, hw + 1, gap), 0, GCornerNone);
      GPoint a[3] = {GPoint(px - hw - 1, top), GPoint(px + hw + 1, top), GPoint(px, top + gap / 3)};
      GPoint b[3] = {GPoint(px - hw - 2, bot), GPoint(px + hw + 2, bot), GPoint(px, bot - gap / 3)};
      prv_fill_poly(ctx, a, 3);
      prv_fill_poly(ctx, b, 3);
    } else if (kind < 3) {
      GPoint t[3] = {GPoint(px - hw, top), GPoint(px + hw, top), GPoint(px, top + len)};
      prv_fill_poly(ctx, t, 3);
    } else {
      GPoint t[3] = {GPoint(px - hw - 1, bot), GPoint(px + hw + 1, bot), GPoint(px, bot - len * 2 / 3)};
      prv_fill_poly(ctx, t, 3);
    }
  }
}

static GPoint prv_line_pt(const Cave *c, int x) {
  return GPoint(prv_sx(x), prv_sy(cave_line(c, x)));
}

static void prv_draw_lines(GContext *ctx, const Palette *p, const SceneState *st, const Cave *c, const DiveSnap *d) {
  const int x0 = prv_wx(0) - 60, x1 = prv_wx(s_W) + 60;
  const int end = (c->nsegs - 1) * SEG_DM;

  // Primary reel: from an open-water tie-off in the basin to the mainline.
  if (d->primary_laid) {
    const GPoint a = GPoint(prv_sx(c->basin_w * 70 / 100), prv_sy(30));
    graphics_context_set_stroke_color(ctx, p->line);
    graphics_draw_line(ctx, a, prv_line_pt(c, c->entrance));
    graphics_context_set_fill_color(ctx, p->rock_edge);
    graphics_fill_circle(ctx, a, S(1));
  }

  // Permanent mainline, tied off every 10 m; a gap bridged by a jump spool.
  bool has_prev = false;
  GPoint prev = GPointZero;
  int start = c->entrance;
  if (x0 > start) start = x0 - (x0 - c->entrance) % 50;
  for (int x = start; x <= MIN(x1, end); x += 50) {
    const GPoint pt = prv_line_pt(c, x);
    if (has_prev) {
      const bool gap = c->junction_x && x - 50 <= c->junction_x && x > c->junction_x;
      if (!gap) {
        graphics_context_set_stroke_color(ctx, p->line);
        graphics_draw_line(ctx, prev, pt);
      } else if (d->jump_laid) {
        graphics_context_set_stroke_color(ctx, p->jump);
        prv_dotted_line(ctx, prev, pt, 2);
      }
    }
    if ((x - c->entrance) % 100 == 0) {
      graphics_context_set_fill_color(ctx, p->rock_edge);
      graphics_fill_circle(ctx, GPoint(pt.x, pt.y + 1), 1);
    }
    prev = pt;
    has_prev = true;
  }

  // Line arrows every 30 m, all pointing to the way out.
  graphics_context_set_fill_color(ctx, p->marker);
  for (int x = c->entrance + 150; x <= MIN(x1, end); x += 300) {
    if (x < x0) continue;
    const GPoint pt = prv_line_pt(c, x);
    GPoint arrow[3] = {GPoint(pt.x - S(3), pt.y), GPoint(pt.x + S(2), pt.y - S(2)), GPoint(pt.x + S(2), pt.y + S(2))};
    prv_fill_poly(ctx, arrow, 3);
  }

  // Cookies (personal markers) left at the jump, one per diver.
  if (d->jump_laid) {
    graphics_context_set_fill_color(ctx, p->cookie);
    for (int i = 0; i < c->team; i++) {
      const GPoint pt = prv_line_pt(c, c->junction_x - 15 - i * 8);
      graphics_fill_circle(ctx, GPoint(pt.x, pt.y - 1), S(1));
    }
  }

  // "Go no farther" warning sign at the start of the cave.
  {
    const GPoint pt = prv_line_pt(c, c->entrance + 80);
    if (pt.x > -S(10) && pt.x < s_W + S(10)) {
      graphics_context_set_stroke_color(ctx, p->line);
      graphics_draw_line(ctx, pt, GPoint(pt.x, pt.y - S(5)));
      graphics_context_set_fill_color(ctx, p->sign);
      graphics_fill_rect(ctx, GRect(pt.x - S(3), pt.y - S(10), S(6), S(5)), 0, GCornerNone);
      graphics_context_set_fill_color(ctx, GColorBlack);
      graphics_fill_rect(ctx, GRect(pt.x - S(1), pt.y - S(9), S(2), S(2)), 0, GCornerNone);
    }
  }

  // Stage cylinders clipped to the line, waiting for the exit.
  if (d->stage_on_line) {
    graphics_context_set_fill_color(ctx, p->stage);
    for (int i = 0; i < c->team; i++) {
      const GPoint pt = prv_line_pt(c, d->stage_x - i * 12);
      graphics_fill_rect(ctx, GRect(pt.x - S(4), pt.y + 1, S(8), S(2) + 1), 1, GCornersAll);
    }
  }

  // Holiday lights strung along the first stretch of line
  if (EXTRAS && st->holiday == HOLIDAY_XMAS) {
#if defined(PBL_COLOR)
    const GColor bulbs[] = {GColorRed, GColorGreen, GColorYellow, GColorPictonBlue};
#endif
    const int on = MAX(0, st->anim_frame) % 2;
    for (int x = c->entrance, i = 0; x < c->entrance + 500; x += 25, i++) {
      if (x < x0 || x > x1) continue;
      const GPoint pt = prv_line_pt(c, x);
#if defined(PBL_COLOR)
      graphics_context_set_fill_color(ctx, bulbs[(i + on) % 4]);
#else
      if ((i + on) % 2) continue;
      graphics_context_set_fill_color(ctx, GColorWhite);
#endif
      graphics_fill_circle(ctx, GPoint(pt.x, pt.y + S(1) + 1), S(1));
    }
  }
}

static void prv_draw_particles(GContext *ctx, const Palette *p, const SceneState *st, const Cave *c) {
  prv_seed(st->minute_of_day * 7 + 3);
  const int frame = MAX(0, st->anim_frame);
  graphics_context_set_stroke_color(ctx, c->flow ? p->particle : p->silt);
  for (int i = 0; i < 20; i++) {
    int px = prv_rand(s_W);
    const int py = prv_rand(s_H);
    const int x = prv_wx(px), dep = prv_wd(py);
    int ce = cave_ceil(c, x);
    if (ce == CEIL_SKY) ce = 0;
    if (x < 0 || dep <= ce || dep >= cave_floor(c, x)) continue;
    if (c->flow) {  // springs push water out of the cave: streaks drift to the exit
      px = ((px - frame * S(2)) % s_W + s_W) % s_W;
      graphics_draw_line(ctx, GPoint(px, py), GPoint(px + S(3), py));
    } else {
      graphics_draw_pixel(ctx, GPoint(px, py));
    }
  }
}

static void prv_draw_skeleton(GContext *ctx, const Palette *p, const Cave *c) {
  const int wx = c->entrance + 600;
  const int x = prv_sx(wx), y = prv_sy(cave_floor(c, wx)) - S(2);
  if (x < -S(20) || x > s_W + S(20)) return;
  graphics_context_set_stroke_color(ctx, p->bone);
  graphics_context_set_fill_color(ctx, p->bone);
  graphics_fill_circle(ctx, GPoint(x, y - S(1)), S(2));
  graphics_draw_line(ctx, GPoint(x - S(2), y), GPoint(x - S(11), y));
  for (int i = 0; i < 3; i++) {
    const int rx = x - S(4) - i * S(2);
    graphics_draw_line(ctx, GPoint(rx, y - S(2)), GPoint(rx, y + S(1)));
  }
}

// ---------------------------------------------------------------- the team

static GPoint prv_head(const DiveSnap *d, int i, int surge) {
  const DiverPos *dv = &d->divers[i];
  return GPoint(prv_sx(dv->x) + dv->dir * (surge + S(6)), prv_sy(dv->depth) - S(1));
}

static void prv_draw_beam(GContext *ctx, const Palette *p, const SceneState *st, const Cave *c,
                          const DiverPos *dv, int surge, int sweep) {
  // In the daylit basin the beams don't show against the water.
  if (dv->x < c->daylight && st->phase != PHASE_NIGHT) return;
  const int dir = dv->dir;
  const GPoint hand = GPoint(prv_sx(dv->x) + dir * (surge + S(8)), prv_sy(dv->depth) + S(1));
  const int len = dv->backup_light ? S(14) : S(32);
  const int spread = dv->backup_light ? S(3) : S(9);
  const GPoint a = GPoint(hand.x + dir * len, hand.y - spread + sweep);
  const GPoint b = GPoint(hand.x + dir * len, hand.y + spread + S(3) + sweep);
  graphics_context_set_fill_color(ctx, p->torch);
  graphics_context_set_stroke_color(ctx, p->torch);
  if (PALETTE_DOTTED_FX) {
    prv_dotted_line(ctx, hand, a, 3);
    prv_dotted_line(ctx, hand, b, 3);
    return;
  }
  GPoint beam[3] = {hand, a, b};
  prv_fill_poly(ctx, beam, 3);
  graphics_context_set_fill_color(ctx, p->torch_core);
  GPoint core[3] = {hand, GPoint(hand.x + dir * len * 2 / 3, hand.y - spread / 4 + sweep * 2 / 3),
                    GPoint(hand.x + dir * len * 2 / 3, hand.y + spread / 3 + S(2) + sweep * 2 / 3)};
  prv_fill_poly(ctx, core, 3);
}

static void prv_draw_diver(GContext *ctx, const Palette *p, const Cave *c, const DiveSnap *d, int i,
                           int kick, int surge) {
  const DiverPos *dv = &d->divers[i];
  const int dir = dv->dir;
  const int cx = prv_sx(dv->x) + dir * surge, cy = prv_sy(dv->depth);
  if (cx < -S(20) || cx > s_W + S(20) || cy < -S(12) || cy > s_H + S(12)) return;
  const GColor suit = p->suit[i % 3];

  // Fins and legs
  graphics_context_set_fill_color(ctx, p->fin);
  GPoint fins[3] = {GPoint(cx - dir * S(6), cy), GPoint(cx - dir * S(11), cy - S(2) + kick),
                    GPoint(cx - dir * S(10), cy + S(2) + kick)};
  prv_fill_poly(ctx, fins, 3);
  graphics_context_set_stroke_color(ctx, suit);
  graphics_context_set_stroke_width(ctx, S(2) | 1);
  graphics_draw_line(ctx, GPoint(cx - dir * S(7), cy), GPoint(cx - dir * S(2), cy));
  graphics_context_set_stroke_width(ctx, 1);

  // Cylinders: doubles on the back, or sidemount under the arms; stage and deco bottles clipped on.
  int under = cy + S(2);
  graphics_context_set_fill_color(ctx, p->tank);
  if (c->sidemount) {
    graphics_fill_rect(ctx, prv_mrect(cx, dir, -S(3), S(5), under, S(2)), 1, GCornersAll);
    under += S(2);
  } else {
    graphics_fill_rect(ctx, prv_mrect(cx, dir, -S(3), S(4), cy - S(4), S(2)), 1, GCornersAll);
  }
  if (d->stage_carried) {
    graphics_context_set_fill_color(ctx, p->stage);
    graphics_fill_rect(ctx, prv_mrect(cx, dir, -S(1), S(6), under, S(2)), 1, GCornersAll);
    under += S(2);
  }
  if (c->deco_gas && d->phase != DP_SURFACE) {
    graphics_context_set_fill_color(ctx, p->deco_tank);
    graphics_fill_rect(ctx, prv_mrect(cx, dir, -S(2), S(3), under, MAX(1, S(1))), 0, GCornerNone);
  }

  // Body, head, mask
  graphics_context_set_fill_color(ctx, suit);
  graphics_fill_rect(ctx, prv_mrect(cx, dir, -S(3), S(5), cy - S(2), S(4)), 1, GCornersAll);
#if !defined(PBL_COLOR)
  graphics_context_set_stroke_color(ctx, GColorBlack);
  graphics_draw_line(ctx, GPoint(cx - dir * S(3), cy - S(2)), GPoint(cx + dir * S(4), cy - S(2)));
#endif
  graphics_fill_circle(ctx, GPoint(cx + dir * S(6), cy - S(1)), S(2));
  graphics_context_set_fill_color(ctx, p->mask);
  graphics_fill_rect(ctx, GRect(cx + dir * S(7) - (dir < 0 ? S(1) : 0), cy - S(2), S(1) + 1, S(1) + 1), 0, GCornerNone);
}

static void prv_draw_team(GContext *ctx, const Palette *p, const SceneState *st, const Cave *c, const DiveSnap *d) {
  const bool flick = prv_flicking(st);
  const bool swimming = d->phase == DP_PENETRATE || d->phase == DP_EXIT || d->phase == DP_DESCENT;
  int kick = 0;
  if (flick) {
    kick = ((st->anim_frame / 2) % 2) ? S(2) : -S(2);
  } else if (prv_live(st) && swimming) {
    kick = ((st->anim_frame / 3) % 2) ? S(1) : -S(1);  // steady frog kick
  }
  const int surge = prv_flick_wave(st, 1, S(6));
  const int sweep = prv_flick_wave(st, 4, S(8));
  const bool lights = d->phase != DP_PREDIVE && d->phase != DP_SURFACE;

  if (lights) {
    for (int i = 0; i < d->team; i++) prv_draw_beam(ctx, p, st, c, &d->divers[i], surge, sweep);
  }

  for (int i = 0; i < d->team; i++) {
    const DiverPos *dv = &d->divers[i];
    // Lost diver: safety spool tied to the mainline, searching for it.
    if (dv->lost) {
      graphics_context_set_stroke_color(ctx, p->line);
      prv_dotted_line(ctx, prv_line_pt(c, dv->x - dv->dir * 25), prv_head(d, i, 0), 2);
    }
    prv_draw_diver(ctx, p, c, d, i, kick, surge);
    if (dv->tangled) {
      const int fx = prv_sx(dv->x) - dv->dir * S(9), fy = prv_sy(dv->depth);
      graphics_context_set_stroke_color(ctx, p->line);
      graphics_draw_circle(ctx, GPoint(fx, fy), S(3));
      graphics_draw_circle(ctx, GPoint(fx + dv->dir * S(2), fy + S(1)), S(2));
    }
  }

  // Long hose: the donor's 2 m primary regulator to the out-of-gas diver.
  if (d->hose_a >= 0) {
    const GPoint a = prv_head(d, d->hose_a, surge), b = prv_head(d, d->hose_b, surge);
    const GPoint mid = GPoint((a.x + b.x) / 2, MAX(a.y, b.y) + S(7));
    graphics_context_set_stroke_color(ctx, p->hose);
    graphics_context_set_stroke_width(ctx, S(1) | 1);
    graphics_draw_line(ctx, a, mid);
    graphics_draw_line(ctx, mid, b);
    graphics_context_set_stroke_width(ctx, 1);
  }

  // Bubbles rise until the cave ceiling (or the surface) stops them.
  const bool anim = st->anim_frame >= 0;
  int lift = anim ? st->anim_frame * (flick ? S(4) : S(2)) : 0;
  int count = flick ? 6 : (anim ? 4 : 2);
  if (prv_live(st) && !flick) {  // a steady stream: each breath's bubbles rise and repeat
    lift = (st->anim_frame * S(2)) % S(10);
    count = 5;
  }
  graphics_context_set_stroke_color(ctx, p->bubble);
  for (int i = 0; i < d->team; i++) {
    const DiverPos *dv = &d->divers[i];
    if (!lights && d->phase != DP_DESCENT) break;
    const GPoint h = prv_head(d, i, surge);
    const int ce = cave_ceil(c, dv->x);
    const int limit = prv_sy(ce == CEIL_SKY ? 0 : ce) + S(2);
    for (int k = 0; k < count; k++) {
      const int y = h.y - S(4) - k * S(5) - lift - i * S(2);
      if (y < limit) continue;
      const int x = h.x + ((k * 7 + MAX(0, st->anim_frame) + i) % 3 - 1) * S(1);
      graphics_draw_circle(ctx, GPoint(x, y), 1 + (k % 2));
    }
  }

  // Flick: fin kicks stir up a puff of silt behind each diver.
  if (flick) {
    const int f = st->anim_frame, n = FLICK_FRAMES;
    const int r = S(2) + f * S(8) / n;
    graphics_context_set_fill_color(ctx, p->silt);
    prv_seed(st->minute_of_day + 99);
    for (int i = 0; i < d->team; i++) {
      const DiverPos *dv = &d->divers[i];
      const GPoint c0 = GPoint(prv_sx(dv->x) - dv->dir * S(14), prv_sy(dv->depth) + S(3) + f * S(3) / n);
      for (int k = 0; k < 10 - f * 6 / n; k++) {
        graphics_fill_rect(ctx, GRect(c0.x + prv_rand(2 * r + 1) - r, c0.y + (prv_rand(r + 1) - r / 2) / 2, 2, 2), 0, GCornerNone);
      }
    }
  }

  // Silt-out: a cloud of zero visibility around the team.
  if (d->silt_cloud) {
    int lo = d->divers[0].x, hi = lo;
    for (int i = 1; i < d->team; i++) {
      lo = MIN(lo, d->divers[i].x);
      hi = MAX(hi, d->divers[i].x);
    }
    const int l = prv_sx(lo - 50), w = MAX(1, prv_sx(hi + 50) - l);
    const int t = prv_sy(d->cam_depth - 35), h = MAX(1, PX(65));
    prv_seed(st->minute_of_day * 13 + MAX(0, st->anim_frame) / 3);
    graphics_context_set_fill_color(ctx, p->silt);
    for (int k = 0; k < 110; k++) {
      graphics_fill_rect(ctx, GRect(l + prv_rand(w), t + prv_rand(h), S(2) + 1, S(2) + 1), 0, GCornerNone);
    }
  }
}

// ---------------------------------------------------------------- layer

static void prv_update_proc(Layer *layer, GContext *ctx) {
  const SceneState *st = &g_state;
  const Palette *p = palette_current();
  dive_update(st);
  const Cave *c = &g_cave;
  const DiveSnap *d = &g_dive;

  s_W = g_layout.view.size.w;
  s_H = g_layout.view.size.h;
  // Follow the team; never show more than a sliver of rock behind the basin.
  s_cam_x = MAX(d->cam_x, 140);
  s_top = d->cam_depth - (s_H * 360 / s_W) * 45 / 100;
  if (s_top < -(c->land + 70)) s_top = -(c->land + 70);

  const bool flash = st->weather == WX_STORM && st->anim_kind == ANIM_BUBBLES &&
                     st->anim_frame >= 1 && st->anim_frame <= 2 && st->minute_of_day % 2 == 0;

  graphics_context_set_antialiased(ctx, false);
  prv_draw_rock_bg(ctx, p);
  prv_draw_world(ctx, p, c, st, flash);
  prv_draw_sky(ctx, p, st, c, flash);
  if (EXTRAS) prv_draw_land(ctx, p, c);
  prv_draw_basin(ctx, p, st, c);
  prv_draw_speleothems(ctx, p, c);
  prv_draw_particles(ctx, p, st, c);
  prv_draw_lines(ctx, p, st, c, d);
  if (EXTRAS && st->holiday == HOLIDAY_HALLOWEEN) prv_draw_skeleton(ctx, p, c);
  prv_draw_team(ctx, p, st, c, d);
}

Layer *scene_create(GRect frame) {
  s_layer = layer_create(frame);
  layer_set_update_proc(s_layer, prv_update_proc);
  return s_layer;
}

void scene_destroy(void) {
  layer_destroy(s_layer);
  s_layer = NULL;
}

void scene_mark_dirty(void) {
  if (s_layer) layer_mark_dirty(s_layer);
}
