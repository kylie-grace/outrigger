// Launcher integration is opt-in; standalone upstream builds keep their behavior.
#pragma once

#ifndef OUTRIGGER_LAUNCHER_MANAGED
#define OUTRIGGER_LAUNCHER_MANAGED 0
#endif
#if OUTRIGGER_LAUNCHER_MANAGED && defined(BENCH) && BENCH
#error "Launcher-managed releases must not enable the bench control API"
#endif

namespace launcher_mode {
constexpr bool kManaged = OUTRIGGER_LAUNCHER_MANAGED;
constexpr const char *kStoreLabel = kManaged ? "outr_store" : "store";
constexpr const char *kUiNamespace = kManaged ? "outr_ui" : "ui";
constexpr const char *kBootNamespace = kManaged ? "outr_boot" : "boot";
constexpr const char *kWifiNamespace = kManaged ? "outr_wifi" : "wifi";
constexpr const char *kBoardNamespace = kManaged ? "outr_board" : "boardprof";
constexpr unsigned kStoreSubtype = 0x40;
// Size is an explicit partition-layout choice, not a fixed four-app plan.
// Four MiB is the reviewed starting minimum; larger stores can be provisioned
// within the actual main flash. Never resize an existing filesystem in place.
constexpr unsigned kStoreMinBytes = 0x400000;
constexpr unsigned kStoreBlockBytes = 4096;
} // namespace launcher_mode
