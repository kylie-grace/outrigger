#include "launcher_store.h"
#include "launcher_mode.h"
#if OUTRIGGER_LAUNCHER_MANAGED
#include <esp_partition.h>
#include <esp_flash.h>
#endif

bool launcher_store_valid() {
#if OUTRIGGER_LAUNCHER_MANAGED
  const esp_partition_t *store = esp_partition_find_first(
      ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, launcher_mode::kStoreLabel);
  if (!store || store->subtype != launcher_mode::kStoreSubtype ||
      store->flash_chip != esp_flash_default_chip || !esp_flash_default_chip ||
      store->size < launcher_mode::kStoreMinBytes ||
      store->size % launcher_mode::kStoreBlockBytes || store->address % launcher_mode::kStoreBlockBytes)
    return false;
  uint32_t configured = 0, physical = 0;
  if (esp_flash_get_size(store->flash_chip, &configured) != ESP_OK ||
      esp_flash_get_physical_size(store->flash_chip, &physical) != ESP_OK)
    return false;
  // Check both SDK/image configuration and detected capacity without addition
  // overflow. The SDK table supplies the allocation; no historical offset or
  // arbitrary upper size binds future application layouts.
  return store->address <= configured && store->size <= configured - store->address &&
         store->address <= physical && store->size <= physical - store->address;
#else
  return true;
#endif
}
