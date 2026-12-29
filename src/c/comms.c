#include "comms.h"
#include "model.h"
#include "wakeup_mgr.h"

#define MSG_TYPE_SYNC_BEGIN 1
#define MSG_TYPE_SYNC_ROUTINE 2
#define MSG_TYPE_SYNC_COMMIT 3
#define MSG_TYPE_WATCH_READY 4

static CommsSyncCallback s_on_sync_complete = NULL;
static Routine s_staging[MAX_ROUTINES];
static uint8_t s_staging_count = 0;
static bool s_sync_active = false;

static int32_t prv_tuple_to_int(const Tuple *t) {
  if (!t) {
    return 0;
  }
  if (t->type == TUPLE_INT) {
    if (t->length == 1) {
      return (int32_t)t->value->int8;
    } else if (t->length == 2) {
      return (int32_t)t->value->int16;
    }
    return t->value->int32;
  } else if (t->type == TUPLE_UINT) {
    if (t->length == 1) {
      return (int32_t)t->value->uint8;
    } else if (t->length == 2) {
      return (int32_t)t->value->uint16;
    }
    return (int32_t)t->value->uint32;
  }
  return 0;
}

static uint8_t prv_parse_steps_packed(const char *packed, Step *steps, uint8_t max_steps) {
  if (!packed || !steps || max_steps == 0) {
    return 0;
  }

  uint8_t count = 0;
  const char *p = packed;

  while (*p != '\0' && count < max_steps) {
    /* Skip empty lines */
    while (*p == '\n' || *p == '\r') {
      p++;
    }
    if (*p == '\0') {
      break;
    }

    Step *st = &steps[count];
    memset(st, 0, sizeof(Step));

    /* Copy name until '|' or newline or end */
    size_t ni = 0;
    while (*p != '\0' && *p != '|' && *p != '\n' && *p != '\r') {
      if (ni < STEP_NAME_LEN - 1) {
        st->name[ni++] = *p;
      }
      p++;
    }
    st->name[ni] = '\0';

    /* Trim trailing spaces from step name */
    while (ni > 0 && st->name[ni - 1] == ' ') {
      st->name[--ni] = '\0';
    }

    /* Parse optional duration after '|' */
    uint32_t dur = 0;
    if (*p == '|') {
      p++;
      while (*p >= '0' && *p <= '9') {
        if (dur < 6553) {
          dur = dur * 10 + (uint32_t)(*p - '0');
        } else if (dur == 6553 && (*p - '0') <= 5) {
          dur = dur * 10 + (uint32_t)(*p - '0');
        } else {
          dur = 65535;
        }
        p++;
      }
    }
    st->duration_sec = (uint16_t)dur;

    /* Advance past end of line */
    while (*p != '\0' && *p != '\n') {
      p++;
    }
    if (*p == '\n') {
      p++;
    }

    if (ni > 0) {
      count++;
    }
  }

  return count;
}

static void prv_handle_sync_begin(DictionaryIterator *iter) {
  Tuple *count_t = dict_find(iter, MESSAGE_KEY_ROUTINE_COUNT);
  int32_t raw_count = prv_tuple_to_int(count_t);
  if (raw_count < 0) {
    raw_count = 0;
  }
  if (raw_count > MAX_ROUTINES) {
    raw_count = MAX_ROUTINES;
  }
  memset(s_staging, 0, sizeof(s_staging));
  s_staging_count = (uint8_t)raw_count;
  s_sync_active = true;
  APP_LOG(APP_LOG_LEVEL_INFO, "Sync begin: expecting %d routines", (int)s_staging_count);
}

static void prv_handle_sync_routine(DictionaryIterator *iter) {
  if (!s_sync_active) {
    return;
  }
  Tuple *idx_t = dict_find(iter, MESSAGE_KEY_ROUTINE_INDEX);
  if (!idx_t) {
    return;
  }
  int32_t idx = prv_tuple_to_int(idx_t);
  if (idx < 0 || idx >= MAX_ROUTINES) {
    return;
  }

  Routine *r = &s_staging[idx];
  memset(r, 0, sizeof(Routine));

  Tuple *t;
  t = dict_find(iter, MESSAGE_KEY_ROUTINE_ID);
  r->id = (uint16_t)(t ? prv_tuple_to_int(t) : (idx + 1));

  t = dict_find(iter, MESSAGE_KEY_ROUTINE_NAME);
  if (t && t->type == TUPLE_CSTRING) {
    strncpy(r->name, t->value->cstring, ROUTINE_NAME_LEN - 1);
    r->name[ROUTINE_NAME_LEN - 1] = '\0';
  }
  if (r->name[0] == '\0') {
    snprintf(r->name, ROUTINE_NAME_LEN, "Routine %d", (int)(idx + 1));
  }

  t = dict_find(iter, MESSAGE_KEY_ROUTINE_COLOR);
  int32_t color = t ? prv_tuple_to_int(t) : 0;
  r->color_id = (uint8_t)((color >= 0 && color < NUM_COLORS) ? color : 0);

  t = dict_find(iter, MESSAGE_KEY_ROUTINE_AUTO_START);
  r->auto_start = (uint8_t)((t && prv_tuple_to_int(t) != 0) ? 1 : 0);

  t = dict_find(iter, MESSAGE_KEY_ROUTINE_HOUR);
  int32_t hour = t ? prv_tuple_to_int(t) : 7;
  r->start_hour = (uint8_t)((hour >= 0 && hour <= 23) ? hour : 7);

  t = dict_find(iter, MESSAGE_KEY_ROUTINE_MIN);
  int32_t min = t ? prv_tuple_to_int(t) : 0;
  r->start_min = (uint8_t)((min >= 0 && min <= 59) ? min : 0);

  t = dict_find(iter, MESSAGE_KEY_ROUTINE_DAYS);
  int32_t days = t ? prv_tuple_to_int(t) : 0x7F;
  r->days_mask = (uint8_t)(days & 0x7F);

  t = dict_find(iter, MESSAGE_KEY_ROUTINE_AUTO_ADVANCE);
  r->auto_advance = (uint8_t)((t && prv_tuple_to_int(t) != 0) ? 1 : 0);

  t = dict_find(iter, MESSAGE_KEY_ROUTINE_STEPS_PACKED);
  if (t && t->type == TUPLE_CSTRING) {
    r->step_count = prv_parse_steps_packed(t->value->cstring, r->steps, MAX_STEPS);
  }
  if (r->step_count == 0) {
    strncpy(r->steps[0].name, "Start", STEP_NAME_LEN - 1);
    r->steps[0].name[STEP_NAME_LEN - 1] = '\0';
    r->steps[0].duration_sec = 0;
    r->step_count = 1;
  }

  APP_LOG(APP_LOG_LEVEL_INFO, "Staged routine %d: %s (%d steps)",
          (int)idx, r->name, (int)r->step_count);
}

static void prv_handle_sync_commit(DictionaryIterator *iter) {
  if (!s_sync_active) {
    return;
  }
  s_sync_active = false;

  /* Compact any missing indices just in case */
  Routine compact[MAX_ROUTINES];
  uint8_t out_count = 0;
  for (uint8_t i = 0; i < s_staging_count; i++) {
    if (s_staging[i].name[0] != '\0') {
      compact[out_count++] = s_staging[i];
    }
  }

  Tuple *touch = dict_find(iter, MESSAGE_KEY_TOUCH_ENABLED);
  if (touch) {
    model_get()->touch_enabled = prv_tuple_to_int(touch) != 0;
  }
  model_replace_routines(compact, out_count);
  wakeup_mgr_reschedule_all(false);
  vibes_short_pulse();

  APP_LOG(APP_LOG_LEVEL_INFO, "Sync committed: %d routines", (int)out_count);
  if (s_on_sync_complete) {
    s_on_sync_complete(out_count);
  }
}

static void prv_inbox_received(DictionaryIterator *iter, void *context) {
  (void)context;
  Tuple *type_t = dict_find(iter, MESSAGE_KEY_MSG_TYPE);
  if (!type_t) {
    return;
  }
  int32_t msg_type = prv_tuple_to_int(type_t);
  switch (msg_type) {
    case MSG_TYPE_SYNC_BEGIN:
      prv_handle_sync_begin(iter);
      break;
    case MSG_TYPE_SYNC_ROUTINE:
      prv_handle_sync_routine(iter);
      break;
    case MSG_TYPE_SYNC_COMMIT:
      prv_handle_sync_commit(iter);
      break;
    default:
      break;
  }
}

static void prv_inbox_dropped(AppMessageResult reason, void *context) {
  (void)context;
  APP_LOG(APP_LOG_LEVEL_ERROR, "AppMessage inbox dropped: %d", (int)reason);
}

static void prv_outbox_failed(DictionaryIterator *iter, AppMessageResult reason, void *context) {
  (void)iter;
  (void)context;
  APP_LOG(APP_LOG_LEVEL_WARNING, "AppMessage outbox failed: %d", (int)reason);
}

void comms_init(CommsSyncCallback on_sync_complete) {
  s_on_sync_complete = on_sync_complete;

  /* Register callbacks BEFORE opening AppMessage */
  app_message_register_inbox_received(prv_inbox_received);
  app_message_register_inbox_dropped(prv_inbox_dropped);
  app_message_register_outbox_failed(prv_outbox_failed);

  uint32_t inbox = 1024;
  uint32_t outbox = 256;
  uint32_t max_in = app_message_inbox_size_maximum();
  uint32_t max_out = app_message_outbox_size_maximum();
  if (inbox > max_in) {
    inbox = max_in;
  }
  if (outbox > max_out) {
    outbox = max_out;
  }
  AppMessageResult res = app_message_open(inbox, outbox);
  if (res != APP_MSG_OK) {
    APP_LOG(APP_LOG_LEVEL_ERROR, "app_message_open failed: %d", (int)res);
  }
}

void comms_send_watch_ready(void) {
  DictionaryIterator *iter = NULL;
  if (app_message_outbox_begin(&iter) != APP_MSG_OK || !iter) {
    return;
  }
  dict_write_uint8(iter, MESSAGE_KEY_MSG_TYPE, MSG_TYPE_WATCH_READY);
  app_message_outbox_send();
}
