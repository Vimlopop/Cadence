#include "model.h"

static AppModel s_model;
static bool s_loaded = false;

static void prv_set_step(Routine *r, uint8_t idx, const char *name, uint16_t duration_sec) {
  if (!r || idx >= MAX_STEPS) {
    return;
  }
  strncpy(r->steps[idx].name, name, STEP_NAME_LEN - 1);
  r->steps[idx].name[STEP_NAME_LEN - 1] = '\0';
  r->steps[idx].duration_sec = duration_sec;
}

static void prv_load_defaults(void) {
  memset(&s_model, 0, sizeof(s_model));
  s_model.touch_enabled = true;
  s_model.routine_count = 3;

  /* 1. Morning Routine (auto-start 07:00 everyday, Amber) */
  Routine *r0 = &s_model.routines[0];
  r0->id = 1;
  strncpy(r0->name, "Morning Routine", ROUTINE_NAME_LEN - 1);
  r0->color_id = 0;
  r0->auto_start = 1;
  r0->start_hour = 7;
  r0->start_min = 0;
  r0->days_mask = 0x7F;
  r0->auto_advance = 0;
  r0->step_count = 5;
  prv_set_step(r0, 0, "Drink Water", 0);
  prv_set_step(r0, 1, "Make Bed", 120);
  prv_set_step(r0, 2, "Stretch", 300);
  prv_set_step(r0, 3, "Brush Teeth", 120);
  prv_set_step(r0, 4, "Plan Top 3", 180);

  /* 2. Deep Work (manual, 09:30 weekdays, Sky Blue) */
  Routine *r1 = &s_model.routines[1];
  r1->id = 2;
  strncpy(r1->name, "Deep Work", ROUTINE_NAME_LEN - 1);
  r1->color_id = 1;
  r1->auto_start = 0;
  r1->start_hour = 9;
  r1->start_min = 30;
  r1->days_mask = 0x3E; /* Mon-Fri */
  r1->auto_advance = 0;
  r1->step_count = 3;
  prv_set_step(r1, 0, "Phone Away", 0);
  prv_set_step(r1, 1, "Focus Sprint", 1500);
  prv_set_step(r1, 2, "Walk & Water", 300);

  /* 3. Evening Wind-Down (auto-start 21:30 everyday, Violet) */
  Routine *r2 = &s_model.routines[2];
  r2->id = 3;
  strncpy(r2->name, "Evening Wind-Down", ROUTINE_NAME_LEN - 1);
  r2->color_id = 3;
  r2->auto_start = 1;
  r2->start_hour = 21;
  r2->start_min = 30;
  r2->days_mask = 0x7F;
  r2->auto_advance = 0;
  r2->step_count = 4;
  prv_set_step(r2, 0, "Prep Tomorrow", 180);
  prv_set_step(r2, 1, "Tidy Space", 120);
  prv_set_step(r2, 2, "Brush & Floss", 180);
  prv_set_step(r2, 3, "Read Book", 900);

  for (uint8_t i = 0; i < s_model.routine_count; i++) {
    s_model.stats[i].routine_id = s_model.routines[i].id;
  }
}

AppModel *model_get(void) {
  if (!s_loaded) {
    model_load();
  }
  return &s_model;
}

bool model_touch_enabled(void) {
#if defined(PBL_TOUCH)
  return model_get()->touch_enabled && touch_service_is_enabled();
#else
  return false;
#endif
}

void model_load(void) {
  memset(&s_model, 0, sizeof(s_model));
  s_loaded = true;

  bool valid = persist_exists(PERSIST_KEY_VERSION) &&
               (persist_read_int(PERSIST_KEY_VERSION) == MODEL_SCHEMA_VERSION) &&
               persist_exists(PERSIST_KEY_COUNT);

  if (!valid) {
    prv_load_defaults();
    model_save_routines();
    model_save_stats();
    return;
  }

  s_model.touch_enabled = !persist_exists(PERSIST_KEY_TOUCH_ENABLED) ||
                          persist_read_bool(PERSIST_KEY_TOUCH_ENABLED);
  int count = persist_read_int(PERSIST_KEY_COUNT);
  if (count < 0) {
    count = 0;
  }
  if (count > MAX_ROUTINES) {
    count = MAX_ROUTINES;
  }
  s_model.routine_count = (uint8_t)count;

  for (uint8_t i = 0; i < s_model.routine_count; i++) {
    uint32_t key = (uint32_t)(PERSIST_KEY_ROUTINE_BASE + i);
    if (persist_exists(key)) {
      int read = persist_read_data(key, &s_model.routines[i], sizeof(Routine));
      if (read != (int)sizeof(Routine)) {
        prv_load_defaults();
        model_save_routines();
        model_save_stats();
        return;
      }
      if (s_model.routines[i].step_count > MAX_STEPS) {
        s_model.routines[i].step_count = MAX_STEPS;
      }
      s_model.routines[i].name[ROUTINE_NAME_LEN - 1] = '\0';
      if (s_model.routines[i].color_id >= NUM_COLORS) {
        s_model.routines[i].color_id = 0;
      }
    } else {
      prv_load_defaults();
      model_save_routines();
      model_save_stats();
      return;
    }
  }

  if (persist_exists(PERSIST_KEY_STATS)) {
    int stats_read = persist_read_data(PERSIST_KEY_STATS, s_model.stats, sizeof(s_model.stats));
    if (stats_read != (int)sizeof(s_model.stats)) {
      memset(s_model.stats, 0, sizeof(s_model.stats));
    }
  }

  /* Ensure stats routine_id slots stay aligned */
  for (uint8_t i = 0; i < s_model.routine_count; i++) {
    if (s_model.stats[i].routine_id != s_model.routines[i].id) {
      s_model.stats[i].routine_id = s_model.routines[i].id;
      s_model.stats[i].last_completed_ymd = 0;
      s_model.stats[i].streak_days = 0;
      s_model.stats[i].total_completions = 0;
    }
  }
}

void model_save_routines(void) {
  persist_write_int(PERSIST_KEY_VERSION, MODEL_SCHEMA_VERSION);
  persist_write_int(PERSIST_KEY_COUNT, (int32_t)s_model.routine_count);
  persist_write_bool(PERSIST_KEY_TOUCH_ENABLED, s_model.touch_enabled);
  for (uint8_t i = 0; i < MAX_ROUTINES; i++) {
    uint32_t key = (uint32_t)(PERSIST_KEY_ROUTINE_BASE + i);
    if (i < s_model.routine_count) {
      persist_write_data(key, &s_model.routines[i], sizeof(Routine));
    } else if (persist_exists(key)) {
      persist_delete(key);
    }
  }
}

void model_save_stats(void) {
  persist_write_data(PERSIST_KEY_STATS, s_model.stats, sizeof(s_model.stats));
}

void model_replace_routines(const Routine *new_routines, uint8_t new_count) {
  if (new_count > MAX_ROUTINES) {
    new_count = MAX_ROUTINES;
  }

  RoutineStats old_stats[MAX_ROUTINES];
  memcpy(old_stats, s_model.stats, sizeof(old_stats));
  uint8_t old_count = s_model.routine_count;

  memset(s_model.routines, 0, sizeof(s_model.routines));
  memset(s_model.stats, 0, sizeof(s_model.stats));
  s_model.routine_count = new_count;

  for (uint8_t i = 0; i < new_count; i++) {
    s_model.routines[i] = new_routines[i];
    s_model.stats[i].routine_id = new_routines[i].id;

    /* Preserve stats matching by routine id */
    for (uint8_t j = 0; j < old_count; j++) {
      if (old_stats[j].routine_id == new_routines[i].id && new_routines[i].id != 0) {
        s_model.stats[i] = old_stats[j];
        break;
      }
    }
  }

  model_save_routines();
  model_save_stats();
}

static uint32_t prv_tm_to_ymd(const struct tm *t) {
  if (!t) {
    return 0;
  }
  uint32_t year = (uint32_t)(t->tm_year + 1900);
  uint32_t month = (uint32_t)(t->tm_mon + 1);
  uint32_t day = (uint32_t)t->tm_mday;
  return year * 10000U + month * 100U + day;
}

uint32_t model_today_ymd(void) {
  time_t now = time(NULL);
  struct tm *t = localtime(&now);
  return prv_tm_to_ymd(t);
}

uint32_t model_yesterday_ymd(void) {
  time_t yest = time(NULL) - 86400;
  struct tm *t = localtime(&yest);
  return prv_tm_to_ymd(t);
}

bool model_is_completed_today(uint8_t idx) {
  AppModel *m = model_get();
  if (idx >= m->routine_count) {
    return false;
  }
  return m->stats[idx].last_completed_ymd == model_today_ymd();
}

uint8_t model_completed_today_count(void) {
  AppModel *m = model_get();
  uint32_t today = model_today_ymd();
  uint8_t done = 0;
  for (uint8_t i = 0; i < m->routine_count; i++) {
    if (m->stats[i].last_completed_ymd == today) {
      done++;
    }
  }
  return done;
}

void model_mark_completed(uint8_t idx) {
  AppModel *m = model_get();
  if (idx >= m->routine_count) {
    return;
  }

  uint32_t today = model_today_ymd();
  uint32_t yesterday = model_yesterday_ymd();
  RoutineStats *st = &m->stats[idx];
  st->routine_id = m->routines[idx].id;

  if (st->last_completed_ymd == today) {
    /* Already completed today: keep streak, count completion */
  } else if (st->last_completed_ymd == yesterday) {
    st->streak_days = (uint16_t)(st->streak_days + 1);
  } else {
    st->streak_days = 1;
  }

  st->last_completed_ymd = today;
  st->total_completions = (uint16_t)(st->total_completions + 1);
  model_save_stats();
}

void model_format_time_hm(uint8_t hour, uint8_t min, char *buf, size_t len) {
  int h = (int)(hour % 24);
  int m = (int)(min % 60);
  if (clock_is_24h_style()) {
    snprintf(buf, len, "%02d:%02d", h, m);
  } else {
    int h12 = h % 12;
    if (h12 == 0) {
      h12 = 12;
    }
    snprintf(buf, len, "%d:%02d%s", h12, m, (h < 12) ? "a" : "p");
  }
}

void model_format_duration(uint16_t sec, char *buf, size_t len) {
  int total = (int)sec;
  if (total >= 3600) {
    int h = total / 3600;
    int m = (total % 3600) / 60;
    snprintf(buf, len, "%dh %02dm", h, m);
  } else {
    int m = total / 60;
    int s = total % 60;
    snprintf(buf, len, "%02d:%02d", m, s);
  }
}

uint16_t model_routine_total_sec(const Routine *r) {
  if (!r) {
    return 0;
  }
  uint32_t sum = 0;
  for (uint8_t i = 0; i < r->step_count && i < MAX_STEPS; i++) {
    sum += (uint32_t)r->steps[i].duration_sec;
  }
  if (sum > 65535U) {
    sum = 65535U;
  }
  return (uint16_t)sum;
}

GColor model_get_color(uint8_t color_id) {
#ifdef PBL_COLOR
  switch (color_id % NUM_COLORS) {
    case 0: return GColorChromeYellow;
    case 1: return GColorVividCerulean;
    case 2: return GColorIslamicGreen;
    case 3: return GColorVividViolet;
    case 4: return GColorSunsetOrange;
    case 5: return GColorTiffanyBlue;
    case 6: return GColorFolly;
    case 7: return GColorCobaltBlue;
    default: return GColorVividCerulean;
  }
#else
  (void)color_id;
  return GColorBlack;
#endif
}

GColor model_get_fg_color(uint8_t color_id) {
#ifdef PBL_COLOR
  switch (color_id % NUM_COLORS) {
    case 0: return GColorBlack;
    case 5: return GColorBlack;
    default: return GColorWhite;
  }
#else
  (void)color_id;
  return GColorWhite;
#endif
}
