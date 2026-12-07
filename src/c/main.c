#include <pebble.h>
#include "hud.h"
#include "layout.h"
#include "palette.h"
#include "scene.h"
#include "state.h"

#define BUBBLE_FRAMES 15   // 1.5 s glide + bubble burst every minute (100 ms frames)
#define LIVE_FRAMES 240    // 30 s of live swimming after a flick (125 ms frames)
#define BUBBLE_FRAME_MS 100
#define LIVE_FRAME_MS 125
#define ANIM_MIN_BATTERY 20

static Window *s_window;
static AppTimer *s_anim_timer;

static void prv_refresh(void) {
  state_derive();
  palette_update(&g_state);
  hud_update_text();
  scene_mark_dirty();
  hud_mark_dirty();
}

// ---------------------------------------------------------------- animations

static void prv_anim_step(void *context) {
  g_state.anim_frame++;
  if (g_state.anim_frame >= g_state.anim_frames) {
    g_state.anim_frame = -1;
    g_state.anim_kind = ANIM_NONE;
    s_anim_timer = NULL;
  } else {
    s_anim_timer = app_timer_register(g_state.anim_kind == ANIM_LIVE ? LIVE_FRAME_MS : BUBBLE_FRAME_MS,
                                      prv_anim_step, NULL);
  }
  scene_mark_dirty();
  hud_mark_dirty();  // depth and gas change as the team glides
}

static void prv_start_anim(AnimKind kind, int frames) {
  if (s_anim_timer) {
    // A flick takes over from the minute glide; nothing interrupts live mode.
    if (kind != ANIM_LIVE || g_state.anim_kind == ANIM_LIVE) return;
    app_timer_cancel(s_anim_timer);
  }
  g_state.anim_kind = kind;
  g_state.anim_frames = frames;
  g_state.anim_frame = 0;
  s_anim_timer = app_timer_register(kind == ANIM_LIVE ? LIVE_FRAME_MS : BUBBLE_FRAME_MS, prv_anim_step, NULL);
  scene_mark_dirty();
}

// Wrist flick / tap (the accelerometer's low-power tap detection, no polling):
// watch the dive live for 30 s.
static void prv_tap_handler(AccelAxisType axis, int32_t direction) {
  prv_start_anim(ANIM_LIVE, LIVE_FRAMES);
}

// ---------------------------------------------------------------- weather

static void prv_request_weather(void) {
  DictionaryIterator *out;
  if (app_message_outbox_begin(&out) != APP_MSG_OK) return;
  dict_write_uint8(out, MESSAGE_KEY_REQUEST_WEATHER, 1);
  app_message_outbox_send();
}

static void prv_inbox_received(DictionaryIterator *iter, void *context) {
  Tuple *t;
  bool got_weather = false;
  if ((t = dict_find(iter, MESSAGE_KEY_TEMP))) {
    g_state.temp = (int)t->value->int32;
    got_weather = true;
  }
  if ((t = dict_find(iter, MESSAGE_KEY_WEATHER_CODE))) {
    g_state.weather = (Weather)t->value->int32;
    got_weather = true;
  }
  if ((t = dict_find(iter, MESSAGE_KEY_SUNRISE))) g_state.sunrise_min = (int)t->value->int32;
  if ((t = dict_find(iter, MESSAGE_KEY_SUNSET))) g_state.sunset_min = (int)t->value->int32;
  if ((t = dict_find(iter, MESSAGE_KEY_LATITUDE))) g_state.latitude = (int)t->value->int32;
  if ((t = dict_find(iter, MESSAGE_KEY_FREEZING))) g_state.freezing = t->value->int32 != 0;

  if (got_weather) {
    g_state.has_weather = true;
    g_state.weather_ts = time(NULL);
    state_save_weather();
    APP_LOG(APP_LOG_LEVEL_INFO, "Weather: %d deg, code %d, sun %d-%d, lat %d", g_state.temp,
            g_state.weather, g_state.sunrise_min, g_state.sunset_min, g_state.latitude);
  }
  prv_refresh();
}

static void prv_inbox_dropped(AppMessageResult reason, void *context) {
  APP_LOG(APP_LOG_LEVEL_WARNING, "Message dropped: %d", reason);
}

// ---------------------------------------------------------------- services

static void prv_tick_handler(struct tm *tick_time, TimeUnits units_changed) {
  g_state.now = *tick_time;
  g_state.now_ts = time(NULL);
  prv_refresh();
  if (tick_time->tm_min % 30 == 0) prv_request_weather();
  // Low on "air": skip the minute bubbles to save battery (a flick still works).
  if (g_state.battery_pct >= ANIM_MIN_BATTERY || g_state.charging) {
    prv_start_anim(ANIM_BUBBLES, BUBBLE_FRAMES);
  }
}

static void prv_battery_handler(BatteryChargeState charge) {
  g_state.battery_pct = charge.charge_percent;
  g_state.charging = charge.is_charging;
  hud_mark_dirty();
}

// ---------------------------------------------------------------- window

static void prv_window_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  const GRect bounds = layer_get_bounds(root);
  layout_init(bounds);
  layer_add_child(root, scene_create(g_layout.view));
  layer_add_child(root, hud_create(bounds));
}

static void prv_window_unload(Window *window) {
  hud_destroy();
  scene_destroy();
}

static void prv_init(void) {
  state_init();

  const time_t now = time(NULL);
  g_state.now = *localtime(&now);
  g_state.now_ts = now;
  prv_battery_handler(battery_state_service_peek());

  s_window = window_create();
  window_set_window_handlers(s_window, (WindowHandlers){
    .load = prv_window_load,
    .unload = prv_window_unload,
  });
  window_stack_push(s_window, true);
  prv_refresh();

  tick_timer_service_subscribe(MINUTE_UNIT, prv_tick_handler);
  battery_state_service_subscribe(prv_battery_handler);
  accel_tap_service_subscribe(prv_tap_handler);

  app_message_register_inbox_received(prv_inbox_received);
  app_message_register_inbox_dropped(prv_inbox_dropped);
  app_message_open(128, 64);
}

static void prv_deinit(void) {
  if (s_anim_timer) app_timer_cancel(s_anim_timer);
  tick_timer_service_unsubscribe();
  battery_state_service_unsubscribe();
  accel_tap_service_unsubscribe();
  app_message_deregister_callbacks();
  window_destroy(s_window);
}

int main(void) {
  prv_init();
  app_event_loop();
  prv_deinit();
}
