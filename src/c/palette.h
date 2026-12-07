#pragma once
#include <pebble.h>
#include "state.h"

typedef struct {
  // Sky + land above the cave
  GColor sky, cloud, cloud_edge, sun, moon, star, precip, bolt, ground, canopy, trunk;
  // Water
  GColor water_hi, water_mid, water_deep, water_halo, water_cave, water_cave2, tannic, h2s;
  GColor surface, shaft, torch, torch_core, particle, silt, ice, lily, flower, fish;
  // Rock
  GColor rock, rock_dark, rock_edge, speleo, silt_floor, bone;
  // Lines + gear
  GColor line, jump, marker, cookie, sign, tank, stage, deco_tank, fin, mask, bubble, hose;
  GColor suit[3];
  // Bars
  GColor bar_bg, accent, text, warn, gauge_ok, gauge_mid, gauge_low;
} Palette;

// B&W screens draw light (shafts, beams, haze) as dotted lines instead of fills.
#define PALETTE_DOTTED_FX PBL_IF_COLOR_ELSE(false, true)

void palette_update(const SceneState *st);
const Palette *palette_current(void);
