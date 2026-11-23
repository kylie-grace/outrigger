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
| MCU / flash / PSRAM | ESP32-S3,16MiB flash,8MiB octal PSRAM |
| Display | ST7796, native320x480, rotation1, landscape480x320, IPS |
| SPI MOSI/MISO/SCK/CS/DC | 11/13/12/10/46,40MHz |
| Display reset/backlight | no reset GPIO /45 active high |
| Touch | FT6336-family at0x38, SDA16/SCL15/RST18/IRQ17 |
| Audio | GPIO1 held high, amplifier disabled |
| USB | native S3 connector, GPIO19/20; host and Computer mode share it |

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

Pins: Arduino CLI1.5.1, ESP32 core3.3.12, LVGL9.6.0, Arduino_GFX1.6.9 and
vendored EspUsbHost2.10.1. The build selects `OUTRIGGER_LAUNCHER_MANAGED=1`,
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
sleep with a100ms timer wake. It checks APP_TEST at0x10000 first, and preserves
the selected OTA application and settings. The platform's `DDLB=false` policy
is required. Physical timed return, USB note cleanup and every reset path remain
to be tested; source inspection is not proof that they work on this board.

Computer mode retains firmware-library transfer and board-profile protocols.
It does not authorize using the upstream full-device installer on a multi-app
board. Use Launcher to update the screen application.

## Owned persistent store

Managed storage is explicitly **DATA subtype0x40, label `outr_store`,6MiB**.
Both Loader and Computer-mode add-firmware paths verify the label's data
partition, exact subtype and size before mounting. They mount with
`formatOnFail=false`; a wrong/missing/unreadable allocation reports an error.
It is never silently formatted or replaced with another app's data partition.

Exact Arduino3.3.12 S3 SDK contains esp_littlefs1.22.3; its explicit-label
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
The local initial6MiB loader-only image was created and host-mounted/readback
checked with littlefs-python0.19.0; this is not an ESP32 mount or physical test.

## Qualification and capacity

The six-MiB allocation fits the current16MiB platform with native deck and an
Outrigger app up to3MiB; final offsets must use the actual compiled size and live
table. Store capacity for arbitrary pedal contents is not yet established.
Keep upstream free-space checks: adding a package requires1,716,224 free bytes
for its package and backup reserves. Baseline/latest backups, sector deduplication,
directory metadata and pending transactions make capacity content-dependent.
No promise is made that the maximum ten package entries all fit.

Executed host checks at implementation time:

- Four board profiles validate and43 board-generation/blob tests pass.
- Actual managed updater/store code compiles with MSVC `/W4 /WX`; update ingress,
  running-app confirmation, absent/wrong-subtype/wrong-size store cases pass.
- Actual Launcher extraction/source-preservation checks are detailed separately
  in STORE_PRESERVATION; they do not simulate a power cut or prove hardware mount.

MCU compilation, actual Outrigger boot/display/touch, timed return, real MIDI,
pedal backup/switching, content capacity and cold-start testing are still pending
at this source revision. The user will test the real FM1 after all screen apps
are ready. Direct USB replaces the workstation connection; do not infer physical
MIDI success from a build or console response. A powered hub/controller is needed
for the full routing rig, within the existing eight-channel limit.
