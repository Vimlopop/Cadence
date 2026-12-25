#pragma once

#include <pebble.h>

typedef void (*CommsSyncCallback)(uint8_t routine_count);

void comms_init(CommsSyncCallback on_sync_complete);
void comms_send_watch_ready(void);
