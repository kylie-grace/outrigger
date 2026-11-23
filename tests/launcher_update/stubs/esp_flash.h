#pragma once
#include <cstdint>
#include <esp_err.h>
// Size inspection only: no flash write or erase API is exposed to the test.
struct esp_flash_t {};
extern esp_flash_t *esp_flash_default_chip;
esp_err_t esp_flash_get_size(esp_flash_t *, uint32_t *);
esp_err_t esp_flash_get_physical_size(esp_flash_t *, uint32_t *);
