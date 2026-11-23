# Launcher-managed Outrigger storage

The managed build uses a separate **DATA subtype `0x40`, label `outr_store`**
partition, initially **`0x400000` (4 MiB)**. It is independent of Outrigger's OTA app
slot. App replacement or uninstall must retain this store. A unique label on a
standard SPIFFS/LittleFS partition would not provide the same protection.

This policy is verified against Launcher preservation source at baseline
`fa44f46e27a6ac6dc2b3cd0db9d729c92b714317`. The successful host run used Launcher
HEAD `af58ecaec5fae15560f3e2802ec5b1f37a33fc56`; all policy files were byte-identical
to that baseline. The runner rejects dirty policy files and any intervening
policy changes, and records SHA-256 for source files, SDK constants and each
extracted function/body span.

## Mounting and initial provisioning

The selected Arduino 3.3.12 S3 SDK contains esp_littlefs **1.22.3**. Its explicit
partition-label path searches DATA partitions with subtype ANY. This allows an
explicit `outr_store` mount despite its custom subtype. The unlabeled default
lookup instead searches the normal LittleFS subtype. See the primary
[esp_littlefs 1.22.3 implementation](https://github.com/joltwallet/esp_littlefs/blob/v1.22.3/src/esp_littlefs.c#L1316).

Mount by label, with automatic format disabled. The managed
`launcher_store_valid()` gate checks DATA/ANY by label, then requires subtype
`0x40`, at least 4 MiB, 4 KiB aligned address/size and the default main flash chip.
Read-only SDK queries must establish that the entire allocation fits both the
configured and physically detected capacity. Addition overflow cannot bypass the
checks. Larger reviewed allocations are accepted without an arbitrary size cap.
[ESP-IDF's partition loader](https://github.com/espressif/esp-idf/blob/v5.5.5/components/esp_partition/partition.c#L152)
assigns the default flash chip to entries read from the on-device table.
Missing, mistyped, undersized, unaligned, out-of-bounds or unmountable storage is an error, not permission
to format another partition.
Initial provisioning requires a verified empty typed allocation and a filesystem
image built for exactly the allocated size. Keep that operation separate from the raw Outrigger
app installation. Launcher's generic merged-image import recognizes standard
filesystem subtypes; this custom entry is not an automatically imported payload.
The hardware mount/provisioning test remains separate from these host checks.

## Verified Launcher behavior

| Path | Actual production code exercised | Result |
| --- | --- | --- |
| Default install-data reclaim | `launcherPartitionIsRemovableInstallData`, `launcherPartitionRemoveInstallDataPartitions` | Both removal passes retain subtype `0x40`; standard `0x82`/`0x83` are removable regardless of label. |
| Outrigger app replacement selection | Complete `launcherSelectInstallLayout` and allocation helpers | Selecting the existing Outrigger app slot retains Launcher, FM1 Buddy, Stream Deck and the store; no flash I/O occurs during layout selection. |
| App uninstall | Complete `launcherDeleteAppByLabel`, normalization, compaction and migration | The selected Outrigger app is erased. Even stale FAT/SPIFFS metadata naming `outr_store` cannot select subtype `0x40` for deletion. |
| Registry pruning | Complete `launcherPruneAppRegistry` | Only stale `l_apps` metadata is removed; matching custom data remains associated while its app exists. No partition bytes are erased or written. |
| Compaction | `launcherPartitionCompact` | The custom store is retained with its label, subtype and size, but its offset can change. |
| Raw migration | Complete `launcherPartitionMigrateMovedData` and real LittleFS patch helpers | Both forward and reverse overlapping moves preserve complete 4 and 6 MiB stores byte-for-byte. Matching-size LittleFS probe metadata does not trigger a resize patch. |
| Table repair | Complete `launcherUpdateRepairPartitionTable` and boot-partition helpers | A valid store above the boot region survives normal repair, selected-Outrigger app removal, and repair with missing NVS. |

Compaction deliberately erases destination sectors before copying data. The
verified guarantee is preservation of the logical store and all its bytes, not
a fixed physical address or a promise of zero erase calls. The fixture checks
that unchanged Launcher, FM1 Buddy and Stream Deck allocations receive no erases
and that their complete contents remain unchanged during Outrigger uninstall.

Launcher remains a general firmware manager: other OTA applications can still
be selected explicitly for replacement. These tests select **Outrigger's** app
slot; they do not turn FM1 Buddy or Stream Deck into intrinsically protected OTA
types. Similarly, the repair API removes an OTA app at the explicitly supplied
address. Supplying another app's address is outside the tested managed workflow.

## Exclusions and recovery

Explicit advanced partition removal or filesystem formatting remains destructive.
An entry with a reserved boot label or an invalid allocation overlapping the
required boot area can be removed during boot-table repair. Those are not valid
`outr_store` allocations. Custom subtype `0x40` does not protect against arbitrary
raw writes, a full-flash replacement, intentional partition resizing or format.

Back up the store's entire current allocation before partition edits, formatting,
moving firmware between environments or investigating corruption. Resolve its
current offset by label/type/subtype; never reuse a historical offset after
compaction. Retain its size, checksum and partition-table snapshot. A restored
image must target the verified current allocation and match the expected size.

Changing capacity is not a normal app update or compaction operation. Export and
checksum the complete file tree as well as the original raw image/table, create
a new filesystem for the new geometry, restore all files and verify its contents
before explicitly provisioning it. Never resize by truncating/padding a raw image
or changing its table entry alone. Keep the original image for rollback. See
[FREENOVE_LAUNCHER.md](FREENOVE_LAUNCHER.md) for initial 4 MiB capacity evidence and
content-dependent limits; the upstream import reserve is not a worst-case
LittleFS backup guarantee. Future app slots and the SD firmware library remain
dynamic; store ownership is independent of a four-app count.

These tests do not prove power-loss safety of a multi-sector migration, real
flash behavior, a valid mounted filesystem, USB/MIDI behavior or backup recovery
on the physical screen. Keep full platform/store backups and retain those tests
as pending until actually performed.

## Reproducing the host evidence

Run from the Outrigger clone in PowerShell:

```powershell
. F:\ESP32Platform\src\esp32-platform\scripts\Enter-Project.ps1
& .\tests\launcher_store_run.ps1
```

The runner reuses installed VS2019 MSVC/Windows SDK and the existing F: Python
environment. It does not install dependencies. Generated C++, objects, executable,
source manifest and logs go under `F:\ESP32Platform\audit\host-tests`.

The C++ function bodies are extracted from the checked Launcher source with only
CRLF-to-LF normalization;
they are not Python translations of its decisions. Arduino String, flash I/O,
allocation, user confirmation and registry storage are bounded host stand-ins.
Table serialization/MD5, physical table writes, OTA metadata writes and reboot
are mocked and are **not** claimed validated. The real LittleFS patch code is
isolated in a namespace solely to avoid colliding internal helper names.

Successful 4/6 MiB evidence: `F:\ESP32Platform\audit\host-tests\20261122-235934-launcher-store`.
Earlier harness-development runs failed; only a zero build and run result in
`result.json` is a pass. Production functions generate normal host-width compiler
warnings under `/W4`; none were edited or suppressed to manufacture a pass.
