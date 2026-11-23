# Freenove FNK0104S under Launcher

The `freenove_40` board profile targets the four-inch 480x320 FNK0104S, not
Freenove's 2.8-inch FNK0104B. This port reuses Outrigger's existing ST7796,
FT6336 and LVGL implementations. It preserves the upstream GPL-3.0 source,
history, NOTICE and dependency licenses. Upstream baseline is
`4cf99127a0f2224a69dca41783e0906251eeeecb`.

The intended application is **hub-loader with WRITES=1**: MIDI routing and the
existing FM1 backup, library, firmware switching and save-state functions.
`everything` is not a fuller production variant: its Recorder flag is reserved,
diagnostics starts enabled, and its default pedal write permission is off.
The current Makefile is authoritative over older architecture prose.

## Hardware

| Function | Configuration |
| --- | --- |
| MCU / flash / PSRAM | ESP32-S3, 16 MiB flash, 8 MiB octal PSRAM |
| Display | ST7796, native 320x480, rotation 1, landscape 480x320, IPS |
| SPI MOSI/MISO/SCK/CS/DC | 11/13/12/10/46, 40 MHz |
| Display reset/backlight | no reset GPIO / 45 active high |
| Touch | FT6336-family at 0x38, SDA 16 / SCL 15 / RST 18 / IRQ 17 |
| Audio | GPIO 1 held high, amplifier disabled |
| USB | native S3 connector, GPIO 19/20; host and Computer mode share it |

Backlight and touch-reset GPIO holds are released before initialization for a
warm handoff from another application. Board-specific Waveshare SPI-mode and
cold-power restart workarounds are not copied. The profile remains `tested:false`
until Outrigger itself is physically qualified; earlier Launcher/FM1 display
qualification is not an Outrigger or pedal-connectivity test.

## Build

Use [WINDOWS_BUILD.md](WINDOWS_BUILD.md). The explicit Windows entry point is:

```powershell
. F:\ESP32Platform\src\esp32-platform\scripts\Enter-Project.ps1
.\tools\windows\Build-Freenove.ps1          # prepare/inspect only
.\tools\windows\Build-Freenove.ps1 -Compile # serialized MCU build
```

Pins: Arduino CLI 1.5.1, ESP32 core 3.3.12, LVGL 9.6.0, Arduino_GFX 1.6.9 and
vendored EspUsbHost 2.10.1. The build selects `OUTRIGGER_LAUNCHER_MANAGED=1`,
APP_LOADER/APP_WEB_UI/FM1_LOADER_WRITES=1 and no BENCH, SOAK or automatic
diagnostic/restart variant. Serial-interface claims remain disabled to preserve
the S3's eight USB host channels. A managed BENCH build is refused at compilation.

**Install only the raw `waveshare_169.ino.bin` through Launcher.** Do not flash
Arduino's generated bootloader, partition table, recovery or merged/factory
image. The upstream standalone table is still present for standalone upstream
builds and is incompatible with the existing multi-app platform.

## ESP32 updates and return

The managed build compiles a separate `launcher_update.cpp`: ESP32 receive
begin/write/end always refuse, abort does nothing, and no recovery app/record is
used. Only the actual running application's pending-verification state can be
confirmed after a healthy startup. The standalone updater also refuses its
mutation paths if an APP_TEST partition is present, protecting other OTA slots
if a standalone build is accidentally installed under Launcher.

This affects **screen firmware updates**, not the separate FM1 pedal Loader.
Existing pedal compatibility, backup-before-switch, address guards, user holds
and unsupported firmware/head/chip restrictions stay intact.

Choose **Setup → Return to Launcher**, or the same button in Computer mode.
Return refuses during a Loader job or Computer-mode firmware transfer. It
quiesces the serial worker before leaving, sends best-effort sustain-off/all-
notes-off to connected FM1 endpoints, stops USB/diagnostics, and enters deep
sleep with a 100 ms timer wake. It checks APP_TEST at 0x10000 first, and preserves
the selected OTA application and settings. The platform's `DDLB=false` policy
is required. Physical timed return, USB note cleanup and every reset path remain
to be tested; source inspection is not proof that they work on this board.

Computer mode retains firmware-library transfer and board-profile protocols.
It does not authorize using the upstream full-device installer on a multi-app
board. Use Launcher to update the screen application.

Normal first boot starts USB host mode, even with a workstation cable attached;
there is no automatic PC detection. The COM port disappears once the host starts.
Computer mode requires its explicit on-screen request and a restart. For initial
installation, stage and independently verify the image before allowing its first
boot. A simultaneous Computer-mode profile restart can win over Return during
the profile reply delay; completed store work is already quiescent. Avoid issuing
both actions together. This interaction remains a pending physical test.

## Owned persistent store

Managed storage is explicitly **DATA subtype 0x40, label `outr_store`**, initially
**4 MiB**. Its allocation size is configurable in the reviewed partition layout,
with a 4 MiB minimum and 4 KiB aligned size/address. Both mount paths require
the main flash chip and bound the allocation against both SDK-configured and
physically detected flash size; there is no arbitrary 6 MiB maximum. They mount with
`formatOnFail=false`; a wrong/missing/unreadable allocation reports an error.
It is never silently formatted or replaced with another app's data partition.

Exact Arduino 3.3.12 S3 SDK contains esp_littlefs 1.22.3; its explicit-label
lookup uses DATA/ANY subtype. See [STORE_PRESERVATION.md](STORE_PRESERVATION.md)
for primary references and actual Launcher source tests. Custom subtype40 is
kept by Launcher's default app uninstall/reclaim behavior and raw migration;
advanced explicit partition deletion/formatting and interrupted relocation
remain separate risks. Keep verified independent backups. An app deletion must
not imply deleting pedal safety backups.

The ordinary SD merged-image importer recognizes81/82/83, so it does not create
this allocation. Initial provisioning is a separately reviewed exact partition
creation plus a verified, matching-size filesystem image written only to that
new allocation. The coordinating project owns that device operation. Raw app
updates leave the store alone. Never use upstream `make flash-store` on this
platform: its standalone offset and erase assumptions are wrong here.

Managed preferences use `outr_ui`, `outr_boot`, `outr_wifi`, `outr_board`.
No standalone `ota` record is used. No global NVS erase or migration of another
application's namespaces occurs. Preserve FM1 Buddy records, native deck `vdeck`
and Launcher's own configuration.

### Private loader image

Only the loader blob is needed for initial store setup; no stock/community
pedal package is preselected or automatically installed.

- Source: [pinned jl-uboot-tool blob](https://raw.githubusercontent.com/kagaimiq/jl-uboot-tool/adb3f18889e88ac512ce0a3c4d8cc3d3cb30696a/data/loaderblobs/usb/wl82loader.bin).
- Length24,064 bytes, SHA-256
  `d41da6126760c9d66660bcc0cac8d27d221806c5e369a8036921efe68dca5376`.
- Runtime filesystem path: `loader/wl82loader.bin`.
- Host tool `tools/store_image.py` accepts optional `--partition-label` and
  `--loader` while preserving its existing standalone defaults.

The blob's redistribution license is unresolved upstream. It and any filesystem
image containing it stay in ignored private F: artifacts, outside source Git and
public releases. Existing provenance/redistribution scanners are retained.
The local initial 4 MiB loader-only image was created and host-mounted/readback
checked with littlefs-python 0.19.0; this is not an ESP32 mount or physical test.

## Qualification and capacity

The initial 4 MiB allocation leaves room for future applications. This is not a
four-fixed-slot architecture: actual app sizes and the live table determine
resident capacity; additional images can remain in Launcher's SD library and be
installed into selected slots as needed. Do not overwrite another app implicitly.
With the earlier 0x1C0000 Outrigger allocation, the existing prefix through native
deck plus a 4 MiB store and Outrigger would leave 0x540000 (5.25 MiB) free. Final
layout must use the current compiled image size, not that example as a fixed map.

The loader-only image has ten allocated LittleFS blocks, 40,960 bytes, leaving
4,153,344 bytes initially. Upstream import still requires 1,716,224 free bytes:
1,114,112 for backup reserve plus 602,112 for package allowance. This threshold is
not a worst-case guarantee after LittleFS directory/transaction overhead.
A RAM-only synthetic model with fully unique sectors used 2,437,120 bytes for one
full backup, then 3,362,816 after one unique package; a second unrelated backup ran
out of space. These artificial contents measure filesystem overhead, not actual
pedal contents or a physical test. Blank/shared sectors deduplicate in normal use.
Changed saves and retained baseline/latest records make capacity content-dependent;
runtime orphan-sector collection currently follows package removal. No fixed
package count, backup count or unlimited history is promised. Existing backup
storage failures stop before pedal flash writes; do not weaken upstream refusals.
The reproducible synthetic model, interpreter/version inventory and results are
retained under `F:\ESP32Platform\audit\host-tests\20261123-050120-outrigger-capacity`.
It approximates filesystem costs and does not run the complete Library/engine.

Changing store size is an explicit **backup/export → recreate → restore/verify**
operation. Keep a verified full raw image, current partition table and checksums;
export every file, including safety backups and manifests; build a new matching-
size filesystem and copy/verify the complete tree before provisioning it. A raw
image is valid only for its original geometry: do not truncate/pad it or merely
edit the table to resize. Preserve the original rollback image until the new
store is qualified. Firmware never formats or resizes the store on mount failure.

Executed host checks at implementation time:

- Four board profiles validate and 43 board-generation/blob tests pass.
- Actual managed updater/store code compiles with MSVC `/W4 /WX`; update ingress,
  running-app confirmation, missing/mistyped/undersized/unaligned stores,
  external chips, failed capacity queries and overflow/out-of-bounds cases pass.
- Valid 4, 6 and 8 MiB host metadata cases pass; actual Launcher byte-preservation
  checks exercise complete 4 and 6 MiB stores.
- Actual Launcher extraction/source-preservation checks are detailed separately
  in STORE_PRESERVATION; they do not simulate a power cut or prove hardware mount.

### Earlier compiled artifact, 2026-11-23 UTC

The clean source revision `e1114f57093ea1dfd8185cbf8d509bc0e1e62a22` compiled
successfully with source epoch `1795407446` and the pinned Windows toolchain.
Build ID: `20261123-041753-outrigger-e1114f5`.

- Raw application: `F:\ESP32Platform\builds\outrigger-freenove_40-e1114f5\waveshare_169.ino.bin`.
- Length: **1,801,584 bytes**, rounded Launcher allocation **0x1C0000**.
- SHA-256: `8afc450b87524e85cc1cc7673f33cac696ddc6290b62fe30cbcac778ea27644e`.
- Static RAM reported by Arduino: 98,364 of 327,680 bytes. Runtime free memory
  and PSRAM operation have not been measured on this application.
- `build-result.json` alongside the image records the source, tools and digest.
  Audit logs/image inspection are under
  `F:\ESP32Platform\audit\builds\20261123-041753-outrigger-e1114f5`.
- Host esptool inspection validates the image checksum and appended hash, target
  ESP32-S3, 16 MB flash, DIO/80 MHz and ESP-IDF v5.5.5. This is image validation,
  not a physical boot or flash readback.

The initial Windows include-argument failure is retained in the earlier audit;
revision `e1114f5` fixes quoting in the build wrapper. All target translation
units and the final link passed on the retry. The upstream standalone partition
table produces a recovery-name warning; that table is not installed on this
platform. The exclusive shared build lock was independently reopened after exit.

This earlier app enforces exactly 6 MiB and is superseded by the flexible-size
source. Do not use it with the new 4 MiB initial store. The corresponding old
private loader-only `outr_store.bin` is 6,291,456 bytes with SHA-256
`ce9666b475c479999da653accf35998a40d36a294fefc6be5ae45ef82cbdc45b` under
`F:\ESP32Platform\builds\outrigger-loader-store-20261123`. Its geometry CSV
uses image-relative offset zero, **never a device flash address**. Actual device
allocation remains the coordinating process's responsibility; label lookup makes
store-before-app and app-before-store layouts equally valid.

### Current flexible-size build, 2026-11-23 UTC

The updated source `c35eea932777e853f55f4e3216b09ecca7762e2f` compiled cleanly
with source epoch `1795410166`, the same pinned toolchain and managed build flags.
The new mount guard is compiled and host-tested; physical qualification is separate.

- Raw app: `F:\ESP32Platform\builds\outrigger-freenove_40-c35eea9\waveshare_169.ino.bin`.
- Length **1,801,760 bytes**; rounded allocation **0x1C0000**.
- SHA-256: `783f460b042dae182b00fcdaeacd98a96e1ff5e28163a5267e6023aaa2769e56`.
- Static RAM: 98,364 of 327,680 bytes; no runtime free-memory measurement yet.
- `build-result.json` alongside the image records clean source, epoch and tools.
- Audit `F:\ESP32Platform\audit\builds\20261123-050314-outrigger-c35eea9` retains
  the build log, image inspection and outcome. Host esptool validates checksum/hash,
  ESP32-S3, 16 MB flash, DIO/80 MHz and ESP-IDF v5.5.5. The shared build lock was
  independently reopened after the successful run.

New private loader-only image:
`F:\ESP32Platform\builds\outrigger-loader-store-4m-20261123\outr_store.bin`,
4,194,304 bytes, SHA-256
`22ed501271b75b1660373add54171b5795faac32249c9cc36b429eeb4a3ee260`.
Host mount/readback passed with 4,153,344 free bytes. Host preparation does not
establish physical provisioning or runtime mount; the coordinating project's
status records device results. The previous 6 MiB candidate is retained separately.

The owner confirms Outrigger's visible boot/display and touchscreen
Setup → Return to Launcher. Detailed display/touch precision, runtime store
mount, real MIDI, pedal backup/switching, content capacity and cold-start stress
remain pending. These observations do not qualify all board features.
The user will test the real FM1 after all screen apps
are ready. Direct USB replaces the workstation connection; do not infer physical
MIDI success from a build or console response. A powered hub/controller is needed
for the full routing rig, within the existing eight-channel limit.

## Installed platform checkpoint

Source c35eea9 raw app SHA-256
`783f460b042dae182b00fcdaeacd98a96e1ff5e28163a5267e6023aaa2769e56`
is independently ROM-verified at 0x900000 in a 0x1C0000 allocation. The current
DATA/0x40 store is 0x500000/0x400000. These are this device's allocations,
not fixed addresses in the firmware. The resulting platform leaves 5.25 MiB
free for future applications.

After initial Outrigger operation, the complete current 4 MiB store was read
through ROM and independently verified, SHA-256
`71dcf3f27af9add325e1efea411159a76423aa51aa1114aba197acfb7951ebec`.
It is retained privately at
`F:\ESP32Platform\backups\20261123-010525-outrigger-store-ea1ed647\outr_store.bin`.
This runtime snapshot differs from the initial loader-only template; preserve
it rather than restoring a template over current data. The source board's
qualification remains experimental pending the outstanding real-pedal tests.
