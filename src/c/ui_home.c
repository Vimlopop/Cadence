#include "ui_home.h"
#include "model.h"
#include "ui_runner.h"
#include "wakeup_mgr.h"

#if PBL_DISPLAY_WIDTH >= 200
#define HOME_HEADER_H 30
#define HOME_ROW_H 62
#define HOME_TITLE_FONT FONT_KEY_GOTHIC_24_BOLD
#define HOME_SUB_FONT FONT_KEY_GOTHIC_14
#define HOME_CHECK_R 10
#else
#define HOME_HEADER_H 24
#define HOME_ROW_H 52
#define HOME_TITLE_FONT FONT_KEY_GOTHIC_18_BOLD
#define HOME_SUB_FONT FONT_KEY_GOTHIC_14
#define HOME_CHECK_R 9
#endif

static Window *s_window = NULL;
static StatusBarLayer *s_status_bar = NULL;
static Layer *s_header_layer = NULL;
static MenuLayer *s_menu_layer = NULL;
static Layer *s_toast_layer = NULL;
static AppTimer *s_toast_timer = NULL;
static char s_toast_text[28];
static bool s_toast_visible = false;

static void prv_toast_timer_cb(void *data) {
  (void)data;
  s_toast_timer = NULL;
  s_toast_visible = false;
  if (s_toast_layer) {
    layer_mark_dirty(s_toast_layer);
  }
}

static void prv_show_toast(const char *msg) {
  if (!msg || msg[0] == '\0') {
    return;
  }
  strncpy(s_toast_text, msg, sizeof(s_toast_text) - 1);
  s_toast_text[sizeof(s_toast_text) - 1] = '\0';
  s_toast_visible = true;
  if (s_toast_timer) {
    app_timer_cancel(s_toast_timer);
    s_toast_timer = NULL;
  }
  s_toast_timer = app_timer_register(2200, prv_toast_timer_cb, NULL);
  if (s_toast_layer) {
    layer_mark_dirty(s_toast_layer);
  }
}

static void prv_draw_checkmark(GContext *ctx, GPoint center, int r, GColor color) {
  graphics_context_set_stroke_color(ctx, color);
  graphics_context_set_stroke_width(ctx, 2);
  GPoint p1 = GPoint(center.x - r / 2, center.y);
  GPoint p2 = GPoint(center.x - r / 8, center.y + r / 2 - 1);
  GPoint p3 = GPoint(center.x + r / 2 + 1, center.y - r / 2 + 1);
  graphics_draw_line(ctx, p1, p2);
  graphics_draw_line(ctx, p2, p3);
}

static void prv_header_update(Layer *layer, GContext *ctx) {
  GRect bounds = layer_get_bounds(layer);
  graphics_context_set_fill_color(ctx, PBL_IF_COLOR_ELSE(GColorOxfordBlue, GColorBlack));
  graphics_fill_rect(ctx, bounds, 0, GCornerNone);

  graphics_context_set_text_color(ctx, GColorWhite);
  graphics_draw_text(ctx,
                     "Routines",
                     fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD),
                     GRect(10, (bounds.size.h - 22) / 2 - 2, bounds.size.w - 78, 22),
                     GTextOverflowModeTrailingEllipsis,
                     GTextAlignmentLeft,
                     NULL);

  AppModel *m = model_get();
  uint8_t done = model_completed_today_count();
  char badge[16];
#if PBL_DISPLAY_WIDTH >= 200
  snprintf(badge, sizeof(badge), "%d/%d done", (int)done, (int)m->routine_count);
  int pill_w = 66;
#else
  snprintf(badge, sizeof(badge), "%d/%d", (int)done, (int)m->routine_count);
  int pill_w = 40;
#endif
  int pill_h = bounds.size.h - 8;
  GRect pill = GRect(bounds.size.w - pill_w - 8, 4, pill_w, pill_h);
  GColor pill_bg = (m->routine_count > 0 && done == m->routine_count)
                       ? PBL_IF_COLOR_ELSE(GColorIslamicGreen, GColorWhite)
                       : PBL_IF_COLOR_ELSE(GColorCobaltBlue, GColorDarkGray);
  graphics_context_set_fill_color(ctx, pill_bg);
  graphics_fill_rect(ctx, pill, pill_h / 2, GCornersAll);

  GColor pill_fg = (m->routine_count > 0 && done == m->routine_count)
                       ? PBL_IF_COLOR_ELSE(GColorWhite, GColorBlack)
                       : GColorWhite;
  graphics_context_set_text_color(ctx, pill_fg);
  graphics_draw_text(ctx,
                     badge,
                     fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD),
                     GRect(pill.origin.x, pill.origin.y + (pill_h - 18) / 2 - 1, pill.size.w, 18),
                     GTextOverflowModeFill,
                     GTextAlignmentCenter,
                     NULL);
}

static void prv_toast_update(Layer *layer, GContext *ctx) {
  if (!s_toast_visible) {
    return;
  }
  GRect bounds = layer_get_bounds(layer);
  GRect box = GRect(8, bounds.size.h - 32, bounds.size.w - 16, 26);
  graphics_context_set_fill_color(ctx, PBL_IF_COLOR_ELSE(GColorOxfordBlue, GColorBlack));
  graphics_fill_rect(ctx, box, 6, GCornersAll);
  graphics_context_set_stroke_color(ctx, GColorWhite);
  graphics_context_set_stroke_width(ctx, 1);
  graphics_draw_round_rect(ctx, box, 6);

  graphics_context_set_text_color(ctx, GColorWhite);
  graphics_draw_text(ctx,
                     s_toast_text,
                     fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD),
                     GRect(box.origin.x + 6, box.origin.y + 4, box.size.w - 12, 18),
                     GTextOverflowModeTrailingEllipsis,
                     GTextAlignmentCenter,
                     NULL);
}

static uint16_t prv_menu_num_rows(MenuLayer *menu_layer, uint16_t section_index, void *ctx) {
  (void)menu_layer;
  (void)section_index;
  (void)ctx;
  AppModel *m = model_get();
  return (m->routine_count == 0) ? 1 : (uint16_t)m->routine_count;
}

static int16_t prv_menu_cell_height(MenuLayer *menu_layer, MenuIndex *cell_index, void *ctx) {
  (void)menu_layer;
  (void)cell_index;
  (void)ctx;
  return HOME_ROW_H;
}

static void prv_menu_draw_row(GContext *ctx, const Layer *cell_layer,
                              MenuIndex *cell_index, void *ctx_data) {
  (void)ctx_data;
  AppModel *m = model_get();
  GRect bounds = layer_get_bounds(cell_layer);
  bool highlighted = menu_cell_layer_is_highlighted(cell_layer);

  if (m->routine_count == 0) {
    graphics_context_set_fill_color(ctx, GColorWhite);
    graphics_fill_rect(ctx, bounds, 0, GCornerNone);
    graphics_context_set_text_color(ctx, GColorBlack);
    graphics_draw_text(ctx, "No routines yet",
                       fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD),
                       GRect(12, 6, bounds.size.w - 24, 22),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
    graphics_context_set_text_color(ctx, PBL_IF_COLOR_ELSE(GColorDarkGray, GColorBlack));
    graphics_draw_text(ctx, "Open settings in phone app",
                       fonts_get_system_font(FONT_KEY_GOTHIC_14),
                       GRect(8, 30, bounds.size.w - 16, 18),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
    return;
  }

  if (cell_index->row >= m->routine_count) {
    return;
  }

  const Routine *r = &m->routines[cell_index->row];
  const RoutineStats *st = &m->stats[cell_index->row];
  bool done_today = model_is_completed_today((uint8_t)cell_index->row);
  GColor accent = model_get_color(r->color_id);

  GColor bg = highlighted ? PBL_IF_COLOR_ELSE(GColorOxfordBlue, GColorBlack) : GColorWhite;
  GColor title_fg = highlighted ? GColorWhite : GColorBlack;
  GColor sub_fg = highlighted
                      ? PBL_IF_COLOR_ELSE(GColorLightGray, GColorWhite)
                      : PBL_IF_COLOR_ELSE(GColorDarkGray, GColorBlack);

  graphics_context_set_fill_color(ctx, bg);
  graphics_fill_rect(ctx, bounds, 0, GCornerNone);

  /* Left color accent bar */
  graphics_context_set_fill_color(ctx, accent);
  graphics_fill_rect(ctx, GRect(4, 7, 6, bounds.size.h - 14), 3, GCornersAll);

  /* Text area */
  int text_x = 16;
  int check_cx = bounds.size.w - HOME_CHECK_R - 10;
  int text_w = check_cx - HOME_CHECK_R - text_x - 6;

  int title_y = (HOME_ROW_H >= 60) ? 4 : 3;
  int title_h = (HOME_ROW_H >= 60) ? 28 : 22;
  graphics_context_set_text_color(ctx, title_fg);
  graphics_draw_text(ctx,
                     r->name,
                     fonts_get_system_font(HOME_TITLE_FONT),
                     GRect(text_x, title_y, text_w, title_h),
                     GTextOverflowModeTrailingEllipsis,
                     GTextAlignmentLeft,
                     NULL);

  /* Subtitle: schedule + step count + optional streak */
  char sub[44];
  if (r->auto_start && r->days_mask != 0) {
    char tbuf[10];
    model_format_time_hm(r->start_hour, r->start_min, tbuf, sizeof(tbuf));
    if (st->streak_days > 0) {
      snprintf(sub, sizeof(sub), "%s | %ds | %dd",
               tbuf, (int)r->step_count, (int)st->streak_days);
    } else {
      snprintf(sub, sizeof(sub), "Auto %s | %d steps", tbuf, (int)r->step_count);
    }
  } else {
    if (st->streak_days > 0) {
      snprintf(sub, sizeof(sub), "Manual | %ds | %dd",
               (int)r->step_count, (int)st->streak_days);
    } else {
      snprintf(sub, sizeof(sub), "Manual | %d steps", (int)r->step_count);
    }
  }

  int sub_y = (HOME_ROW_H >= 60) ? 35 : 27;
  graphics_context_set_text_color(ctx, sub_fg);
  graphics_draw_text(ctx,
                     sub,
                     fonts_get_system_font(HOME_SUB_FONT),
                     GRect(text_x, sub_y, text_w, 18),
                     GTextOverflowModeTrailingEllipsis,
                     GTextAlignmentLeft,
                     NULL);

  /* Right completion circle */
  GPoint check_center = GPoint(check_cx, bounds.size.h / 2);
  if (done_today) {
    graphics_context_set_fill_color(ctx, PBL_IF_COLOR_ELSE(GColorIslamicGreen, GColorBlack));
    graphics_fill_circle(ctx, check_center, HOME_CHECK_R);
    if (highlighted) {
      graphics_context_set_stroke_color(ctx, GColorWhite);
      graphics_context_set_stroke_width(ctx, 1);
      graphics_draw_circle(ctx, check_center, HOME_CHECK_R);
    }
    prv_draw_checkmark(ctx, check_center, HOME_CHECK_R, GColorWhite);
  } else {
    graphics_context_set_stroke_color(
        ctx,
        highlighted ? GColorWhite : PBL_IF_COLOR_ELSE(GColorLightGray, GColorBlack));
    graphics_context_set_stroke_width(ctx, 2);
    graphics_draw_circle(ctx, check_center, HOME_CHECK_R - 1);
  }

  /* Bottom separator for non-highlighted rows */
  if (!highlighted) {
    graphics_context_set_stroke_color(ctx, PBL_IF_COLOR_ELSE(GColorLightGray, GColorBlack));
    graphics_context_set_stroke_width(ctx, 1);
    graphics_draw_line(ctx, GPoint(16, bounds.size.h - 1),
                       GPoint(bounds.size.w - 8, bounds.size.h - 1));
  }
}

static void prv_menu_select_click(MenuLayer *menu_layer, MenuIndex *cell_index, void *ctx) {
  (void)menu_layer;
  (void)ctx;
  AppModel *m = model_get();
  if (m->routine_count == 0 || cell_index->row >= m->routine_count) {
    return;
  }
  ui_runner_push((uint8_t)cell_index->row);
}

static void prv_menu_select_long_click(MenuLayer *menu_layer, MenuIndex *cell_index, void *ctx) {
  (void)ctx;
  AppModel *m = model_get();
  if (m->routine_count == 0 || cell_index->row >= m->routine_count) {
    return;
  }
  Routine *r = &m->routines[cell_index->row];
  r->auto_start = r->auto_start ? 0 : 1;
  if (r->auto_start && r->days_mask == 0) {
    r->days_mask = 0x7F;
  }
  model_save_routines();
  wakeup_mgr_reschedule_all(false);
  vibes_short_pulse();
  menu_layer_reload_data(menu_layer);
  if (r->auto_start) {
    char toast[28];
    if (wakeup_mgr_format_next(toast, sizeof(toast))) {
      prv_show_toast(toast);
    } else {
      prv_show_toast("Auto-start ON");
    }
  } else {
    prv_show_toast("Auto-start OFF");
  }
}

static void prv_window_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(root);

  s_status_bar = status_bar_layer_create();
  status_bar_layer_set_colors(s_status_bar, GColorBlack, GColorWhite);
  status_bar_layer_set_separator_mode(s_status_bar, StatusBarLayerSeparatorModeNone);
  layer_add_child(root, status_bar_layer_get_layer(s_status_bar));

  s_header_layer = layer_create(GRect(0, STATUS_BAR_LAYER_HEIGHT, bounds.size.w, HOME_HEADER_H));
  layer_set_update_proc(s_header_layer, prv_header_update);
  layer_add_child(root, s_header_layer);

  int menu_y = STATUS_BAR_LAYER_HEIGHT + HOME_HEADER_H;
  s_menu_layer = menu_layer_create(GRect(0, menu_y, bounds.size.w, bounds.size.h - menu_y));
  menu_layer_set_callbacks(s_menu_layer, NULL, (MenuLayerCallbacks){
    .get_num_rows = prv_menu_num_rows,
    .get_cell_height = prv_menu_cell_height,
    .draw_row = prv_menu_draw_row,
    .select_click = prv_menu_select_click,
    .select_long_click = prv_menu_select_long_click,
  });
  menu_layer_set_click_config_onto_window(s_menu_layer, window);
  layer_add_child(root, menu_layer_get_layer(s_menu_layer));

  s_toast_layer = layer_create(bounds);
  layer_set_update_proc(s_toast_layer, prv_toast_update);
  layer_add_child(root, s_toast_layer);
}

static void prv_window_appear(Window *window) {
  (void)window;
  if (s_menu_layer) {
    menu_layer_reload_data(s_menu_layer);
  }
  if (s_header_layer) {
    layer_mark_dirty(s_header_layer);
  }
}

static void prv_window_unload(Window *window) {
  (void)window;
  if (s_toast_timer) {
    app_timer_cancel(s_toast_timer);
    s_toast_timer = NULL;
  }
  s_toast_visible = false;
  if (s_toast_layer) {
    layer_destroy(s_toast_layer);
    s_toast_layer = NULL;
  }
  if (s_menu_layer) {
    menu_layer_destroy(s_menu_layer);
    s_menu_layer = NULL;
  }
  if (s_header_layer) {
    layer_destroy(s_header_layer);
    s_header_layer = NULL;
  }
  if (s_status_bar) {
    status_bar_layer_destroy(s_status_bar);
    s_status_bar = NULL;
  }
  window_destroy(s_window);
  s_window = NULL;
}

void ui_home_push(bool animated) {
  if (s_window) {
    return;
  }
  s_window = window_create();
  window_set_background_color(s_window, GColorWhite);
  window_set_window_handlers(s_window, (WindowHandlers){
    .load = prv_window_load,
    .appear = prv_window_appear,
    .unload = prv_window_unload,
  });
  window_stack_push(s_window, animated);
}

void ui_home_refresh(const char *toast_msg) {
  if (s_menu_layer) {
    menu_layer_reload_data(s_menu_layer);
  }
  if (s_header_layer) {
    layer_mark_dirty(s_header_layer);
  }
  if (toast_msg) {
    prv_show_toast(toast_msg);
  }
}
