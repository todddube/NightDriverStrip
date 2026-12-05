# Backup & Restore

There are four layers. Use the highest one you have for the situation.

| Layer | What it captures | Needs | Restore |
|---|---|---|---|
| **1. Raw flash dump** | *Everything*, bit for bit: bootloader, partition table, running firmware, NVS (Wi-Fi credentials), SPIFFS (`effects.cfg`, `current.cfg`, `device.cfg`) | USB cable | `make flash-restore IMAGE=…` |
| **2. Device settings export** | Device settings, effect order and enabled flags, every effect's settings, interval, current effect | Network | `make restore-device FILE=… APPLY=1` |
| **3. Firmware image** | A flashable build of a given source version: **GitHub Releases** (`make publish`) or local (`make release`) | — | Wi-Fi: `make ota-release TAG=…`; USB: `make recover IMAGE=…-full.bin` |
| **4. Git** | All source, branches and tags (GitHub, plus a local bundle file) | — | `git clone <bundle>` / `git checkout <tag>` |

Backups live in `backups/<date>/` (git-ignored; the repo folder is iCloud-synced, so they are copied off the machine).

## Taking a backup

```bash
make backup-device                 # layer 2: backups/<today>/device/device-backup-*.json
make flash-dump                    # layer 1: plug in USB first; ~1-2 min at 921600 baud
make flash-dump PORT=/dev/cu.usbserial-XXXX   # if auto-detection picks the wrong port; the Mesmerizer's FTDI
                                              # chip shows two ports: use the second (…01). Add BAUD=230400 if
                                              # it fails with "Corrupt data" (USB hubs)
make publish                       # layer 3: GitHub builds HEAD and publishes a release (vYYYY.MM.DD)
make release                       # layer 3 (local): copy the current local build's images to releases/<tag>/
git bundle create backups/<date>/git/all.bundle --all   # layer 4, offline copy
```

**Before flashing new firmware, take layer 2 at least, and layer 1 if the board is on USB.**

## Restoring

- **Everything back exactly as it was (USB):** `make flash-restore IMAGE=backups/<date>/flash/mesmerizer-flash-*.bin PORT=… BAUD=230400`.
  It writes the full 8 MB dump at 0x0. Hold BOOT while connecting if auto-reset fails.
- **Go back to a published version (no local build needed):** `make ota-release TAG=v2026.12.05` downloads the
  release, verifies its checksums and flashes it over Wi-Fi. Settings and Wi-Fi are kept, because release images
  carry no Wi-Fi credentials and the firmware falls back to the ones stored on the board.
- **Firmware broke but the settings are fine:** reflash a known-good image over USB with `make usb`, or with
  `make recover IMAGE=…merged_image.bin`. Note that `recover` **erases** flash first (Wi-Fi falls back to `secrets.h`,
  effect settings reset), so follow it with layer 2.
- **Settings or effect list lost (e.g. after a reset):**
  1. `make restore-device FILE=backups/<date>/device/device-backup-*.json` shows what it would change (a dry run).
  2. Add `APPLY=1` to write it.
  - Effects are matched by name. Restoring onto a different firmware version works for every effect the device still has.
- **Wi-Fi credentials:** they are in `include/secrets.h` (a copy is kept in `backups/<date>/local-config/`, readable
  only by you) and in NVS (only a raw flash dump contains NVS). Improv over USB serial can also set them.

### What the API export does *not* contain
Wi-Fi credentials, write-only settings (the OpenWeather API key), and anything not exposed by `/settings` or
`/settings/effect`. A raw flash dump has all of it.

## Backup of 2026-12-04 (before the review/refactor session)

Taken before any of the Phase 0–3 firmware was flashed. The board was then running firmware built **Nov 01 2026
11:07:32** (v040, 2,081,232 bytes) at `mesmerizer.local` (192.168.4.24).

| Layer | Location | Verified |
|---|---|---|
| 4 Git | Tag **`backup/pre-2026-12-04`** → `629091d3` (pushed to GitHub); `backups/2026-12-04/git/NightDriverStrip-all-refs.bundle` (1.1 GB, all refs) | `git bundle verify` OK; a clone from the bundle checks out `629091d3`, with 13 tags |
| 2 Settings | `backups/2026-12-04/device/device-backup-20261204-150550.json` (62 effects, 59 enabled; disabled: Bananaman, Subs, Twister; 17 device settings; 62 effect setting sets; interval 60 s) | Dry-run restore onto the unchanged board: "nothing to restore". On a deliberately altered copy it found exactly the four changes (a move, an enable flag, brightness, an effect setting) |
| 3 Firmware | `backups/2026-12-04/firmware/` (`merged_image.bin`, `firmware.bin`, bootloader, partitions, ELF, `SHA256SUMS`) | Built from `629091d3` with the library versions of the original build. **Not byte-identical:** 2,074,560 vs 2,081,232 bytes on the device (0.3% smaller; library or uncommitted Nov 1 differences). Functionally the same source, but not a bit-exact copy |
| 1 Flash dump | `backups/2026-12-04/flash/mesmerizer-flash-20261204-152949.bin` (8 MB; SHA-256 `314d17d8…dfcbbd` in `SHA256SUMS`). Read over USB (`/dev/cu.usbserial-21201`, FTDI FT2232 second channel) at **230400 baud**; 921600 and 460800 failed with "Corrupt data" | esptool verified the read. Partition table matches `partitions_custom_8M.csv`. Both OTA slots hold app images, and the image contains the running build string (`Nov 01 2026 11:07:32`) and `effects.cfg`/`current.cfg`/`device.cfg`. The board came back up on the same build |
| Local config | `backups/2026-12-04/local-config/include_secrets.h` (Wi-Fi credentials; mode 600) | |
