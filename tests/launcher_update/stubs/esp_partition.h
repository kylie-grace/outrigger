#pragma once
#include <cstdint>
#include <esp_flash.h>
struct esp_partition_t { uint32_t address, size; uint8_t subtype; esp_flash_t *flash_chip = nullptr; };
enum esp_partition_type_t { ESP_PARTITION_TYPE_APP, ESP_PARTITION_TYPE_DATA };
constexpr uint8_t ESP_PARTITION_SUBTYPE_ANY = 0xFF;
const esp_partition_t *esp_partition_find_first(esp_partition_type_t, uint8_t, const char *);
