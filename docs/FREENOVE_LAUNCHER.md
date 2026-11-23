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

Managed storage is explicitly **DATA subtype 0x40, label `outr_store`, 6 MiB**.
Both Loader and Computer-mode add-firmware paths verify the label's data
partition, exact subtype and size before mounting. They mount with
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
The local initial 6 MiB loader-only image was created and host-mounted/readback
checked with littlefs-python 0.19.0; this is not an ESP32 mount or physical test.

## Qualification and capacity

The six-MiB allocation fits the current 16 MiB platform with native deck and an
Outrigger app up to 3 MiB; final offsets must use the actual compiled size and live
table. Store capacity for arbitrary pedal contents is not yet established.
Keep upstream free-space checks: adding a package requires 1,716,224 free bytes
for its package and backup reserves. Baseline/latest backups, sector deduplication,
directory metadata and pending transactions make capacity content-dependent.
No promise is made that the maximum ten package entries all fit.

Executed host checks at implementation time:

- Four board profiles validate and 43 board-generation/blob tests pass.
- Actual managed updater/store code compiles with MSVC `/W4 /WX`; update ingress,
  running-app confirmation, absent/wrong-subtype/wrong-size store cases pass.
- Actual Launcher extraction/source-preservation checks are detailed separately
  in STORE_PRESERVATION; they do not simulate a power cut or prove hardware mount.

### Compiled artifact, 2026-11-23 UTC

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

The private loader-only `outr_store.bin` is 6,291,456 bytes with SHA-256
`ce9666b475c479999da653accf35998a40d36a294fefc6be5ae45ef82cbdc45b` under
`F:\ESP32Platform\builds\outrigger-loader-store-20261123`. Its geometry CSV
uses image-relative offset zero, **never a device flash address**. Actual device
allocation remains the coordinating process's responsibility; label lookup makes
store-before-app and app-before-store layouts equally valid.

Actual Outrigger boot/display/touch, store mount, timed return, real MIDI,
pedal backup/switching, content capacity and cold-start testing are still pending.
The user will test the real FM1 after all screen apps
are ready. Direct USB replaces the workstation connection; do not infer physical
MIDI success from a build or console response. A powered hub/controller is needed
for the full routing rig, within the existing eight-channel limit.
