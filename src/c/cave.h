#pragma once
#include <pebble.h>

// A procedurally generated underwater cave, seen in cross-section.
// World units: decimetres (dm). x runs from the basin's back wall (0) into the
// cave; depth runs down from the water surface (0), negative is above water.

typedef enum {
  CAVE_CENOTE,     // Yucatán: shallow, decorated, halocline
  CAVE_SPRING,     // Florida: tannic water, flow, deep, long
  CAVE_BLUEHOLE,   // Bahamas: deep shaft, hydrogen sulfide layer
  CAVE_SIDEMOUNT,  // low restrictions, silty, sidemount only
  CAVE_GRAND,      // huge decorated rooms and columns
  CAVE_TYPE_COUNT,
} CaveType;

typedef enum {
  INC_NONE,
  INC_SILT_OUT,    // zero visibility: hold the line, touch contact
  INC_LIGHT_FAIL,  // primary light dies: switch to backup, call the dive
  INC_AIR_SHARE,   // out of gas: donate the long hose, exit together
  INC_LOST_LINE,   // off the line: tie a safety spool and search
  INC_ENTANGLE,    // caught in line: buddy helps cut free
} Incident;

#define SEG_DM 100        // a sample every 10 m
#define MAX_SEGS 72
#define CEIL_SKY (-30000) // open water to the sky (the basin)

enum { SEG_DECOR = 1, SEG_SILT = 2, SEG_RESTRICT = 4, SEG_ROOM = 8 };

typedef struct {
  uint32_t seed;
  CaveType type;
  char name[22];
  const char *gas;      // back gas mix, e.g. "TX21/35"
  int16_t basin_w;      // x where the overhead environment begins
  int16_t entrance;     // x where the mainline starts
  int16_t land;         // rock height above the water
  int16_t pen_len;      // planned penetration distance
  int16_t daylight;     // x beyond which no daylight reaches
  int16_t halocline;    // depth of the fresh/salt boundary, 0 = none
  int16_t h2s;          // depth of the hydrogen sulfide cloud, 0 = none
  int16_t junction_x;   // gap in the line crossed with a jump spool, 0 = none
  int16_t max_depth;    // deepest point of the planned dive
  bool tannic, flow, sidemount, stage, deco_gas;
  uint8_t team;         // 2 or 3 divers
  Incident incident;
  int16_t inc_start, inc_len;  // centiminutes into the hour
  uint8_t inc_diver;
  uint8_t nsegs;
  uint8_t ceil[MAX_SEGS];   // half-metres; 0 = open to the sky
  uint8_t floor[MAX_SEGS];
  uint8_t flags[MAX_SEGS];
} Cave;

// force_type / force_incident: -1 for random.
void cave_generate(Cave *c, uint32_t seed, int force_type, int force_incident);

int cave_ceil(const Cave *c, int x);   // CEIL_SKY over the open basin
int cave_floor(const Cave *c, int x);
int cave_line(const Cave *c, int x);   // depth of the permanent mainline
int cave_diver_depth(const Cave *c, int x);
int cave_flags(const Cave *c, int x);
