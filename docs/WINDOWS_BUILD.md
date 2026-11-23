# Windows build for the Launcher-managed Freenove port

Use PowerShell in this component checkout. The workstation's approved project
root is `F:\ESP32Platform`; scripts reject other roots/output volumes. Each
script enters the coordinating environment before tool or build operations.
No script in `tools/windows/` flashes, opens a serial port, writes a partition
table or provisions device storage.

## Pinned tools and libraries

| Component | Version | Location / source |
| --- | --- | --- |
| Arduino CLI | 1.5.1 | `F:\ESP32Platform\tools\arduino-cli\1.5.1\arduino-cli.exe` |
| ESP32 Arduino core | 3.3.12 | Arduino data directory below |
| LVGL | 9.6.0 | Arduino user libraries below |
| GFX Library for Arduino | 1.6.9 | Arduino user libraries below |
| EspUsbHost | 2.10.1 | Existing vendored `lib/EspUsbHost` and its notices |
| ESP-IDF / esp_littlefs in S3 SDK | 5.5.5 / 1.22.3 | Actual Arduino 3.3.12 `versions.txt` and component header |
| Firmware Python | Existing approved environment | `F:\ESP32Platform\envs\firmware\Scripts\python.exe` |

Bootstrap the CLI, or add `-InstallCoreAndLibraries` to install the pinned core
and display libraries using their official package/library indexes:

```powershell
.\tools\windows\Initialize-Toolchain.ps1 -InstallCoreAndLibraries
```

The CLI Windows ZIP comes from
[Arduino's v1.5.1 release](https://github.com/arduino/arduino-cli/releases/tag/v1.5.1).
Its SHA-256 is
`fabe42e0eb04d00e776a66178299ff95a46c623dbc260f997e58fd514853dd40`.
The bootstrap checks both this pin and the official checksums file before
extracting, then checks the installed executable against that verified archive.
It keeps licenses in the tool directory and original downloads on F:.

The explicit configuration is
`F:\ESP32Platform\config\outrigger-arduino-cli.yaml`:

- Core/tools: `F:\ESP32Platform\tools\arduino-data`.
- Package downloads: `F:\ESP32Platform\downloads\arduino`.
- Arduino user libraries: `F:\ESP32Platform\src\arduino\libraries`.
- Compiler cache/build working files: `F:\ESP32Platform\caches\arduino-outrigger`.
- TEMP/TMP/TMPDIR and remaining package caches follow `Enter-Project.ps1`.

Core installation uses
[Espressif's official Arduino index](https://espressif.github.io/arduino-esp32/package_esp32_index.json).
Arduino CLI verifies package checksums from that index; library installations
use the official Arduino library index. The core package installs its declared
tool dependencies for other ESP32 targets as well; these stay on F:.
`installed-inventory.json` beside the CLI archive records exact installed
versions and CLI archive/executable hashes. This inventory is a local artifact,
not source or proof of firmware operation.

The installed S3 SDK archive independently hashes to
`08f4e7292fee97dc011dc64e3c670a9a4e83a6b52a604c4b9b18ab2885cdd092`
(91,711,095 bytes, official `esp32s3-libs-3.3.12.zip`). Its `versions.txt`
identifies ESP-IDF `v5.5.5 b774170ff46`, lib-builder `6671d0b` and esp_littlefs
1.22.3. This supersedes the older 1.22.1 inspected in the PlatformIO SDK during
preparation. The [1.22.3 primary source](https://github.com/joltwallet/esp_littlefs/blob/v1.22.3/src/esp_littlefs.c)
still looks up an explicit filesystem partition label using DATA/ANY subtype
(lines 1425–1429). That supports the custom-data-subtype design; an actual mount
test remains separate evidence.

## Prepare, then compile when the shared build slot is free

```powershell
.\tools\windows\Build-Freenove.ps1
```

Without `-Compile`, this checks pinned tool/library versions, validates the
board table and generates a reviewable build plan and headers. It does not
compile firmware. Actual MCU builds are serialized with the other component
builds on this workstation; after coordination:

```powershell
.\tools\windows\Build-Freenove.ps1 -Compile
```

The compile branch acquires `F:\ESP32Platform\audit\firmware-build.lock` using
an exclusive `FileShare.None` handle before generated headers or compiler work;
it releases that handle in `finally`, including failures. An occupied slot
fails immediately. `SOURCE_DATE_EPOCH` comes from the source commit's `%ct`.
The plan and result both record that epoch, the source commit/dirty state and
validated CLI/core/LVGL/Arduino_GFX versions.

Optional `-OutputDirectory` must resolve under the approved F: project root.
The default output is `builds\outrigger-freenove_40-<commit>[-dirty]` under that
root; the reusable build working directory is in the cache. Generated
board_config.h, fw_version.h and an empty release bench_boards.h live outside
source. The bench header is generated without a hardware registry and contains
no device identities.

This translates upstream `make build` to native Windows invocation, with:

- Board `freenove_40`, FQBN
  `esp32:esp32:esp32s3:USBMode=default,FlashSize=16M,PSRAM=opi`.
- Full-function `hub-loader`: APP_LOADER=1, APP_WEB_UI=1 and
  FM1_LOADER_WRITES=1. Pedal operations still require upstream's normal safety
  checks and intentional user actions.
- OUTRIGGER_LAUNCHER_MANAGED=1, preserving ESP32 update/boot ownership in Launcher.
- ESP_USB_HOST_MAX_SERIAL_PORTS=0, preserving scarce USB host channels.
- Existing LVGL C/C++ include configuration, generated-header paths and vendored
  library arguments. The sketch include directory is also explicit so shared
  libraries can include the integration header.
- A 3 MiB raw-app compile limit. No BENCH, DIAG_DEFAULT_ON, SOAK,
  WIFI_BOOTLOOP, OTA_NEVER_CONFIRM or Recorder/Synth flags are enabled.
- Windows' packaged ctags path, without the Makefile's Homebrew override.

Include roots use normalized `-IF:/...` tokens without embedded quote characters.
The pinned Windows GCC treats an argument containing `-I"F:/..."` as a literal
quoted directory; a direct header-preprocessor probe failed with that form and
passed with the unquoted token. Include paths containing whitespace are refused
instead of silently producing a broken recipe.

On success, the raw application is `waveshare_169.ino.bin`; the shared upstream
sketch name is intentional. `build-result.json` records its exact source commit,
dirty state, length and SHA-256. Compilation is not a hardware pass.

**Install only the checked raw application through the platform's reviewed
Launcher procedure.** Arduino also emits standalone bootloader/table/merged
artifacts; none may be flashed onto the multiboot platform. The separately
owned `outr_store` filesystem must be provisioned and preserved by the
coordinating process. These scripts never format or provision it, and never
download or embed `wl82loader.bin`.

For separate offline filesystem preparation, littlefs-python 0.19.0 already
exists in `F:\ESP32Platform\tools\platformio\penv\Scripts\python.exe`.
Use that approved interpreter with the reviewed store-image tool rather than
creating another Python environment. A verified host image is not permission
for these build scripts to write it to a device.

## Verification scope

The scripts' PowerShell syntax and no-compile entry point can be checked before
a firmware build. Host C++ tests use a discovered MSVC installation with every
object/executable/log output under F:. Target Xtensa GCC is not a host compiler.
The parent agent records actual host-test, firmware-build and physical-screen
results separately. Neither successful tool installation nor a prepared build
plan establishes USB MIDI, store safety, Elgato operation or touch behavior.

Recorded 2026-11-23 UTC: CLI/core/library installation and pinned-version
inventory passed; all three PowerShell files parsed without errors. The
no-compile wrapper entry point passed board validation (four profiles), generated
the Freenove/empty-bench/version headers and saved its build plan under F:.
No MCU compile or device operation was performed by that preparation run.
