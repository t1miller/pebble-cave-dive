#include "palette.h"

static Palette s_pal;

const Palette *palette_current(void) {
  return &s_pal;
}

#if defined(PBL_COLOR)

static void prv_color(Palette *p, const SceneState *st) {
  const bool night = st->phase == PHASE_NIGHT;
  const bool overcast = weather_is_overcast(st->weather);
  const bool murky = weather_is_wet(st->weather);

  // Sky + daylit water, by time of day
  switch (st->phase) {
    case PHASE_DAY:
      p->sky = GColorPictonBlue;
      p->water_hi = GColorVividCerulean;
      p->water_mid = GColorCobaltBlue;
      p->water_deep = GColorOxfordBlue;
      p->shaft = GColorPictonBlue;
      p->accent = GColorYellow;
      break;
    case PHASE_DAWN:
      p->sky = GColorMelon;
      p->water_hi = GColorCobaltBlue;
      p->water_mid = GColorDukeBlue;
      p->water_deep = GColorOxfordBlue;
      p->shaft = GColorVividCerulean;
      p->accent = GColorMelon;
      break;
    case PHASE_DUSK:
      p->sky = GColorSunsetOrange;
      p->water_hi = GColorCobaltBlue;
      p->water_mid = GColorDukeBlue;
      p->water_deep = GColorOxfordBlue;
      p->shaft = GColorVividCerulean;
      p->accent = GColorOrange;
      break;
    case PHASE_NIGHT:
    default:
      p->sky = GColorOxfordBlue;
      p->water_hi = GColorOxfordBlue;
      p->water_mid = GColorBlack;
      p->water_deep = GColorBlack;
      p->shaft = GColorCobaltBlue;
      p->accent = GColorTiffanyBlue;
      break;
  }

  p->sun = GColorYellow;
  p->moon = GColorPastelYellow;
  p->star = GColorWhite;
  p->cloud = night ? GColorDarkGray : GColorWhite;
  p->cloud_edge = night ? GColorDarkGray : GColorLightGray;
  p->precip = night ? GColorLightGray : GColorWhite;
  p->bolt = GColorYellow;
  if (overcast) {
    if (night) {
      p->sky = GColorBlack;
    } else if (st->weather == WX_STORM) {
      p->sky = GColorDarkGray;
      p->cloud = GColorLightGray;
      p->cloud_edge = GColorDarkGray;
    } else {
      p->sky = GColorLightGray;
    }
  }
  if (!night && st->season == SEASON_SUMMER) p->water_hi = GColorTiffanyBlue;
  if (murky && !night) {
    p->water_hi = GColorCadetBlue;
    p->water_mid = GColorMidnightGreen;
  }

  // Inside the cave only dive lights reach.
  p->water_halo = night ? GColorMidnightGreen : GColorTiffanyBlue;
  p->water_cave = GColorOxfordBlue;
  p->water_cave2 = GColorMidnightGreen;  // salt water under the halocline
  p->tannic = night ? GColorBulgarianRose : GColorArmyGreen;
  p->h2s = GColorImperialPurple;

  p->surface = night ? GColorCobaltBlue : GColorCeleste;
  p->torch = GColorCobaltBlue;
  p->torch_core = GColorTiffanyBlue;
  p->particle = murky ? GColorBrass : GColorCeleste;
  p->silt = GColorBrass;
  p->ice = GColorCeleste;
  p->lily = GColorIslamicGreen;
  p->flower = GColorShockingPink;
  p->fish = GColorChromeYellow;

  p->rock = night ? GColorBulgarianRose : GColorWindsorTan;
  p->rock_dark = night ? GColorBlack : GColorBulgarianRose;
  p->rock_edge = night ? GColorWindsorTan : GColorRajah;
  p->speleo = GColorPastelYellow;
  p->silt_floor = GColorBrass;
  p->bone = GColorWhite;

  switch (st->season) {
    case SEASON_SPRING: p->ground = GColorGreen; p->canopy = GColorGreen; break;
    case SEASON_SUMMER: p->ground = GColorIslamicGreen; p->canopy = GColorIslamicGreen; break;
    case SEASON_FALL: p->ground = GColorOrange; p->canopy = GColorOrange; break;
    case SEASON_WINTER:
    default:
      p->ground = st->freezing ? GColorWhite : GColorArmyGreen;
      p->canopy = st->freezing ? GColorWhite : GColorDarkGreen;
      break;
  }
  p->trunk = GColorBulgarianRose;

  p->line = GColorWhite;
  p->jump = GColorYellow;
  p->marker = GColorOrange;
  p->cookie = GColorMagenta;
  p->sign = GColorYellow;
  p->tank = GColorLightGray;
  p->stage = GColorCeleste;
  p->deco_tank = GColorMintGreen;
  p->fin = GColorYellow;
  p->mask = GColorCeleste;
  p->bubble = GColorCeleste;
  p->hose = GColorChromeYellow;
  p->suit[0] = GColorRed;
  p->suit[1] = GColorOrange;
  p->suit[2] = GColorGreen;

  p->bar_bg = GColorBlack;
  p->text = GColorWhite;
  p->warn = GColorRed;
  p->gauge_ok = GColorGreen;
  p->gauge_mid = GColorYellow;
  p->gauge_low = GColorRed;
}

#else

static void prv_bw(Palette *p, const SceneState *st) {
  const bool dark_sky = st->phase == PHASE_NIGHT || weather_is_overcast(st->weather);
  const GColor fg = dark_sky ? GColorWhite : GColorBlack;
  const GColor bg = dark_sky ? GColorBlack : GColorWhite;

  p->sky = p->cloud = bg;
  p->cloud_edge = p->sun = p->precip = fg;
  p->moon = p->star = GColorWhite;
  p->bolt = GColorBlack;
  p->ground = p->canopy = p->trunk = GColorWhite;

  p->water_hi = p->water_mid = p->water_deep = p->water_halo = GColorBlack;
  p->water_cave = p->water_cave2 = p->tannic = GColorBlack;
  p->h2s = p->surface = p->shaft = p->torch = p->torch_core = GColorWhite;
  p->particle = p->silt = p->ice = p->lily = p->flower = p->fish = GColorWhite;

  p->rock = GColorBlack;
  p->rock_dark = p->rock_edge = p->speleo = p->silt_floor = p->bone = GColorWhite;

  p->line = p->jump = p->marker = p->cookie = p->sign = GColorWhite;
  p->tank = p->stage = p->deco_tank = p->fin = p->bubble = p->hose = GColorWhite;
  p->mask = GColorBlack;
  p->suit[0] = p->suit[1] = p->suit[2] = GColorWhite;

  p->bar_bg = GColorBlack;
  p->accent = p->text = p->warn = GColorWhite;
  p->gauge_ok = p->gauge_mid = p->gauge_low = GColorWhite;
}

#endif

void palette_update(const SceneState *st) {
#if defined(PBL_COLOR)
  prv_color(&s_pal, st);
#else
  prv_bw(&s_pal, st);
#endif
}
