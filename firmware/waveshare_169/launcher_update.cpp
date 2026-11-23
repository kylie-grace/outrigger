// A managed Outrigger app never owns OTA_0/OTA_1: Launcher selects app slots.
// Keep the pedal Loader independent; these are ESP32 application update APIs.
#include "launcher_mode.h"
#if OUTRIGGER_LAUNCHER_MANAGED

#include "update_app.h"
#include <esp_ota_ops.h>
#include <atomic>

namespace {
std::atomic<bool> pending{false};
constexpr const char *kRefusal = "Update Outrigger through Launcher";
void confirm(bool healthy) {
  if (healthy && pending.load() && esp_ota_mark_app_valid_cancel_rollback() == ESP_OK) pending = false;
}
bool refuse(const char **why) {
  if (why) *why = kRefusal;
  return false;
}
}

// Defer only our running app's confirmation until setup reaches a healthy loop.
extern "C" bool verifyRollbackLater() { return true; }

void update_boot() {
  esp_ota_img_states_t state;
  const esp_partition_t *running = esp_ota_get_running_partition();
  pending = running && esp_ota_get_state_partition(running, &state) == ESP_OK &&
            state == ESP_OTA_IMG_PENDING_VERIFY;
}
void update_loop(uint32_t now_ms, bool healthy) { if (now_ms >= 10000) confirm(healthy); }
void update_confirm_now(bool healthy) { confirm(healthy); }
UpdateStatus update_status() {
  UpdateStatus result{};
  result.state = "launcher-managed";
  result.pending_verify = pending.load();
  return result;
}
const char *update_recovery_sha() { return "managed"; }
const char *update_recovery_log() { return ""; }
bool update_receive_begin(bool, uint32_t, const uint8_t[32], const char *, const char **why) { return refuse(why); }
bool update_receive_write(const uint8_t *, size_t, const char **why) { return refuse(why); }
bool update_receive_end(const char **why) { return refuse(why); }
void update_receive_abort() {}

#endif
