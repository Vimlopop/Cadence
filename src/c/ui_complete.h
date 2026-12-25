#pragma once

#include <pebble.h>

void ui_complete_push(uint8_t routine_idx, uint8_t done_steps, uint8_t total_steps,
                      uint16_t total_elapsed_sec);
