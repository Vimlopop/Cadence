#include "wakeup_mgr.h"
#include "model.h"

static const WeekDay k_weekdays[7] = {
  SUNDAY,
  MONDAY,
  TUESDAY,
  WEDNESDAY,
  THURSDAY,
  FRIDAY,
  SATURDAY
};

static time_t prv_next_occurrence(const Routine *r, time_t now) {
  time_t best = 0;
  for (uint8_t d = 0; d < 7; d++) {
    if ((r->days_mask & (uint8_t)(1U << d)) == 0) {
      continue;
    }
    time_t cand = clock_to_timestamp(k_weekdays[d], (int)r->start_hour, (int)r->start_min);
    if (cand <= now + 45) {
      cand += 7 * 86400;
    }
    if (best == 0 || cand < best) {
      best = cand;
    }
  }
  return best;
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

void wakeup_mgr_reschedule_all(void) {
  wakeup_cancel_all();

  AppModel *m = model_get();
  time_t now = time(NULL);

  for (uint8_t i = 0; i < m->routine_count; i++) {
    const Routine *r = &m->routines[i];
    if (!r->auto_start || r->days_mask == 0) {
      continue;
    }
    time_t next_ts = prv_next_occurrence(r, now);
    if (next_ts <= 0) {
      continue;
    }
    WakeupId wid = prv_schedule_with_retry(next_ts, (int32_t)i);
    if (wid < 0) {
      APP_LOG(APP_LOG_LEVEL_WARNING, "Wakeup schedule failed for idx=%d err=%d",
              (int)i, (int)wid);
    } else {
      APP_LOG(APP_LOG_LEVEL_INFO, "Scheduled routine %d at %d (id=%d)",
              (int)i, (int)next_ts, (int)wid);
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
    APP_LOG(APP_LOG_LEVEL_WARNING, "Snooze schedule failed for idx=%d err=%d",
            (int)routine_idx, (int)wid);
    return false;
  }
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
