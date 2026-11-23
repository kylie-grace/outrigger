// Compile the real launcher_update.cpp against a deliberately narrow SDK port.
#include "update_app.h"
#include "launcher_store.h"
#include <esp_ota_ops.h>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <initializer_list>

static const esp_partition_t ourApp{0x640000, 0x200000, 0x12};
static const esp_partition_t *running = &ourApp;
static esp_ota_img_states_t imageState = ESP_OTA_IMG_PENDING_VERIFY;
static int confirmCalls = 0, stateCalls = 0;
static esp_err_t confirmResult = ESP_OK, stateResult = ESP_OK;
static esp_partition_t store{0x840000, 0x600000, 0x40};
static const esp_partition_t *foundStore = &store;
static int findCalls = 0;

const esp_partition_t *esp_partition_find_first(esp_partition_type_t type, uint8_t subtype, const char *label) {
  assert(type == ESP_PARTITION_TYPE_DATA && subtype == ESP_PARTITION_SUBTYPE_ANY);
  assert(!strcmp(label, "outr_store"));
  ++findCalls;
  return foundStore;
}

const esp_partition_t *esp_ota_get_running_partition() { return running; }
esp_err_t esp_ota_get_state_partition(const esp_partition_t *partition, esp_ota_img_states_t *state) {
  assert(partition == running && partition == &ourApp);
  ++stateCalls;
  *state = imageState;
  return stateResult;
}
esp_err_t esp_ota_mark_app_valid_cancel_rollback() { ++confirmCalls; return confirmResult; }
extern "C" bool verifyRollbackLater();

int main() {
  assert(launcher_store_valid());
  store.subtype = 0x82;
  assert(!launcher_store_valid());
  store.subtype = 0x83;
  assert(!launcher_store_valid());
  store.subtype = 0x40;
  store.size = 0x5FF000;
  assert(!launcher_store_valid());
  store.size = 0x600000;
  foundStore = nullptr;
  assert(!launcher_store_valid());
  foundStore = &store;
  const int storeLookups = findCalls;
  assert(verifyRollbackLater());
  update_boot();
  assert(update_status().pending_verify && stateCalls == 1);
  update_loop(9999, true);
  update_loop(10000, false);
  update_confirm_now(false);
  assert(confirmCalls == 0);

  const uint8_t digest[32] = {}, image[] = {0xE9, 1, 2, 3};
  const char *why = nullptr;
  for (bool recovery : {false, true}) {
    assert(!update_receive_begin(recovery, sizeof(image), digest, "candidate", &why));
    assert(why && strstr(why, "Launcher"));
    assert(!update_receive_write(image, sizeof(image), &why));
    assert(!update_receive_end(&why));
    update_receive_abort();
  }
  assert(!update_receive_begin(true, 1, digest, "candidate", nullptr));
  assert(confirmCalls == 0 && stateCalls == 1 && findCalls == storeLookups);
  assert(!strcmp(update_recovery_sha(), "managed") && !*update_recovery_log());
  assert(!strcmp(update_status().state, "launcher-managed"));

  update_loop(10000, true);
  assert(confirmCalls == 1 && !update_status().pending_verify);
  update_loop(20000, true);
  update_confirm_now(true);
  assert(confirmCalls == 1);

  update_boot();
  confirmResult = -1;
  update_confirm_now(true);
  assert(update_status().pending_verify);
  confirmResult = ESP_OK;
  update_confirm_now(true);
  assert(!update_status().pending_verify && confirmCalls == 3);
  imageState = ESP_OTA_IMG_VALID;
  update_boot();
  update_loop(20000, true);
  assert(confirmCalls == 3);
  stateResult = -1;
  update_boot();
  assert(!update_status().pending_verify);
  running = nullptr;
  const int before = stateCalls;
  update_boot();
  assert(!update_status().pending_verify && stateCalls == before);
  puts("launcher update: all ESP32 ingress refused; only healthy running-app confirmation allowed");
  puts("launcher store: only named custom subtype 0x40 and exact 6 MiB allocation accepted");
}
