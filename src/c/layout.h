#pragma once
#include <pebble.h>

// Screen split: a slim time/date bar on top, the cave view, a dive-computer strip below.
typedef struct {
  int16_t w, h;
  GRect top;
  GRect view;
  GRect hud;
} CaveLayout;

extern CaveLayout g_layout;

void layout_init(GRect bounds);

// Scale a size designed for a 144 px wide screen to the current screen.
#define S(n) ((int16_t)((n) * g_layout.w / 144))
