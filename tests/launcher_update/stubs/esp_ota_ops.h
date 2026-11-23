// Deliberately expose only the allowed running-app confirmation operations.
#pragma once
#include <cstdint>
#include <esp_partition.h>
using esp_err_t = int;
constexpr esp_err_t ESP_OK = 0;
enum esp_ota_img_states_t { ESP_OTA_IMG_NEW, ESP_OTA_IMG_PENDING_VERIFY, ESP_OTA_IMG_VALID };
const esp_partition_t *esp_ota_get_running_partition();
esp_err_t esp_ota_get_state_partition(const esp_partition_t *, esp_ota_img_states_t *);
esp_err_t esp_ota_mark_app_valid_cancel_rollback();
