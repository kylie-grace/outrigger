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
static esp_flash_t mainFlash, otherFlash;
esp_flash_t *esp_flash_default_chip = &mainFlash;
static uint32_t configuredSize = 0x1000000, physicalSize = 0x1000000;
static esp_err_t configuredResult = ESP_OK, physicalResult = ESP_OK;
static esp_partition_t store{0x500000, 0x400000, 0x40, &mainFlash};
static const esp_partition_t *foundStore = &store;
static int findCalls = 0;

esp_err_t esp_flash_get_size(esp_flash_t *chip, uint32_t *bytes) {
  assert(chip == &mainFlash); *bytes = configuredSize; return configuredResult;
}
esp_err_t esp_flash_get_physical_size(esp_flash_t *chip, uint32_t *bytes) {
  assert(chip == &mainFlash); *bytes = physicalSize; return physicalResult;
}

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
  store.size = 0x3FF000;
  assert(!launcher_store_valid());
  store.size = 0x400001;
  assert(!launcher_store_valid());
  store.size = 0x400000;
  ++store.address;
  assert(!launcher_store_valid());
  --store.address;
  assert(launcher_store_valid());
  store.size = 0x600000;
  assert(launcher_store_valid());
  store.size = 0x800000;  // no arbitrary six-MiB ceiling
  assert(launcher_store_valid());
  store.size = 0x400000;
  store.address = 0xC00000;  // exact physical end is valid
  assert(launcher_store_valid());
  store.address += 0x1000;
  assert(!launcher_store_valid());
  store.address = 0xFFFFF000;  // would overflow naive address + size
  assert(!launcher_store_valid());
  store.address = 0x500000;
  physicalSize = 0x800000;
  assert(!launcher_store_valid());
  physicalSize = 0x1000000;
  configuredSize = 0x800000;
  assert(!launcher_store_valid());
  configuredSize = 0x1000000;
  configuredResult = -1;
  assert(!launcher_store_valid());
  configuredResult = ESP_OK;
  physicalResult = -1;
  assert(!launcher_store_valid());
  physicalResult = ESP_OK;
  store.flash_chip = &otherFlash;
  assert(!launcher_store_valid());
  store.flash_chip = nullptr;
  esp_flash_default_chip = nullptr;
  assert(!launcher_store_valid());
  esp_flash_default_chip = &mainFlash;
  store.flash_chip = &mainFlash;
  assert(launcher_store_valid());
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
  puts("launcher store: custom subtype 0x40; aligned >=4 MiB; bounded by configured and physical main flash");
}
