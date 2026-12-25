#include "ui_complete.h"
#include "model.h"
#include "ui_home.h"

static Window *s_window = NULL;
static Layer *s_canvas = NULL;
static uint8_t s_routine_idx = 0;
static uint8_t s_done_steps = 0;
static uint8_t s_total_steps = 0;
static uint16_t s_elapsed_sec = 0;

static void prv_draw_checkmark(GContext *ctx, GPoint c, int r, GColor color) {
  graphics_context_set_stroke_color(ctx, color);
  graphics_context_set_stroke_width(ctx, 4);
  GPoint p1 = GPoint(c.x - r / 2, c.y);
  GPoint p2 = GPoint(c.x - r / 8, c.y + r / 2 - 1);
  GPoint p3 = GPoint(c.x + r / 2 + 1, c.y - r / 2 + 1);
  graphics_draw_line(ctx, p1, p2);
  graphics_draw_line(ctx, p2, p3);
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

  int split_y = bounds.size.h / 2;

  /* Top colored celebration band */
  graphics_context_set_fill_color(ctx, accent);
  graphics_fill_rect(ctx, GRect(0, 0, bounds.size.w, split_y), 0, GCornerNone);

#if PBL_DISPLAY_WIDTH >= 200
  int badge_r = 24;
  int badge_cy = 34;
  const char *head_font = FONT_KEY_GOTHIC_28_BOLD;
  int head_y = 62;
  int name_y = 90;
#else
  int badge_r = 18;
  int badge_cy = 24;
  const char *head_font = FONT_KEY_GOTHIC_24_BOLD;
  int head_y = 43;
  int name_y = 65;
#endif

  graphics_context_set_fill_color(ctx, accent_fg);
  graphics_fill_circle(ctx, GPoint(bounds.size.w / 2, badge_cy), badge_r);
  prv_draw_checkmark(ctx, GPoint(bounds.size.w / 2, badge_cy), badge_r - 6, accent);

  const char *heading = (s_done_steps == s_total_steps && s_total_steps > 0)
                            ? "All Done!"
                            : "Finished!";
  graphics_context_set_text_color(ctx, accent_fg);
  graphics_draw_text(ctx,
                     heading,
                     fonts_get_system_font(head_font),
                     GRect(8, head_y, bounds.size.w - 16, 30),
                     GTextOverflowModeFill,
                     GTextAlignmentCenter,
                     NULL);
  graphics_draw_text(ctx,
                     r->name,
                     fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD),
                     GRect(8, name_y, bounds.size.w - 16, 18),
                     GTextOverflowModeTrailingEllipsis,
                     GTextAlignmentCenter,
                     NULL);

  /* Bottom white summary card */
  graphics_context_set_fill_color(ctx, GColorWhite);
  graphics_fill_rect(ctx, GRect(0, split_y, bounds.size.w, bounds.size.h - split_y),
                     0, GCornerNone);

  char steps_str[24];
  char time_str[24];
  char tbuf[12];
  snprintf(steps_str, sizeof(steps_str), "Steps: %d/%d", (int)s_done_steps, (int)s_total_steps);
  model_format_duration(s_elapsed_sec, tbuf, sizeof(tbuf));
  snprintf(time_str, sizeof(time_str), "Time: %s", tbuf);

  int info_y = split_y + 10;
  graphics_context_set_text_color(ctx, GColorBlack);
  graphics_draw_text(ctx,
                     steps_str,
                     fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD),
                     GRect(10, info_y, bounds.size.w - 20, 22),
                     GTextOverflowModeFill,
                     GTextAlignmentCenter,
                     NULL);
  graphics_context_set_text_color(ctx, PBL_IF_COLOR_ELSE(GColorDarkGray, GColorBlack));
  graphics_draw_text(ctx,
                     time_str,
                     fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD),
                     GRect(10, info_y + 22, bounds.size.w - 20, 18),
                     GTextOverflowModeFill,
                     GTextAlignmentCenter,
                     NULL);

  /* Streak pill */
  int pill_y = info_y + 44;
  int pill_h = 26;
  GRect pill = GRect(16, pill_y, bounds.size.w - 32, pill_h);
  graphics_context_set_fill_color(ctx, PBL_IF_COLOR_ELSE(GColorOxfordBlue, GColorBlack));
  graphics_fill_rect(ctx, pill, pill_h / 2, GCornersAll);

  char streak_str[28];
  if (s_done_steps == 0) {
    snprintf(streak_str, sizeof(streak_str), "No steps completed");
  } else if (st->streak_days == 1) {
    snprintf(streak_str, sizeof(streak_str), "Streak: 1 day!");
  } else {
    snprintf(streak_str, sizeof(streak_str), "Streak: %d days!", (int)st->streak_days);
  }
  graphics_context_set_text_color(ctx, GColorWhite);
  graphics_draw_text(ctx,
                     streak_str,
                     fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD),
                     GRect(pill.origin.x + 6, pill.origin.y + 4, pill.size.w - 12, 18),
                     GTextOverflowModeTrailingEllipsis,
                     GTextAlignmentCenter,
                     NULL);

#if PBL_DISPLAY_WIDTH >= 200
  graphics_context_set_text_color(ctx, PBL_IF_COLOR_ELSE(GColorDarkGray, GColorBlack));
#if defined(PBL_TOUCH)
  const char *close_hint = touch_service_is_enabled()
                               ? "Tap or SELECT to finish"
                               : "Press SELECT to finish";
#else
  const char *close_hint = "Press SELECT to finish";
#endif
  graphics_draw_text(ctx,
                     close_hint,
                     fonts_get_system_font(FONT_KEY_GOTHIC_14),
                     GRect(8, bounds.size.h - 22, bounds.size.w - 16, 18),
                     GTextOverflowModeFill,
                     GTextAlignmentCenter,
                     NULL);
#endif
}

static void prv_dismiss(void) {
  window_stack_pop(true);
  ui_home_refresh(NULL);
}

static void prv_close(ClickRecognizerRef rec, void *ctx) {
  (void)rec;
  (void)ctx;
  prv_dismiss();
}

#if defined(PBL_TOUCH)
static void prv_tap_handler(const Recognizer *recognizer, RecognizerEvent event, void *user_data) {
  (void)recognizer;
  (void)user_data;
  if (event == RecognizerEvent_Completed) {
    prv_dismiss();
  }
}

static void prv_swipe_handler(const Recognizer *recognizer, RecognizerEvent event,
                              void *user_data) {
  (void)user_data;
  if (event == RecognizerEvent_Completed &&
      swipe_recognizer_get_direction(recognizer) == SwipeDirection_Right) {
    prv_dismiss();
  }
}
#endif

static void prv_click_config(void *ctx) {
  (void)ctx;
  window_single_click_subscribe(BUTTON_ID_SELECT, prv_close);
  window_single_click_subscribe(BUTTON_ID_BACK, prv_close);
}

static void prv_window_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(root);

  if (s_done_steps > 0) {
    model_mark_completed(s_routine_idx);
  }

  s_canvas = layer_create(bounds);
  layer_set_update_proc(s_canvas, prv_canvas_update);
  layer_add_child(root, s_canvas);

  static const uint32_t done_segments[] = { 80, 60, 80, 60, 180 };
  VibePattern pat = {
    .durations = done_segments,
    .num_segments = ARRAY_LENGTH(done_segments),
  };
  vibes_enqueue_custom_pattern(pat);
  light_enable_interaction();

#if defined(PBL_TOUCH)
  if (touch_service_is_enabled()) {
    window_set_touch_bridge_disabled(window, true);
    window_attach_recognizer(window, tap_recognizer_create(prv_tap_handler, NULL));
    window_attach_recognizer(
        window, swipe_recognizer_create(prv_swipe_handler, NULL, SwipeDirection_Right));
  }
#endif
}

static void prv_window_unload(Window *window) {
  (void)window;
  if (s_canvas) {
    layer_destroy(s_canvas);
    s_canvas = NULL;
  }
  window_destroy(s_window);
  s_window = NULL;
}

void ui_complete_push(uint8_t routine_idx, uint8_t done_steps, uint8_t total_steps,
                      uint16_t total_elapsed_sec) {
  if (s_window) {
    window_stack_remove(s_window, false);
  }
  s_routine_idx = routine_idx;
  s_done_steps = done_steps;
  s_total_steps = total_steps;
  s_elapsed_sec = total_elapsed_sec;

  s_window = window_create();
  window_set_background_color(s_window, GColorWhite);
  window_set_click_config_provider(s_window, prv_click_config);
  window_set_window_handlers(s_window, (WindowHandlers){
    .load = prv_window_load,
    .unload = prv_window_unload,
  });
  window_stack_push(s_window, true);
}
