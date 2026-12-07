#pragma once
#include <pebble.h>
#include "cave.h"
#include "state.h"

// One full cave dive per hour. Time t is in centiminutes (0..5999):
//  :00 S-drill at the surface   :02 descend, tie the primary reel into the mainline
//  :04 penetrate (stage drop, jumps)   :25 turn on thirds
//  :25 exit (stage pickup)   :45 ascend with deco stops and gas switches   :58 surface

#define DIVERS_MAX 3

typedef enum { DP_PREDIVE, DP_DESCENT, DP_PENETRATE, DP_EXIT, DP_DECO, DP_SURFACE } DivePhase;
typedef enum { GAS_BACK, GAS_STAGE, GAS_EAN50, GAS_O2 } GasId;

typedef struct {
  int16_t x, depth;   // dm
  int8_t dir;         // +1 facing into the cave, -1 facing out
  bool backup_light;  // primary failed or flat
  bool lost;          // off the line, searching on a safety spool
  bool tangled;
} DiverPos;

typedef struct {
  int t;
  DivePhase phase;
  uint8_t team;
  DiverPos divers[DIVERS_MAX];
  int16_t cam_x, cam_depth;
  GasId gas;
  const char *gas_label;
  int16_t pressure;   // bar of the gas being breathed
  int16_t full;       // full pressure of that cylinder
  bool stage_carried, stage_on_line;
  int16_t stage_x;
  bool primary_laid, jump_laid;
  bool silt_cloud;
  int8_t hose_a, hose_b;  // long-hose air share between these divers, -1 = none
  char status[28];
  bool status_warn;
} DiveSnap;

extern Cave g_cave;
extern DiveSnap g_dive;

// Regenerates the cave when the hour changes and computes the snapshot for now.
void dive_update(const SceneState *st);
