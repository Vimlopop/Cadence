#include "wakeup_mgr.h"
#include "model.h"

#define PERSIST_KEY_SNOOZE_ID 20
#define PERSIST_KEY_SNOOZE_IDX 21

static WakeupId s_wakeup_ids[MAX_ROUTINES];
static WakeupId s_last_error = 0;

static time_t prv_next_occurrence(const Routine *r, time_t now, bool just_fired) {
  struct tm *lt = localtime(&now);
  if (!lt) {
    return 0;
  }
  struct tm now_tm = *lt;
  int32_t now_wday = (int32_t)now_tm.tm_wday; /* 0=Sun..6=Sat */
  int32_t now_sod = (int32_t)now_tm.tm_hour * 3600 +
                    (int32_t)now_tm.tm_min * 60 +
                    (int32_t)now_tm.tm_sec;
  int32_t target_sod = (int32_t)r->start_hour * 3600 + (int32_t)r->start_min * 60;

  for (int32_t day_offset = 0; day_offset <= 7; day_offset++) {
    int32_t wday = (now_wday + day_offset) % 7;
    if ((r->days_mask & (uint8_t)(1U << (uint32_t)wday)) == 0) {
      continue;
    }
    int32_t delta = day_offset * 86400 + (target_sod - now_sod);
    if (just_fired) {
      if (delta < 65) {
        continue;
      }
    } else {
      if (delta <= 0) {
        continue;
      }
      if (day_offset == 0 && delta < 35) {
        delta = 35;
      }
    }
    return now + (time_t)delta;
  }
  return 0;
}

static WakeupId prv_schedule_with_retry(time_t target_ts, int32_t cookie) {
  WakeupId id = E_INVALID_ARGUMENT;
  for (int attempt = 0; attempt < 6; attempt++) {
    id = wakeup_schedule(target_ts + (time_t)(attempt * 60), cookie, true);
    if (id >= 0) {
      return id;
    }
    if (id != E_RANGE) {
      break;
    }
  }
  return id;
}

void wakeup_mgr_reschedule_all(bool just_fired) {
  AppModel *m = model_get();
  time_t now = time(NULL);

  /* Preserve an active future snooze across wakeup_cancel_all() */
  time_t saved_snooze_ts = 0;
  int32_t saved_snooze_idx = -1;
  if (persist_exists(PERSIST_KEY_SNOOZE_ID) && persist_exists(PERSIST_KEY_SNOOZE_IDX)) {
    WakeupId old_sid = (WakeupId)persist_read_int(PERSIST_KEY_SNOOZE_ID);
    int32_t old_sidx = persist_read_int(PERSIST_KEY_SNOOZE_IDX);
    time_t qts = 0;
    if (old_sid >= 0 && wakeup_query(old_sid, &qts) && qts > now + 30) {
      saved_snooze_ts = qts;
      saved_snooze_idx = old_sidx;
    }
  }

  wakeup_cancel_all();
  for (uint8_t i = 0; i < MAX_ROUTINES; i++) {
    s_wakeup_ids[i] = E_DOES_NOT_EXIST;
  }
  s_last_error = 0;

  for (uint8_t i = 0; i < m->routine_count; i++) {
    const Routine *r = &m->routines[i];
    if (!r->auto_start || r->days_mask == 0) {
      continue;
    }
    time_t next_ts = prv_next_occurrence(r, now, just_fired);
    if (next_ts <= 0) {
      continue;
    }
    WakeupId wid = prv_schedule_with_retry(next_ts, (int32_t)i);
    if (wid < 0) {
      s_last_error = wid;
      APP_LOG(APP_LOG_LEVEL_WARNING, "Wakeup schedule failed for idx=%d err=%d",
              (int)i, (int)wid);
    } else {
      s_wakeup_ids[i] = wid;
      APP_LOG(APP_LOG_LEVEL_INFO, "Scheduled routine %d at %d (id=%d)",
              (int)i, (int)next_ts, (int)wid);
    }
  }

  if (saved_snooze_ts > now + 30 &&
      saved_snooze_idx >= 0 &&
      saved_snooze_idx < (int32_t)m->routine_count) {
    int32_t cookie = WAKEUP_SNOOZE_OFFSET + saved_snooze_idx;
    WakeupId sid = prv_schedule_with_retry(saved_snooze_ts, cookie);
    if (sid >= 0) {
      persist_write_int(PERSIST_KEY_SNOOZE_ID, (int32_t)sid);
      persist_write_int(PERSIST_KEY_SNOOZE_IDX, saved_snooze_idx);
    } else {
      persist_delete(PERSIST_KEY_SNOOZE_ID);
      persist_delete(PERSIST_KEY_SNOOZE_IDX);
    }
  } else {
    if (persist_exists(PERSIST_KEY_SNOOZE_ID)) {
      persist_delete(PERSIST_KEY_SNOOZE_ID);
    }
    if (persist_exists(PERSIST_KEY_SNOOZE_IDX)) {
      persist_delete(PERSIST_KEY_SNOOZE_IDX);
    }
  }
}

bool wakeup_mgr_snooze(uint8_t routine_idx, uint16_t delay_sec) {
  AppModel *m = model_get();
  if (routine_idx >= m->routine_count) {
    return false;
  }
  time_t target = time(NULL) + (time_t)delay_sec;
  int32_t cookie = WAKEUP_SNOOZE_OFFSET + (int32_t)routine_idx;
  WakeupId wid = prv_schedule_with_retry(target, cookie);
  if (wid < 0) {
    s_last_error = wid;
    APP_LOG(APP_LOG_LEVEL_WARNING, "Snooze schedule failed for idx=%d err=%d",
            (int)routine_idx, (int)wid);
    return false;
  }
  persist_write_int(PERSIST_KEY_SNOOZE_ID, (int32_t)wid);
  persist_write_int(PERSIST_KEY_SNOOZE_IDX, (int32_t)routine_idx);
  return true;
}

bool wakeup_mgr_parse_cookie(int32_t cookie, uint8_t *out_idx, bool *out_is_snooze) {
  AppModel *m = model_get();
  bool is_snooze = false;
  int32_t raw_idx = cookie;

  if (cookie >= WAKEUP_SNOOZE_OFFSET) {
    is_snooze = true;
    raw_idx = cookie - WAKEUP_SNOOZE_OFFSET;
  }
  if (raw_idx < 0 || raw_idx >= (int32_t)m->routine_count) {
    return false;
  }
  if (out_idx) {
    *out_idx = (uint8_t)raw_idx;
  }
  if (out_is_snooze) {
    *out_is_snooze = is_snooze;
  }
  return true;
}

bool wakeup_mgr_format_next(char *buf, size_t len) {
  if (!buf || len == 0) {
    return false;
  }

  time_t best_ts = 0;
  for (uint8_t i = 0; i < MAX_ROUTINES; i++) {
    if (s_wakeup_ids[i] < 0) {
      continue;
    }
    time_t qts = 0;
    if (wakeup_query(s_wakeup_ids[i], &qts) && qts > 0) {
      if (best_ts == 0 || qts < best_ts) {
        best_ts = qts;
      }
    }
  }

  if (best_ts > 0) {
    struct tm *lt = localtime(&best_ts);
    if (!lt) {
      return false;
    }
    char tbuf[10];
    model_format_time_hm((uint8_t)lt->tm_hour, (uint8_t)lt->tm_min, tbuf, sizeof(tbuf));
    snprintf(buf, len, "Wake %s", tbuf);
    return true;
  }

  if (s_last_error < 0) {
    snprintf(buf, len, "Wake err %d", (int)s_last_error);
    return true;
  }

  return false;
}
