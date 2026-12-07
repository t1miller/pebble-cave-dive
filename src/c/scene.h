#pragma once
#include <pebble.h>

Layer *scene_create(GRect bounds);
void scene_destroy(void);
void scene_mark_dirty(void);
