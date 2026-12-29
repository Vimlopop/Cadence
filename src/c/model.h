#pragma once

#include <pebble.h>

#define MAX_ROUTINES 6
#define MAX_STEPS 10
#define ROUTINE_NAME_LEN 20
#define STEP_NAME_LEN 20
#define NUM_COLORS 8

#define PERSIST_KEY_VERSION 1
#define PERSIST_KEY_COUNT 2
#define PERSIST_KEY_STATS 3
#define PERSIST_KEY_TOUCH_ENABLED 4
#define PERSIST_KEY_ROUTINE_BASE 10
#define MODEL_SCHEMA_VERSION 1

typedef struct __attribute__((packed)) {
  char name[STEP_NAME_LEN];
  uint16_t duration_sec;
} Step;

typedef struct __attribute__((packed)) {
  uint16_t id;
  char name[ROUTINE_NAME_LEN];
  uint8_t color_id;
  uint8_t auto_start;
  uint8_t start_hour;
  uint8_t start_min;
  uint8_t days_mask;
  uint8_t auto_advance;
  uint8_t step_count;
  Step steps[MAX_STEPS];
} Routine;

typedef struct __attribute__((packed)) {
  uint16_t routine_id;
  uint32_t last_completed_ymd;
  uint16_t streak_days;
  uint16_t total_completions;
} RoutineStats;

#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L
_Static_assert(sizeof(Routine) <= PERSIST_DATA_MAX_LENGTH,
               "Routine exceeds PERSIST_DATA_MAX_LENGTH");
_Static_assert(sizeof(RoutineStats) * MAX_ROUTINES <= PERSIST_DATA_MAX_LENGTH,
               "Stats exceed PERSIST_DATA_MAX_LENGTH");
#else
typedef char routine_size_check[(sizeof(Routine) <= PERSIST_DATA_MAX_LENGTH) ? 1 : -1];
typedef char stats_size_check[(sizeof(RoutineStats) * MAX_ROUTINES <= PERSIST_DATA_MAX_LENGTH) ? 1 : -1];
#endif

typedef struct {
  bool touch_enabled;
  uint8_t routine_count;
  Routine routines[MAX_ROUTINES];
  RoutineStats stats[MAX_ROUTINES];
} AppModel;

AppModel *model_get(void);
bool model_touch_enabled(void);
void model_load(void);
void model_save_routines(void);
void model_save_stats(void);
void model_replace_routines(const Routine *new_routines, uint8_t new_count);

uint32_t model_today_ymd(void);
uint32_t model_yesterday_ymd(void);
bool model_is_completed_today(uint8_t idx);
uint8_t model_completed_today_count(void);
void model_mark_completed(uint8_t idx);

void model_format_time_hm(uint8_t hour, uint8_t min, char *buf, size_t len);
void model_format_duration(uint16_t sec, char *buf, size_t len);
uint16_t model_routine_total_sec(const Routine *r);

GColor model_get_color(uint8_t color_id);
GColor model_get_fg_color(uint8_t color_id);
