#include "launcher_store.h"
#include "launcher_mode.h"
#if OUTRIGGER_LAUNCHER_MANAGED
#include <esp_partition.h>
#endif

bool launcher_store_valid() {
#if OUTRIGGER_LAUNCHER_MANAGED
  const esp_partition_t *store = esp_partition_find_first(
      ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, launcher_mode::kStoreLabel);
  return store && store->subtype == launcher_mode::kStoreSubtype && store->size == launcher_mode::kStoreBytes;
#else
  return true;
#endif
}
