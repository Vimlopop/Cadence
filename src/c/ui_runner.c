#include "ui_runner.h"
#include "model.h"
#include "ui_complete.h"

#if PBL_DISPLAY_WIDTH >= 200
#define RUN_HEADER_H 26
#define RUN_STRIP_W 26
#define RUN_TITLE_FONT FONT_KEY_GOTHIC_24_BOLD
#define RUN_TIMER_FONT FONT_KEY_GOTHIC_28_BOLD
#define RUN_RING_SIZE 92
#define RUN_RING_INSET 8
#define RUN_BADGE_R 36
#else
#define RUN_HEADER_H 22
#define RUN_STRIP_W 20
#define RUN_TITLE_FONT FONT_KEY_GOTHIC_18_BOLD
#define RUN_TIMER_FONT FONT_KEY_GOTHIC_18_BOLD
#define RUN_RING_SIZE 60
#define RUN_RING_INSET 6
#define RUN_BADGE_R 24
#endif

static Window *s_window = NULL;
static StatusBarLayer *s_status_bar = NULL;
static Layer *s_canvas = NULL;
static AppTimer *s_timer = NULL;

static uint8_t s_routine_idx = 0;
static uint8_t s_step_idx = 0;
static uint8_t s_done_count = 0;
static bool s_step_done[MAX_STEPS];

static uint16_t s_step_duration = 0;
static uint16_t s_remaining_sec = 0;
static uint16_t s_total_elapsed_sec = 0;
static bool s_paused = false;
static bool s_timer_done = false;
static bool s_auto_advance_pending = false;
static uint8_t s_notice_ticks = 0;

static void prv_advance_step(bool mark_done);

static void prv_load_step(uint8_t idx) {
  AppModel *m = model_get();
  if (s_routine_idx >= m->routine_count) {
    return;
  }
  const Routine *r = &m->routines[s_routine_idx];
  if (idx >= r->step_count) {
    return;
  }
  s_step_idx = idx;
  s_step_duration = r->steps[idx].duration_sec;
  s_remaining_sec = s_step_duration;
  s_paused = false;
  s_timer_done = false;
  s_auto_advance_pending = false;
  s_notice_ticks = 0;
  if (s_canvas) {
    layer_mark_dirty(s_canvas);
  }
}

static void prv_timer_tick(void *data) {
  (void)data;
  s_timer = NULL;

  AppModel *m = model_get();
  if (s_routine_idx >= m->routine_count || !s_window) {
    return;
  }
  const Routine *r = &m->routines[s_routine_idx];

  if (s_notice_ticks > 0) {
    s_notice_ticks--;
  }

  if (s_auto_advance_pending) {
    s_auto_advance_pending = false;
    prv_advance_step(true);
    if (s_window) {
      s_timer = app_timer_register(1000, prv_timer_tick, NULL);
    }
    return;
  }

  if (!s_paused) {
    if (s_total_elapsed_sec < 65535U) {
      s_total_elapsed_sec++;
    }
    if (s_step_duration > 0 && !s_timer_done) {
      if (s_remaining_sec > 0) {
        s_remaining_sec--;
      }
      if (s_remaining_sec == 0) {
        s_timer_done = true;
        vibes_double_pulse();
        light_enable_interaction();
        if (r->auto_advance) {
          s_auto_advance_pending = true;
        }
      }
    }
  }

  if (s_canvas) {
    layer_mark_dirty(s_canvas);
  }
  s_timer = app_timer_register(1000, prv_timer_tick, NULL);
}

static void prv_finish_routine(void) {
  AppModel *m = model_get();
  if (s_routine_idx >= m->routine_count) {
    window_stack_pop(true);
    return;
  }
  const Routine *r = &m->routines[s_routine_idx];
  uint8_t idx = s_routine_idx;
  uint8_t done = s_done_count;
  uint8_t total = r->step_count;
  uint16_t elapsed = s_total_elapsed_sec;

  if (s_timer) {
    app_timer_cancel(s_timer);
    s_timer = NULL;
  }

  window_stack_pop(false);
  ui_complete_push(idx, done, total, elapsed);
}

static void prv_advance_step(bool mark_done) {
  AppModel *m = model_get();
  if (s_routine_idx >= m->routine_count) {
    return;
  }
  const Routine *r = &m->routines[s_routine_idx];

  if (mark_done && !s_step_done[s_step_idx]) {
    s_step_done[s_step_idx] = true;
    s_done_count++;
  }

  if ((uint8_t)(s_step_idx + 1) >= r->step_count) {
    prv_finish_routine();
    return;
  }

  prv_load_step((uint8_t)(s_step_idx + 1));
}

static void prv_go_prev_step(void) {
  if (s_step_idx == 0) {
    return;
  }
  vibes_short_pulse();
  prv_load_step((uint8_t)(s_step_idx - 1));
}

static void prv_draw_checkmark(GContext *ctx, GPoint c, int r, GColor color, int width) {
  graphics_context_set_stroke_color(ctx, color);
  graphics_context_set_stroke_width(ctx, width);
  GPoint p1 = GPoint(c.x - r / 2, c.y);
  GPoint p2 = GPoint(c.x - r / 8, c.y + r / 2 - 1);
  GPoint p3 = GPoint(c.x + r / 2 + 1, c.y - r / 2 + 1);
  graphics_draw_line(ctx, p1, p2);
  graphics_draw_line(ctx, p2, p3);
}

static void prv_draw_button_strip(GContext *ctx, GRect area, GColor accent, GColor accent_fg,
                                  bool is_timed) {
  int cx = area.origin.x + area.size.w / 2;
  int up_y = area.origin.y + area.size.h / 6;
  int mid_y = area.origin.y + area.size.h / 2;
  int dn_y = area.origin.y + (area.size.h * 5) / 6;

  graphics_context_set_stroke_color(ctx, PBL_IF_COLOR_ELSE(GColorLightGray, GColorBlack));
  graphics_context_set_stroke_width(ctx, 1);
  graphics_draw_line(ctx, GPoint(area.origin.x, area.origin.y + 6),
                     GPoint(area.origin.x, area.origin.y + area.size.h - 6));

  /* UP glyph: Play/Pause (timed) or Back arrow (untimed) */
  GColor icon_fg = PBL_IF_COLOR_ELSE(GColorDarkGray, GColorBlack);
  graphics_context_set_fill_color(ctx, icon_fg);
  graphics_context_set_stroke_color(ctx, icon_fg);
  graphics_context_set_stroke_width(ctx, 2);
  if (is_timed) {
    if (s_paused) {
      /* Play triangle */
      graphics_draw_line(ctx, GPoint(cx - 3, up_y - 5), GPoint(cx - 3, up_y + 5));
      graphics_draw_line(ctx, GPoint(cx - 3, up_y - 5), GPoint(cx + 4, up_y));
      graphics_draw_line(ctx, GPoint(cx - 3, up_y + 5), GPoint(cx + 4, up_y));
    } else {
      /* Pause bars */
      graphics_fill_rect(ctx, GRect(cx - 4, up_y - 5, 3, 10), 0, GCornerNone);
      graphics_fill_rect(ctx, GRect(cx + 1, up_y - 5, 3, 10), 0, GCornerNone);
    }
  } else {
    /* Back chevron */
    graphics_draw_line(ctx, GPoint(cx + 3, up_y - 5), GPoint(cx - 3, up_y));
    graphics_draw_line(ctx, GPoint(cx - 3, up_y), GPoint(cx + 3, up_y + 5));
  }

  /* SELECT glyph: filled circle with checkmark */
  int cr = (area.size.w >= 24) ? 9 : 7;
  graphics_context_set_fill_color(ctx, accent);
  graphics_fill_circle(ctx, GPoint(cx, mid_y), cr);
  prv_draw_checkmark(ctx, GPoint(cx, mid_y), cr - 2, accent_fg, 2);

  /* DOWN glyph: double chevron skip */
  graphics_context_set_stroke_color(ctx, icon_fg);
  graphics_context_set_stroke_width(ctx, 2);
  graphics_draw_line(ctx, GPoint(cx - 5, dn_y - 4), GPoint(cx - 1, dn_y));
  graphics_draw_line(ctx, GPoint(cx - 1, dn_y), GPoint(cx - 5, dn_y + 4));
  graphics_draw_line(ctx, GPoint(cx + 1, dn_y - 4), GPoint(cx + 5, dn_y));
  graphics_draw_line(ctx, GPoint(cx + 5, dn_y), GPoint(cx + 1, dn_y + 4));
}

static void prv_canvas_update(Layer *layer, GContext *ctx) {
  GRect bounds = layer_get_bounds(layer);
  AppModel *m = model_get();
  if (s_routine_idx >= m->routine_count) {
    return;
  }
  const Routine *r = &m->routines[s_routine_idx];
  if (s_step_idx >= r->step_count) {
    return;
  }
  const Step *st = &r->steps[s_step_idx];
  GColor accent = model_get_color(r->color_id);
  GColor accent_fg = model_get_fg_color(r->color_id);

  /* Header bar in routine color */
  graphics_context_set_fill_color(ctx, accent);
  graphics_fill_rect(ctx, GRect(0, 0, bounds.size.w, RUN_HEADER_H), 0, GCornerNone);

  char counter[12];
  snprintf(counter, sizeof(counter), "%d/%d", (int)(s_step_idx + 1), (int)r->step_count);
  graphics_context_set_text_color(ctx, accent_fg);
  graphics_draw_text(ctx,
                     r->name,
                     fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD),
                     GRect(8, (RUN_HEADER_H - 18) / 2 - 1, bounds.size.w - 48, 18),
                     GTextOverflowModeTrailingEllipsis,
                     GTextAlignmentLeft,
                     NULL);
  graphics_draw_text(ctx,
                     counter,
                     fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD),
                     GRect(bounds.size.w - 42, (RUN_HEADER_H - 18) / 2 - 1, 34, 18),
                     GTextOverflowModeFill,
                     GTextAlignmentRight,
                     NULL);

  /* White content area */
  int content_y = RUN_HEADER_H;
  int content_h = bounds.size.h - content_y;
  graphics_context_set_fill_color(ctx, GColorWhite);
  graphics_fill_rect(ctx, GRect(0, content_y, bounds.size.w, content_h), 0, GCornerNone);

  /* Right-edge button strip */
  int main_w = bounds.size.w - RUN_STRIP_W;
  prv_draw_button_strip(ctx,
                        GRect(main_w, content_y, RUN_STRIP_W, content_h),
                        accent, accent_fg, s_step_duration > 0);

  /* Segmented progress bar */
  int bar_pad = 8;
  int bar_y = content_y + 6;
  int bar_h = 5;
  int bar_total_w = main_w - bar_pad * 2;
  int n = (int)r->step_count;
  if (n > 0) {
    int gap = 2;
    int seg_w = (bar_total_w - gap * (n - 1)) / n;
    if (seg_w < 3) {
      seg_w = 3;
      gap = 1;
    }
    for (int i = 0; i < n; i++) {
      int sx = bar_pad + i * (seg_w + gap);
      GColor sc;
      if (i < (int)s_step_idx) {
        sc = s_step_done[i] ? accent : PBL_IF_COLOR_ELSE(GColorDarkGray, GColorBlack);
      } else if (i == (int)s_step_idx) {
        sc = GColorBlack;
      } else {
        sc = PBL_IF_COLOR_ELSE(GColorLightGray, GColorWhite);
      }
      graphics_context_set_fill_color(ctx, sc);
      graphics_fill_rect(ctx, GRect(sx, bar_y, seg_w, bar_h), 2, GCornersAll);
      if (i > (int)s_step_idx) {
#ifndef PBL_COLOR
        graphics_context_set_stroke_color(ctx, GColorBlack);
        graphics_context_set_stroke_width(ctx, 1);
        graphics_draw_round_rect(ctx, GRect(sx, bar_y, seg_w, bar_h), 2);
#endif
      }
    }
  }

  /* Step title */
#if PBL_DISPLAY_WIDTH >= 200
  int title_y = bar_y + bar_h + 4;
  int title_h = 50;
  int center_top = title_y + title_h + 2;
  int sub_y = content_y + content_h - 24;
#else
  int title_y = bar_y + bar_h + 2;
  int title_h = 38;
  int center_top = title_y + title_h + 1;
  int sub_y = content_y + content_h - 19;
#endif

  graphics_context_set_text_color(ctx, GColorBlack);
  graphics_draw_text(ctx,
                     st->name,
                     fonts_get_system_font(RUN_TITLE_FONT),
                     GRect(6, title_y, main_w - 12, title_h),
                     GTextOverflowModeTrailingEllipsis,
                     GTextAlignmentCenter,
                     NULL);

  /* Center visual: radial countdown ring OR check-off badge */
  int ring_cy = center_top + (sub_y - center_top) / 2;
  int center_x = main_w / 2;

  if (s_step_duration > 0) {
    GRect ring_box = GRect(center_x - RUN_RING_SIZE / 2,
                           ring_cy - RUN_RING_SIZE / 2,
                           RUN_RING_SIZE,
                           RUN_RING_SIZE);

    /* Background track */
    graphics_context_set_fill_color(ctx, PBL_IF_COLOR_ELSE(GColorLightGray, GColorWhite));
    graphics_fill_radial(ctx, ring_box, GOvalScaleModeFitCircle, RUN_RING_INSET,
                         0, TRIG_MAX_ANGLE);
#ifndef PBL_COLOR
    graphics_context_set_stroke_color(ctx, GColorBlack);
    graphics_context_set_stroke_width(ctx, 1);
    graphics_draw_circle(ctx, GPoint(center_x, ring_cy), RUN_RING_SIZE / 2);
#endif

    /* Remaining arc */
    GColor arc_color = accent;
    if (s_timer_done) {
      arc_color = PBL_IF_COLOR_ELSE(GColorIslamicGreen, GColorBlack);
    } else if (s_remaining_sec <= 10) {
      arc_color = PBL_IF_COLOR_ELSE(GColorChromeYellow, GColorBlack);
    }

    if (s_timer_done) {
      graphics_context_set_fill_color(ctx, arc_color);
      graphics_fill_radial(ctx, ring_box, GOvalScaleModeFitCircle, RUN_RING_INSET,
                           0, TRIG_MAX_ANGLE);
    } else if (s_remaining_sec > 0) {
      int32_t end_angle = (int32_t)(((int32_t)s_remaining_sec * TRIG_MAX_ANGLE) /
                                    (int32_t)s_step_duration);
      if (end_angle < 1) {
        end_angle = 1;
      }
      if (end_angle > TRIG_MAX_ANGLE) {
        end_angle = TRIG_MAX_ANGLE;
      }
      graphics_context_set_fill_color(ctx, arc_color);
      graphics_fill_radial(ctx, ring_box, GOvalScaleModeFitCircle, RUN_RING_INSET,
                           0, end_angle);
    }

    /* Countdown text inside ring */
    char tbuf[16];
    model_format_duration(s_remaining_sec, tbuf, sizeof(tbuf));
    int text_h = (RUN_RING_SIZE >= 90) ? 32 : 22;
    graphics_context_set_text_color(
        ctx, s_timer_done ? PBL_IF_COLOR_ELSE(GColorIslamicGreen, GColorBlack) : GColorBlack);
    graphics_draw_text(ctx,
                       tbuf,
                       fonts_get_system_font(RUN_TIMER_FONT),
                       GRect(ring_box.origin.x + 6, ring_cy - text_h / 2 - 2,
                             ring_box.size.w - 12, text_h),
                       GTextOverflowModeFill,
                       GTextAlignmentCenter,
                       NULL);
  } else {
    /* Untimed check-off circle badge */
    graphics_context_set_fill_color(ctx, accent);
    graphics_fill_circle(ctx, GPoint(center_x, ring_cy), RUN_BADGE_R);
    prv_draw_checkmark(ctx, GPoint(center_x, ring_cy), RUN_BADGE_R - 8, accent_fg, 4);
  }

  /* Status subtitle */
  const char *status_text = "";
  GColor status_color = PBL_IF_COLOR_ELSE(GColorDarkGray, GColorBlack);

  if (s_notice_ticks > 0) {
    status_text = "+1 min added";
    status_color = PBL_IF_COLOR_ELSE(GColorCobaltBlue, GColorBlack);
  } else if (s_step_duration == 0) {
#if defined(PBL_TOUCH)
    status_text = touch_service_is_enabled() ? "Tap check or SELECT" : "Press SELECT when done";
#else
    status_text = "Press SELECT when done";
#endif
  } else if (s_timer_done) {
#if defined(PBL_TOUCH)
    status_text = r->auto_advance
                      ? "Next step..."
                      : (touch_service_is_enabled() ? "Done! Tap or SELECT" : "Done! Press SELECT");
#else
    status_text = r->auto_advance ? "Next step..." : "Done! Press SELECT";
#endif
    status_color = PBL_IF_COLOR_ELSE(GColorIslamicGreen, GColorBlack);
  } else if (s_paused) {
    status_text = "PAUSED";
    status_color = PBL_IF_COLOR_ELSE(GColorChromeYellow, GColorBlack);
  } else {
#if defined(PBL_TOUCH)
    status_text = touch_service_is_enabled() ? "Tap: pause | SEL: done" : "Hold SEL: +1m";
#else
    status_text = "Hold SEL: +1m";
#endif
  }

  graphics_context_set_text_color(ctx, status_color);
  graphics_draw_text(ctx,
                     status_text,
                     fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD),
                     GRect(4, sub_y, main_w - 8, 18),
                     GTextOverflowModeTrailingEllipsis,
                     GTextAlignmentCenter,
                     NULL);
}

static void prv_action_complete(void) {
  vibes_short_pulse();
  prv_advance_step(true);
}

static void prv_action_extend_1m(void) {
  if (s_step_duration == 0) {
    return;
  }
  uint32_t new_rem = (uint32_t)s_remaining_sec + 60U;
  if (new_rem > 65535U) {
    new_rem = 65535U;
  }
  s_remaining_sec = (uint16_t)new_rem;
  if (s_remaining_sec > s_step_duration) {
    s_step_duration = s_remaining_sec;
  }
  s_timer_done = false;
  s_auto_advance_pending = false;
  s_notice_ticks = 2;
  vibes_short_pulse();
  if (s_canvas) {
    layer_mark_dirty(s_canvas);
  }
}

static void prv_action_toggle_pause(void) {
  if (s_step_duration == 0) {
    return;
  }
  s_paused = !s_paused;
  vibes_short_pulse();
  if (s_canvas) {
    layer_mark_dirty(s_canvas);
  }
}

static void prv_action_skip(void) {
  vibes_short_pulse();
  prv_advance_step(false);
}

static void prv_select_click(ClickRecognizerRef rec, void *ctx) {
  (void)rec;
  (void)ctx;
  prv_action_complete();
}

static void prv_select_long_click(ClickRecognizerRef rec, void *ctx) {
  (void)rec;
  (void)ctx;
  prv_action_extend_1m();
}

static void prv_up_click(ClickRecognizerRef rec, void *ctx) {
  (void)rec;
  (void)ctx;
  if (s_step_duration > 0) {
    prv_action_toggle_pause();
  } else {
    prv_go_prev_step();
  }
}

static void prv_up_long_click(ClickRecognizerRef rec, void *ctx) {
  (void)rec;
  (void)ctx;
  prv_go_prev_step();
}

static void prv_down_click(ClickRecognizerRef rec, void *ctx) {
  (void)rec;
  (void)ctx;
  prv_action_skip();
}

#if defined(PBL_TOUCH)
static void prv_tap_handler(const Recognizer *recognizer, RecognizerEvent event, void *user_data) {
  (void)user_data;
  if (event != RecognizerEvent_Completed || !s_window) {
    return;
  }
  GPoint pt = tap_recognizer_get_tap_point(recognizer);
  GRect bounds = layer_get_bounds(window_get_root_layer(s_window));
  int content_y = STATUS_BAR_LAYER_HEIGHT + RUN_HEADER_H;
  int content_h = bounds.size.h - content_y;

  if (pt.y < STATUS_BAR_LAYER_HEIGHT) {
    return;
  }
  if (pt.x >= bounds.size.w - RUN_STRIP_W - 12) {
    int rel_y = pt.y - content_y;
    if (rel_y < content_h / 3) {
      if (s_step_duration > 0) {
        prv_action_toggle_pause();
      } else {
        prv_go_prev_step();
      }
    } else if (rel_y < (content_h * 2) / 3) {
      prv_action_complete();
    } else {
      prv_action_skip();
    }
  } else {
    if (s_step_duration == 0 || s_timer_done) {
      prv_action_complete();
    } else {
      prv_action_toggle_pause();
    }
  }
}

static void prv_swipe_handler(const Recognizer *recognizer, RecognizerEvent event,
                              void *user_data) {
  (void)user_data;
  if (event != RecognizerEvent_Completed) {
    return;
  }
  SwipeDirection dir = swipe_recognizer_get_direction(recognizer);
  if (dir == SwipeDirection_Left) {
    prv_action_complete();
  } else if (dir == SwipeDirection_Right) {
    if (s_step_idx > 0) {
      prv_go_prev_step();
    } else {
      window_stack_pop(true);
    }
  } else if (dir == SwipeDirection_Up) {
    prv_action_extend_1m();
  } else if (dir == SwipeDirection_Down) {
    prv_action_skip();
  }
}
#endif

static void prv_click_config(void *ctx) {
  (void)ctx;
  window_single_click_subscribe(BUTTON_ID_SELECT, prv_select_click);
  window_long_click_subscribe(BUTTON_ID_SELECT, 600, prv_select_long_click, NULL);
  window_single_click_subscribe(BUTTON_ID_UP, prv_up_click);
  window_long_click_subscribe(BUTTON_ID_UP, 600, prv_up_long_click, NULL);
  window_single_click_subscribe(BUTTON_ID_DOWN, prv_down_click);
}

static void prv_window_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(root);
  AppModel *m = model_get();
  GColor accent = GColorBlack;
  GColor accent_fg = GColorWhite;
  if (s_routine_idx < m->routine_count) {
    accent = model_get_color(m->routines[s_routine_idx].color_id);
    accent_fg = model_get_fg_color(m->routines[s_routine_idx].color_id);
  }

  s_status_bar = status_bar_layer_create();
  status_bar_layer_set_colors(s_status_bar, accent, accent_fg);
  status_bar_layer_set_separator_mode(s_status_bar, StatusBarLayerSeparatorModeNone);
  layer_add_child(root, status_bar_layer_get_layer(s_status_bar));

  s_canvas = layer_create(GRect(0, STATUS_BAR_LAYER_HEIGHT,
                                bounds.size.w, bounds.size.h - STATUS_BAR_LAYER_HEIGHT));
  layer_set_update_proc(s_canvas, prv_canvas_update);
  layer_add_child(root, s_canvas);

  s_timer = app_timer_register(1000, prv_timer_tick, NULL);

#if defined(PBL_TOUCH)
  if (touch_service_is_enabled()) {
    window_set_touch_bridge_disabled(window, true);
    window_attach_recognizer(window, tap_recognizer_create(prv_tap_handler, NULL));
    window_attach_recognizer(
        window,
        swipe_recognizer_create(
            prv_swipe_handler, NULL,
            SwipeDirection_Left | SwipeDirection_Right | SwipeDirection_Up | SwipeDirection_Down));
  }
#endif
}

static void prv_window_unload(Window *window) {
  (void)window;
  if (s_timer) {
    app_timer_cancel(s_timer);
    s_timer = NULL;
  }
  if (s_canvas) {
    layer_destroy(s_canvas);
    s_canvas = NULL;
  }
  if (s_status_bar) {
    status_bar_layer_destroy(s_status_bar);
    s_status_bar = NULL;
  }
  window_destroy(s_window);
  s_window = NULL;
}

void ui_runner_push(uint8_t routine_idx) {
  AppModel *m = model_get();
  if (routine_idx >= m->routine_count || m->routines[routine_idx].step_count == 0) {
    return;
  }
  if (s_window) {
    window_stack_remove(s_window, false);
  }

  s_routine_idx = routine_idx;
  s_done_count = 0;
  s_total_elapsed_sec = 0;
  memset(s_step_done, 0, sizeof(s_step_done));
  prv_load_step(0);

  s_window = window_create();
  window_set_background_color(s_window, GColorWhite);
  window_set_click_config_provider(s_window, prv_click_config);
  window_set_window_handlers(s_window, (WindowHandlers){
    .load = prv_window_load,
    .unload = prv_window_unload,
  });
  window_stack_push(s_window, true);
}
