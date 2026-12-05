# Outrigger — Freenove platform integration

This branch preserves the original project and adds a documented downstream
integration. Upstream README content remains below its entry-point link.
The guide does not change source/dependency license boundaries.

- Original source: https://github.com/chadthornton/outrigger
- Retained base: 4cf99127a0f2224a69dca41783e0906251eeeecb
- Reviewed development head: a9f5f3992b3bc63df45a3d95c525cd7b2124a119
- Qualified code checkpoint: c35eea932777e853f55f4e3216b09ecca7762e2f
- Root source license: GPL-3.0-only; dependencies/assets remain separate.

## Downstream changes and date

Modified by ESP32 Platform contributors during 2026-11-22 through 2026-12-05;
this integration/publication note was prepared 2026-12-05. Original authorship,
source history and required notices are retained.

Adds freenove_40 through a board profile, Setup return, managed updater boundaries, separate settings and a runtime-owned variable-size store with minimum4MiB. Preserves the application instead of replacing its FM1 features with approximations.

## Build and source

Use Arduino CLI1.5.1/core3.3.12, LVGL9.6.0, Arduino_GFX1.6.9 and vendored EspUsbHost2.10.1. Read [Freenove integration](docs/FREENOVE_LAUNCHER.md), [recorded build](docs/WINDOWS_BUILD.md) and [store preservation](docs/STORE_PRESERVATION.md). The Windows wrapper deliberately checks maintainer paths; clean external reproduction is not yet qualified.

The maintained workstation builds are recorded; a fresh external developer
machine has not been qualified. A documentation/notice-only publication commit
is not a new firmware build or physical result.

## Integration and data ownership

Read NOTICE: GPL version3 with no later grant confirmed. Do not bundle external wl82loader, stock pedal images or private store images without resolved redistribution rights. Preserve outr_store DATA subtype0x40 ownership, validate runtime bounds and never autoformat on mount failure.

On managed firmware install only a measured/checksummed ESP32-S3 raw app through
Launcher after verified current flash/SD backups and live ownership checks.
Never substitute a generated factory image, bootloader or partition table.
Use dynamic allocation rather than reserving all remaining flash for an app.

## Qualification

Installed with 4 MiB store; owner reports basic pedal use and touchscreen return.

Source inspection, host tests, successful compilation, ROM image verification
and actual hardware/owner use are distinct. Detailed pedal/update/store, second
Mac, outage/hold/profile and full-image restoration checks must not be inferred
from another result. Public binary/license clearance is separate from source
publication. No private backups, runtime pairing state or test ZIPs are included
as approved public artifacts.
