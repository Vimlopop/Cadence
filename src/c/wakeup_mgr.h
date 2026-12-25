#pragma once

#include <pebble.h>

#define WAKEUP_SNOOZE_OFFSET 100

void wakeup_mgr_reschedule_all(bool just_fired);
bool wakeup_mgr_snooze(uint8_t routine_idx, uint16_t delay_sec);
bool wakeup_mgr_parse_cookie(int32_t cookie, uint8_t *out_idx, bool *out_is_snooze);
bool wakeup_mgr_format_next(char *buf, size_t len);
