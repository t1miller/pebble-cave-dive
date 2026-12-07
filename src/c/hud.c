// Top bar (time, date, weather), the dive status banner, and the dive computer strip
// (depth, gas, cylinder pressure with thirds, primary light battery = watch battery).
#include "hud.h"
#include "dive.h"
#include "layout.h"
#include "palette.h"
#include "state.h"

static Layer *s_layer;
static GFont s_time_font, s_small_font, s_depth_font;
static char s_time[8], s_date[16], s_temp[8], s_depth[8];
#if defined(PBL_ROUND)
static char s_line[32];
#endif

#if PBL_DISPLAY_WIDTH >= 260
#define TIME_FONT FONT_KEY_LECO_38_BOLD_NUMBERS
#define TIME_H 38
#define SMALL_FONT FONT_KEY_GOTHIC_18_BOLD
#define SMALL_H 18
#define DEPTH_FONT FONT_KEY_GOTHIC_24_BOLD
#define DEPTH_H 24
#elif PBL_DISPLAY_WIDTH >= 200
#define TIME_FONT FONT_KEY_LECO_32_BOLD_NUMBERS
#define TIME_H 32
#define SMALL_FONT FONT_KEY_GOTHIC_18_BOLD
#define SMALL_H 18
#define DEPTH_FONT FONT_KEY_GOTHIC_24_BOLD
#define DEPTH_H 24
#else
#define TIME_FONT FONT_KEY_LECO_26_BOLD_NUMBERS_AM_PM
#define TIME_H 26
#define SMALL_FONT FONT_KEY_GOTHIC_14_BOLD
#define SMALL_H 14
#define DEPTH_FONT FONT_KEY_GOTHIC_18_BOLD
#define DEPTH_H 18
#endif

void hud_update_text(void) {
  const struct tm *t = &g_state.now;
  strftime(s_time, sizeof(s_time), clock_is_24h_style() ? "%H:%M" : "%I:%M", t);
  if (!clock_is_24h_style() && s_time[0] == '0') memmove(s_time, s_time + 1, sizeof(s_time) - 1);
  strftime(s_date, sizeof(s_date), "%a %d %b", t);
  for (char *c = s_date; *c; c++) {
    if (*c >= 'a' && *c <= 'z') *c -= 'a' - 'A';
  }
  if (g_state.weather_stale) {
    snprintf(s_temp, sizeof(s_temp), "--°");
  } else {
    snprintf(s_temp, sizeof(s_temp), "%d°", g_state.temp);
  }
}

static void prv_text(GContext *ctx, const char *txt, GFont font, GRect box, GTextAlignment align, GColor color) {
  graphics_context_set_text_color(ctx, color);
  graphics_draw_text(ctx, txt, font, box, GTextOverflowModeTrailingEllipsis, align, NULL);
}

static int prv_text_w(const char *txt, GFont font) {
  return graphics_text_layout_get_content_size(txt, font, GRect(0, 0, g_layout.w, 40),
                                               GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft).w;
}

#if !defined(PBL_ROUND)
// A tiny weather glyph for the top bar.
static void prv_weather_icon(GContext *ctx, const Palette *p, GPoint c) {
  const Weather w = g_state.weather;
  const int r = S(3);
  graphics_context_set_fill_color(ctx, p->text);
  graphics_context_set_stroke_color(ctx, p->text);
  if (w == WX_CLEAR || w == WX_UNKNOWN) {
    graphics_fill_circle(ctx, c, r);
    if (g_state.phase == PHASE_NIGHT) {  // crescent
      graphics_context_set_fill_color(ctx, p->bar_bg);
      graphics_fill_circle(ctx, GPoint(c.x + S(2), c.y - 1), r);
    }
    return;
  }
  graphics_fill_circle(ctx, GPoint(c.x - S(2), c.y), r - 1);
  graphics_fill_circle(ctx, GPoint(c.x + S(1), c.y - S(1)), r);
  graphics_fill_rect(ctx, GRect(c.x - S(4), c.y, S(8), r), 0, GCornerNone);
  const int y = c.y + r + 1;
  if (weather_is_wet(w)) {
    for (int i = -1; i <= 1; i++) graphics_draw_line(ctx, GPoint(c.x + i * S(3), y), GPoint(c.x + i * S(3) - 1, y + S(2)));
  } else if (w == WX_SNOW) {
    for (int i = -1; i <= 1; i++) graphics_draw_pixel(ctx, GPoint(c.x + i * S(3), y + 1));
  }
  if (w == WX_STORM) {
    graphics_context_set_stroke_color(ctx, PBL_IF_COLOR_ELSE(GColorYellow, p->text));
    graphics_draw_line(ctx, GPoint(c.x, y), GPoint(c.x - S(1), y + S(2)));
  }
}
#endif

static void prv_draw_top(GContext *ctx, const Palette *p) {
  const GRect r = g_layout.top;
  const int w = g_layout.w;
  graphics_context_set_fill_color(ctx, p->bar_bg);
  graphics_fill_rect(ctx, r, 0, GCornerNone);
#if defined(PBL_ROUND)
  prv_text(ctx, s_time, s_time_font, GRect(0, r.size.h - TIME_H - SMALL_H - TIME_H / 6, w, TIME_H + 4),
           GTextAlignmentCenter, p->text);
  snprintf(s_line, sizeof(s_line), "%s  %s", s_date, s_temp);
  prv_text(ctx, s_line, s_small_font, GRect(0, r.size.h - SMALL_H - S(3), w, SMALL_H + 4), GTextAlignmentCenter, p->accent);
#else
  prv_text(ctx, s_time, s_time_font, GRect(S(4), (r.size.h - TIME_H) / 2 - TIME_H / 6, w * 62 / 100, TIME_H + 4),
           GTextAlignmentLeft, p->text);
  prv_text(ctx, s_date, s_small_font, GRect(w / 3, -SMALL_H / 6, w * 2 / 3 - S(4), SMALL_H + 4),
           GTextAlignmentRight, p->accent);
  const int ty = r.size.h - SMALL_H - SMALL_H / 4;
  prv_text(ctx, s_temp, s_small_font, GRect(w / 2, ty, w / 2 - S(4), SMALL_H + 4), GTextAlignmentRight, p->text);
  const int tw = prv_text_w(s_temp, s_small_font);
  prv_weather_icon(ctx, p, GPoint(w - S(4) - tw - S(7), ty + SMALL_H / 2 + 2));
#endif
}

// What the team is doing right now: tie-in, stage drop, TURN, deco stops, emergencies.
static void prv_draw_banner(GContext *ctx, const Palette *p) {
  const char *msg = g_dive.status;
  if (!msg[0]) return;
  const GRect v = g_layout.view;
  const int inset = PBL_IF_ROUND_ELSE(g_layout.w * 14 / 100, S(4));
  const GRect box = GRect(inset + S(3), 0, v.size.w - 2 * inset - S(6), 60);
  const GSize sz = graphics_text_layout_get_content_size(msg, s_small_font, box, GTextOverflowModeWordWrap,
                                                         GTextAlignmentCenter);
  const GRect bg = GRect(g_layout.w / 2 - sz.w / 2 - S(4), v.origin.y + S(3), sz.w + S(8), sz.h + S(3));
  const bool warn = g_dive.status_warn;
#if defined(PBL_COLOR)
  graphics_context_set_fill_color(ctx, p->bar_bg);
  graphics_fill_rect(ctx, bg, S(3), GCornersAll);
  graphics_context_set_stroke_color(ctx, warn ? p->warn : p->accent);
  graphics_draw_round_rect(ctx, bg, S(3));
  graphics_context_set_text_color(ctx, warn ? p->warn : p->accent);
#else
  graphics_context_set_fill_color(ctx, warn ? GColorWhite : GColorBlack);
  graphics_fill_rect(ctx, bg, S(3), GCornersAll);
  graphics_context_set_stroke_color(ctx, GColorWhite);
  graphics_draw_round_rect(ctx, bg, S(3));
  graphics_context_set_text_color(ctx, warn ? GColorBlack : GColorWhite);
#endif
  graphics_draw_text(ctx, msg, s_small_font, GRect(bg.origin.x, bg.origin.y - SMALL_H / 5, bg.size.w, sz.h + 4),
                     GTextOverflowModeWordWrap, GTextAlignmentCenter, NULL);
}

// Cylinder pressure with rule-of-thirds ticks.
static void prv_gauge(GContext *ctx, const Palette *p, GRect g) {
  const int full = g_dive.full > 0 ? g_dive.full : 200;
  const int pr = g_dive.pressure;
  const GColor fill = pr * 3 > full * 2 ? p->gauge_ok : (pr * 3 > full ? p->gauge_mid : p->gauge_low);
  graphics_context_set_stroke_color(ctx, p->text);
  graphics_draw_rect(ctx, g);
  graphics_context_set_fill_color(ctx, fill);
  graphics_fill_rect(ctx, GRect(g.origin.x + 2, g.origin.y + 2, (g.size.w - 4) * pr / full, g.size.h - 4), 0, GCornerNone);
  graphics_context_set_stroke_color(ctx, p->text);
  for (int i = 1; i <= 2; i++) {
    const int tx = g.origin.x + g.size.w * i / 3;
    graphics_draw_line(ctx, GPoint(tx, g.origin.y - S(2)), GPoint(tx, g.origin.y));
  }
}

// Primary light: the watch battery. Three pips; the lens turns red on backup.
static int prv_light_icon(GContext *ctx, const Palette *p, int x, int cy) {
  const int pct = g_state.battery_pct;
  const bool backup = g_dive.divers[0].backup_light;
  graphics_context_set_fill_color(ctx, p->text);
  graphics_fill_rect(ctx, GRect(x, cy - S(1), S(5), S(3)), 0, GCornerNone);
  graphics_context_set_fill_color(ctx, backup ? p->warn : p->accent);
  GPoint lens[4] = {GPoint(x + S(5), cy - S(1)), GPoint(x + S(8), cy - S(3)), GPoint(x + S(8), cy + S(4)),
                    GPoint(x + S(5), cy + S(2))};
  GPath path = {.num_points = 4, .points = lens, .rotation = 0, .offset = GPointZero};
  gpath_draw_filled(ctx, &path);
  const int pips = pct > 66 ? 3 : (pct > 33 ? 2 : (pct > 10 ? 1 : 0));
  const GColor c = g_state.charging ? p->accent : (pips == 3 ? p->gauge_ok : (pips == 2 ? p->gauge_mid : p->gauge_low));
  for (int i = 0; i < 3; i++) {
    graphics_context_set_fill_color(ctx, i < pips ? c : PBL_IF_COLOR_ELSE(GColorDarkGray, GColorBlack));
    graphics_fill_rect(ctx, GRect(x + S(10) + i * S(3), cy - S(2), S(2), S(5)), 0, GCornerNone);
  }
  return S(10) + 3 * S(3);
}

static void prv_draw_bottom(GContext *ctx, const Palette *p) {
  const GRect r = g_layout.hud;
  graphics_context_set_fill_color(ctx, p->bar_bg);
  graphics_fill_rect(ctx, r, 0, GCornerNone);

  int depth = (g_dive.divers[0].depth + 5) / 10;
  if (depth < 0) depth = 0;
  snprintf(s_depth, sizeof(s_depth), "%dm", depth);

#if defined(PBL_ROUND)
  const int row_h = DEPTH_H;
  const int left = g_layout.w * 24 / 100, right = g_layout.w * 76 / 100;
  const int y = r.origin.y + S(2);
#else
  const int row_h = r.size.h;
  const int left = S(3), right = g_layout.w - S(3);
  const int y = r.origin.y;
#endif
  const int cy = y + row_h / 2;
  int x = left;
  const int dw = prv_text_w(s_depth, s_depth_font);
  prv_text(ctx, s_depth, s_depth_font, GRect(x, cy - DEPTH_H / 2 - DEPTH_H / 5, dw + 2, DEPTH_H + 4), GTextAlignmentLeft, p->text);
  x += dw + S(4);
#if !defined(PBL_ROUND)
  const char *gas = g_dive.gas_label ? g_dive.gas_label : "";
  const int gw = prv_text_w(gas, s_small_font);
  prv_text(ctx, gas, s_small_font, GRect(x, cy - SMALL_H / 2 - SMALL_H / 4, gw + 2, SMALL_H + 4), GTextAlignmentLeft, p->accent);
  x += gw + S(4);
#endif
  const int light_w = S(10) + 3 * S(3);
  const int gauge_w = right - light_w - S(4) - x;
  if (gauge_w > 8) prv_gauge(ctx, p, GRect(x, cy - S(3), gauge_w, S(6)));
  prv_light_icon(ctx, p, right - light_w, cy);
}

static void prv_update_proc(Layer *layer, GContext *ctx) {
  const Palette *p = palette_current();
  prv_draw_top(ctx, p);
  prv_draw_bottom(ctx, p);
  prv_draw_banner(ctx, p);
}

Layer *hud_create(GRect bounds) {
  s_time_font = fonts_get_system_font(TIME_FONT);
  s_small_font = fonts_get_system_font(SMALL_FONT);
  s_depth_font = fonts_get_system_font(DEPTH_FONT);
  s_layer = layer_create(bounds);
  layer_set_update_proc(s_layer, prv_update_proc);
  return s_layer;
}

void hud_destroy(void) {
  layer_destroy(s_layer);
  s_layer = NULL;
}

void hud_mark_dirty(void) {
  if (s_layer) layer_mark_dirty(s_layer);
}
