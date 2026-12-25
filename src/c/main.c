#include <pebble.h>
#include "model.h"
#include "wakeup_mgr.h"
#include "comms.h"
#include "ui_home.h"
#include "ui_wakeup.h"

static void prv_on_sync_complete(uint8_t routine_count) {
  (void)routine_count;
  ui_home_refresh("Synced from phone!");
}

static void prv_wakeup_handler(WakeupId id, int32_t cookie) {
  (void)id;
  uint8_t idx = 0;
  bool is_snooze = false;
  bool valid = wakeup_mgr_parse_cookie(cookie, &idx, &is_snooze);
  wakeup_mgr_reschedule_all();
  if (valid) {
    ui_wakeup_push(idx, is_snooze);
  }
}

static void prv_init(void) {
  model_load();
#if defined(PBL_TOUCH)
  app_touch_navigation_enable(true);
#endif
  comms_init(prv_on_sync_complete);
  wakeup_service_subscribe(prv_wakeup_handler);

  ui_home_push();

  if (launch_reason() == APP_LAUNCH_WAKEUP) {
    WakeupId wid = 0;
    int32_t cookie = 0;
    bool got = wakeup_get_launch_event(&wid, &cookie);
    uint8_t idx = 0;
    bool is_snooze = false;
    bool valid = got && wakeup_mgr_parse_cookie(cookie, &idx, &is_snooze);
    wakeup_mgr_reschedule_all();
    if (valid) {
      ui_wakeup_push(idx, is_snooze);
    }
  } else {
    wakeup_mgr_reschedule_all();
  }

  comms_send_watch_ready();
}

static void prv_deinit(void) {
  app_message_deregister_callbacks();
}

int main(void) {
  prv_init();
  app_event_loop();
  prv_deinit();
  return 0;
}
