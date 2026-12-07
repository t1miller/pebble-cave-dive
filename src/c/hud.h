#pragma once
#include <pebble.h>

Layer *hud_create(GRect bounds);
void hud_destroy(void);
void hud_update_text(void);
void hud_mark_dirty(void);
