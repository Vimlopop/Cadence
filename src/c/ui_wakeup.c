#include "ui_wakeup.h"
#include "model.h"
#include "ui_runner.h"
#include "wakeup_mgr.h"

static Window *s_window = NULL;
static Layer *s_canvas = NULL;
static AppTimer *s_close_timer = NULL;
static uint8_t s_routine_idx = 0;
static bool s_is_snooze = false;
static bool s_snoozed = false;

static void prv_close_timer_cb(void *data) {
  (void)data;
  s_close_timer = NULL;
  window_stack_pop_all(true);
}

static void prv_draw_bell_icon(GContext *ctx, GPoint c, int r, GColor fg) {
  graphics_context_set_fill_color(ctx, fg);
  graphics_context_set_stroke_color(ctx, fg);
  graphics_context_set_stroke_width(ctx, 2);

  /* Dome */
  graphics_fill_circle(ctx, GPoint(c.x, c.y - 1), r - 2);
  /* Base rim */
  graphics_fill_rect(ctx, GRect(c.x - r, c.y + r / 2 - 2, r * 2, 4), 2, GCornersAll);
  /* Clapper */
  graphics_fill_circle(ctx, GPoint(c.x, c.y + r / 2 + 4), 2);
  /* Top handle */
  graphics_draw_circle(ctx, GPoint(c.x, c.y - r + 1), 2);
}

static void prv_canvas_update(Layer *layer, GContext *ctx) {
  GRect bounds = layer_get_bounds(layer);
  AppModel *m = model_get();
  if (s_routine_idx >= m->routine_count) {
    return;
  }
  const Routine *r = &m->routines[s_routine_idx];
  const RoutineStats *st = &m->stats[s_routine_idx];
  GColor accent = model_get_color(r->color_id);
  GColor accent_fg = model_get_fg_color(r->color_id);

  if (s_snoozed) {
    graphics_context_set_fill_color(ctx, PBL_IF_COLOR_ELSE(GColorOxfordBlue, GColorBlack));
    graphics_fill_rect(ctx, bounds, 0, GCornerNone);
    graphics_context_set_text_color(ctx, GColorWhite);
    graphics_draw_text(ctx,
                       "Snoozed",
                       fonts_get_system_font(FONT_KEY_GOTHIC_28_BOLD),
                       GRect(10, bounds.size.h / 2 - 34, bounds.size.w - 20, 34),
                       GTextOverflowModeFill,
                       GTextAlignmentCenter,
                       NULL);
    graphics_draw_text(ctx,
                       "See you in 5 min",
                       fonts_get_system_font(FONT_KEY_GOTHIC_18),
                       GRect(10, bounds.size.h / 2 + 4, bounds.size.w - 20, 26),
                       GTextOverflowModeFill,
                       GTextAlignmentCenter,
                       NULL);
    return;
  }

  int split_y = (bounds.size.h * 47) / 100;

  /* Top colored banner */
  graphics_context_set_fill_color(ctx, accent);
  graphics_fill_rect(ctx, GRect(0, 0, bounds.size.w, split_y), 0, GCornerNone);

#if PBL_DISPLAY_WIDTH >= 200
  prv_draw_bell_icon(ctx, GPoint(bounds.size.w / 2, 22), 9, accent_fg);
  int label_y = 36;
  int title_y = 54;
  const char *title_font = FONT_KEY_GOTHIC_28_BOLD;
  int title_h = split_y - title_y - 2;
  int legend_w = 60;
#else
  prv_draw_bell_icon(ctx, GPoint(bounds.size.w / 2, 16), 7, accent_fg);
  int label_y = 26;
  int title_y = 42;
  const char *title_font = FONT_KEY_GOTHIC_24_BOLD;
  int title_h = split_y - title_y - 2;
  int legend_w = 48;
#endif

  graphics_context_set_text_color(ctx, accent_fg);
  graphics_draw_text(ctx,
                     s_is_snooze ? "SNOOZE DONE" : "AUTO-START",
                     fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD),
                     GRect(8, label_y, bounds.size.w - 16, 18),
                     GTextOverflowModeFill,
                     GTextAlignmentCenter,
                     NULL);

  graphics_draw_text(ctx,
                     r->name,
                     fonts_get_system_font(title_font),
                     GRect(8, title_y, bounds.size.w - 16, title_h),
                     GTextOverflowModeTrailingEllipsis,
                     GTextAlignmentCenter,
                     NULL);

  /* Bottom white card */
  int bot_h = bounds.size.h - split_y;
  graphics_context_set_fill_color(ctx, GColorWhite);
  graphics_fill_rect(ctx, GRect(0, split_y, bounds.size.w, bot_h), 0, GCornerNone);

  /* Divider between info and button labels */
  int div_x = bounds.size.w - legend_w;
  graphics_context_set_stroke_color(ctx, PBL_IF_COLOR_ELSE(GColorLightGray, GColorBlack));
  graphics_context_set_stroke_width(ctx, 1);
  graphics_draw_line(ctx, GPoint(div_x, split_y + 10), GPoint(div_x, bounds.size.h - 10));

  /* Routine info */
  uint16_t total_sec = model_routine_total_sec(r);
  char line1[24];
  char line2[24];
  snprintf(line1, sizeof(line1), "%d steps", (int)r->step_count);
  if (total_sec > 0) {
    int mins = (int)((total_sec + 59) / 60);
    snprintf(line2, sizeof(line2), "~%d min total", mins);
  } else {
    snprintf(line2, sizeof(line2), "Check-off list");
  }

  int info_w = div_x - 14;
  int info_y = split_y + (bot_h - 62) / 2;
  graphics_context_set_text_color(ctx, GColorBlack);
  graphics_draw_text(ctx,
                     line1,
                     fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD),
                     GRect(10, info_y, info_w, 22),
                     GTextOverflowModeTrailingEllipsis,
                     GTextAlignmentLeft,
                     NULL);
  graphics_context_set_text_color(ctx, PBL_IF_COLOR_ELSE(GColorDarkGray, GColorBlack));
  graphics_draw_text(ctx,
                     line2,
                     fonts_get_system_font(FONT_KEY_GOTHIC_14),
                     GRect(10, info_y + 22, info_w, 18),
                     GTextOverflowModeTrailingEllipsis,
                     GTextAlignmentLeft,
                     NULL);

  char streak[24];
  if (st->streak_days > 0) {
    snprintf(streak, sizeof(streak), "%d day streak!", (int)st->streak_days);
  } else {
    snprintf(streak, sizeof(streak), "Build your habit");
  }
  graphics_context_set_text_color(ctx, PBL_IF_COLOR_ELSE(GColorOxfordBlue, GColorBlack));
  graphics_draw_text(ctx,
                     streak,
                     fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD),
                     GRect(10, info_y + 42, info_w, 18),
                     GTextOverflowModeTrailingEllipsis,
                     GTextAlignmentLeft,
                     NULL);

  /* Right edge button labels */
  int up_y = split_y + bot_h / 6 - 9;
  int sel_y = split_y + bot_h / 2 - 12;
  int down_y = split_y + (bot_h * 5) / 6 - 9;

  graphics_context_set_text_color(ctx, PBL_IF_COLOR_ELSE(GColorDarkGray, GColorBlack));
  graphics_draw_text(ctx,
                     "Skip",
                     fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD),
                     GRect(div_x + 2, up_y, legend_w - 6, 18),
                     GTextOverflowModeFill,
                     GTextAlignmentCenter,
                     NULL);

  GRect start_pill = GRect(div_x + 5, sel_y, legend_w - 10, 24);
  graphics_context_set_fill_color(ctx, accent);
  graphics_fill_rect(ctx, start_pill, 6, GCornersAll);
  graphics_context_set_text_color(ctx, accent_fg);
  graphics_draw_text(ctx,
                     "Start",
                     fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD),
                     GRect(start_pill.origin.x, start_pill.origin.y + 3, start_pill.size.w, 18),
                     GTextOverflowModeFill,
                     GTextAlignmentCenter,
                     NULL);

  graphics_context_set_text_color(ctx, PBL_IF_COLOR_ELSE(GColorDarkGray, GColorBlack));
  graphics_draw_text(ctx,
#if PBL_DISPLAY_WIDTH >= 200
                     "Snooze",
#else
                     "+5m",
#endif
                     fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD),
                     GRect(div_x + 2, down_y, legend_w - 6, 18),
                     GTextOverflowModeFill,
                     GTextAlignmentCenter,
                     NULL);
}

static void prv_start_routine(void) {
  if (s_snoozed) {
    return;
  }
  uint8_t idx = s_routine_idx;
  window_stack_pop(false);
  ui_runner_push(idx);
}

static void prv_trigger_snooze(void) {
  if (s_snoozed) {
    return;
  }
  wakeup_mgr_snooze(s_routine_idx, 300);
  vibes_short_pulse();
  s_snoozed = true;
  if (s_canvas) {
    layer_mark_dirty(s_canvas);
  }
  if (s_close_timer) {
    app_timer_cancel(s_close_timer);
  }
  s_close_timer = app_timer_register(1200, prv_close_timer_cb, NULL);
}

static void prv_select_click(ClickRecognizerRef rec, void *ctx) {
  (void)rec;
  (void)ctx;
  prv_start_routine();
}

static void prv_up_click(ClickRecognizerRef rec, void *ctx) {
  (void)rec;
  (void)ctx;
  if (s_snoozed) {
    return;
  }
  window_stack_pop(true);
}

static void prv_down_click(ClickRecognizerRef rec, void *ctx) {
  (void)rec;
  (void)ctx;
  prv_trigger_snooze();
}

#if defined(PBL_TOUCH)
static void prv_tap_handler(const Recognizer *recognizer, RecognizerEvent event, void *user_data) {
  (void)user_data;
  if (event != RecognizerEvent_Completed || s_snoozed || !s_window) {
    return;
  }
  GPoint pt = tap_recognizer_get_tap_point(recognizer);
  GRect bounds = layer_get_bounds(window_get_root_layer(s_window));
  int split_y = (bounds.size.h * 47) / 100;
  int bot_h = bounds.size.h - split_y;
#if PBL_DISPLAY_WIDTH >= 200
  int legend_w = 60;
#else
  int legend_w = 48;
#endif

  if (pt.y >= split_y && pt.x >= bounds.size.w - legend_w - 8) {
    int rel_y = pt.y - split_y;
    if (rel_y < bot_h / 3) {
      window_stack_pop(true);
    } else if (rel_y < (bot_h * 2) / 3) {
      prv_start_routine();
    } else {
      prv_trigger_snooze();
    }
  } else {
    prv_start_routine();
  }
}

static void prv_swipe_handler(const Recognizer *recognizer, RecognizerEvent event,
                              void *user_data) {
  (void)user_data;
  if (event != RecognizerEvent_Completed || s_snoozed) {
    return;
  }
  SwipeDirection dir = swipe_recognizer_get_direction(recognizer);
  if (dir == SwipeDirection_Left) {
    prv_start_routine();
  } else if (dir == SwipeDirection_Down) {
    prv_trigger_snooze();
  } else if (dir == SwipeDirection_Right) {
    window_stack_pop(true);
  }
}
#endif

static void prv_click_config(void *ctx) {
  (void)ctx;
  window_single_click_subscribe(BUTTON_ID_SELECT, prv_select_click);
  window_single_click_subscribe(BUTTON_ID_UP, prv_up_click);
  window_single_click_subscribe(BUTTON_ID_DOWN, prv_down_click);
}

static void prv_window_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(root);

  s_canvas = layer_create(bounds);
  layer_set_update_proc(s_canvas, prv_canvas_update);
  layer_add_child(root, s_canvas);

#if defined(PBL_TOUCH)
  if (touch_service_is_enabled()) {
    window_set_touch_bridge_disabled(window, true);
    window_attach_recognizer(window, tap_recognizer_create(prv_tap_handler, NULL));
    window_attach_recognizer(
        window,
        swipe_recognizer_create(prv_swipe_handler, NULL,
                                SwipeDirection_Left | SwipeDirection_Right | SwipeDirection_Down));
  }
#endif

  static const uint32_t wake_segments[] = { 120, 80, 120, 80, 200 };
  VibePattern pat = {
    .durations = wake_segments,
    .num_segments = ARRAY_LENGTH(wake_segments),
  };
  vibes_enqueue_custom_pattern(pat);
  light_enable_interaction();
}

static void prv_window_unload(Window *window) {
  (void)window;
  if (s_close_timer) {
    app_timer_cancel(s_close_timer);
    s_close_timer = NULL;
  }
  if (s_canvas) {
    layer_destroy(s_canvas);
    s_canvas = NULL;
  }
  window_destroy(s_window);
  s_window = NULL;
}

void ui_wakeup_push(uint8_t routine_idx, bool is_snooze) {
  AppModel *m = model_get();
  if (routine_idx >= m->routine_count) {
    return;
  }
  if (s_window) {
    window_stack_remove(s_window, false);
  }
  s_routine_idx = routine_idx;
  s_is_snooze = is_snooze;
  s_snoozed = false;

  s_window = window_create();
  window_set_background_color(s_window, GColorWhite);
  window_set_click_config_provider(s_window, prv_click_config);
  window_set_window_handlers(s_window, (WindowHandlers){
    .load = prv_window_load,
    .unload = prv_window_unload,
  });
  window_stack_push(s_window, true);
}
