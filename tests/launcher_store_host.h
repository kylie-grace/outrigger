// SPDX-License-Identifier: GPL-3.0-or-later
// Host-only I/O stand-ins. Partition decisions come from extracted Launcher source.
#pragma once
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

class String {
    std::string value;
  public:
    String() = default;
    String(const char* s) : value(s ? s : "") {}
    String(const std::string& s) : value(s) {}
    String(char c) : value(1, c) {}
    String(unsigned long v) : value(std::to_string(v)) {}
    String(unsigned v) : value(std::to_string(v)) {}
    String(int v) : value(std::to_string(v)) {}
    const char* c_str() const { return value.c_str(); }
    size_t length() const { return value.size(); }
    bool isEmpty() const { return value.empty(); }
    char operator[](size_t i) const { return i < value.size() ? value[i] : '\0'; }
    bool operator==(const String& s) const { return value == s.value; }
    bool operator!=(const String& s) const { return value != s.value; }
    bool operator==(const char* s) const { return value == s; }
    bool operator!=(const char* s) const { return value != s; }
    String operator+(const String& s) const { return value + s.value; }
    String& operator+=(const String& s) { value += s.value; return *this; }
    void trim() {
        const auto first = value.find_first_not_of(" \t\r\n");
        value = first == std::string::npos ? "" : value.substr(first, value.find_last_not_of(" \t\r\n") - first + 1);
    }
    int indexOf(char c, size_t from = 0) const {
        auto i = value.find(c, from); return i == std::string::npos ? -1 : static_cast<int>(i);
    }
    String substring(size_t from, size_t to = std::string::npos) const {
        return from >= value.size() ? String() : String(value.substr(from, to == std::string::npos ? to : to - from));
    }
};
inline String operator+(const char* a, const String& b) { return String(a) + b; }

constexpr uint8_t ESP_PARTITION_TYPE_DATA = 1, ESP_PARTITION_SUBTYPE_DATA_FAT = 0x81;
constexpr uint8_t ESP_PARTITION_SUBTYPE_DATA_SPIFFS = 0x82, ESP_PARTITION_SUBTYPE_DATA_LITTLEFS = 0x83;
constexpr uint8_t ESP_PARTITION_SUBTYPE_APP_OTA_0 = 0x10;
constexpr size_t ESP_PARTITION_TABLE_MAX_LEN = 0xC00;
constexpr int ESP_OK = 0, MALLOC_CAP_8BIT = 1, MALLOC_CAP_INTERNAL = 2;
using esp_err_t = int;
struct esp_partition_t { uint32_t address; };
extern esp_partition_t hostRunning;
extern std::vector<uint8_t> flash;
struct FlashOp { uint32_t address, size; };
extern std::vector<FlashOp> erases;
extern unsigned writes, tableWrites, nvsWrites, uiChoices;
extern String chooseLabel;
inline const esp_partition_t* esp_ota_get_running_partition() { return &hostRunning; }
inline int esp_flash_get_size(void*, uint32_t* size) { *size = static_cast<uint32_t>(flash.size()); return ESP_OK; }
inline int esp_flash_read(void*, void* out, uint32_t address, size_t size) {
    assert(address <= flash.size() && size <= flash.size() - address);
    memcpy(out, flash.data() + address, size); return ESP_OK;
}
inline int esp_flash_erase_region(void*, uint32_t address, uint32_t size) {
    assert(address % 4096 == 0 && size % 4096 == 0 && address + size <= flash.size());
    erases.push_back({address, size}); std::fill(flash.begin() + address, flash.begin() + address + size, uint8_t(0xFF)); return ESP_OK;
}
inline int esp_flash_write(void*, const void* src, uint32_t address, size_t size) {
    assert(address <= flash.size() && size <= flash.size() - address);
    const auto* bytes = static_cast<const uint8_t*>(src);
    for (size_t i = 0; i < size; ++i) { assert((flash[address + i] & bytes[i]) == bytes[i]); flash[address + i] = bytes[i]; }
    ++writes; return ESP_OK;
}
inline void* heap_caps_malloc(size_t size, int) { return malloc(size); }
inline void heap_caps_free(void* p) { free(p); }
inline void yield() {}
inline void launcherConsolePrintf(const char*, ...) {}
struct HeapCapsDeleter { void operator()(uint8_t* p) const { free(p); } };
using HeapBuffer = std::unique_ptr<uint8_t, HeapCapsDeleter>;
inline HeapBuffer makeInternalBuffer(size_t size) { return HeapBuffer(static_cast<uint8_t*>(malloc(size))); }

struct Option { String label; std::function<void()> operation; };
inline int loopOptions(std::vector<Option>& options) {
    ++uiChoices;
    for (size_t i = 0; i < options.size(); ++i)
        if (options[i].label == chooseLabel) { options[i].operation(); return static_cast<int>(i); }
    return static_cast<int>(options.size()) - 1; // explicit cancellation, never choose another app
}
inline void displayRedStripe(const String&) {}
inline void displayError(const String&) {}
inline void displayMsg(const String&) {}
inline bool reportAppNotFound() { return false; }
inline bool reportStepFailed(const String& error, const char* stage) {
    fprintf(stderr, "Host stage failed: %s: %s\n", stage, error.c_str()); return false;
}
inline bool confirmAppDelete(const String&) { return true; }
inline bool releaseHeapObjectsAndReboot() { return true; }
inline String launcherAppDisplayNameForLabel(const char* label) { return label; }
extern std::vector<String> linkedFat;
extern String linkedSpiffs;
inline std::vector<String> launcherAppFatLabelsForLabel(const char*) { return linkedFat; }
inline String launcherAppSpiffsLabelForLabel(const char*) { return linkedSpiffs; }
inline String loadAppNumForLabel(const char*) { return ""; }
struct BackupInstallInfo { std::vector<int> partitions; };
inline BackupInstallInfo loadInstalledFromConfig(const String&) { return {}; }
inline bool backupAllPartitionsForApp(const String&) { return true; }
inline void launcherRemoveAppMetadata(const char*) {}
constexpr bool autoBackup = false;
namespace lnvs {
extern std::map<std::string, String> registry;
class Handle {
  public:
    Handle(const char* ns, bool) { assert(!strcmp(ns, "l_apps")); }
    explicit operator bool() const { return true; }
    int raw() const { return 0; }
    bool commit() { return true; }
};
inline std::vector<String> keys(const char* ns) {
    assert(!strcmp(ns, "l_apps")); std::vector<String> out;
    for (const auto& p : registry) out.emplace_back(p.first); return out;
}
inline String getString(int, const char* key, size_t) {
    auto found = registry.find(key); return found == registry.end() ? String() : found->second;
}
inline bool eraseKey(int, const char* key) { registry.erase(key); ++nvsWrites; return true; }
}
