#include "layout.h"

CaveLayout g_layout;

void layout_init(GRect bounds) {
  const int16_t w = bounds.size.w;
  const int16_t h = bounds.size.h;
  g_layout.w = w;
  g_layout.h = h;

#if defined(PBL_ROUND)
  g_layout.top = GRect(0, 0, w, h * 26 / 100);
  g_layout.hud = GRect(0, h * 80 / 100, w, h - h * 80 / 100);
#else
  const int16_t top_h = PBL_DISPLAY_WIDTH >= 200 ? 38 : 30;
  g_layout.top = GRect(0, 0, w, top_h);
  g_layout.hud = GRect(0, h - S(20), w, S(20));
#endif
  g_layout.view = GRect(0, g_layout.top.size.h, w, g_layout.hud.origin.y - g_layout.top.size.h);
}
