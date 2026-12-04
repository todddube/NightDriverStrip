# Session Status — read this first

**Last updated:** 2026-12-04, end of session. **HEAD:** `aedbb1a4` on `main`, pushed to `origin` (todddube/NightDriverStrip).
The tree is clean. The last CI run (`be93eeb3`, started manually) passed both jobs.

This is the hand-off for the next working session: where things stand, what is verified, and what to do next, in order.
Background: [FORK_PLAN.md](FORK_PLAN.md) (full review + phases), [OWNER_TODO.md](OWNER_TODO.md) (owner-only items),
[BACKUP.md](BACKUP.md) (backup/restore).

## Where we are

| Phase | State |
|---|---|
| 0 · Safety | Done. Pinned deps; fixed the stoi reboot, fader blackout, preview socket leak, interval clear; reset confirmations |
| 1 · Cut & slim | Done. Cut from upstream at tag `upstream-cut-2026-12`; `platformio.ini` has only `mesmerizer` + `mesmerizer_usb`; Makefile; clangd; lean CI; docs in `docs/` |
| 2 · Firmware hardening | **Coded + reviewed, NOT run on hardware**: effect-list lock, merged + atomic persistence (`"fi"` factory IDs), 400/404 API, network-effect mutexes, NetworkReader lifetime, ring buffer / packets / palette / reset fixes |
| 3 · Restructure | Web UI items done and browser-verified. Display subsystem and other projects' effect lists removed. Firmware metadata/IDs and the board profile are **held until the Phase 2 board test** |
| Backup | 2026-12-04 backup taken (git tag `backup/pre-2026-12-04` → `629091d3`, bundle, settings JSON, rebuilt firmware). **Missing: the raw USB flash dump** |

**The board** (`mesmerizer.local`, currently 192.168.4.24) still runs the **pre-session firmware** (built Nov 01 2026
11:07:32, from `629091d3`). Nothing from today has been flashed.

## Next steps, in order

1. **USB flash dump.** Connect the Mesmerizer over USB, then run `make flash-dump` (add `PORT=/dev/cu.…` if it picks the
   wrong port; `/dev/cu.usbmodemSN234567892` is a USB-C hub, not the board). This completes the backup with a bit-exact
   copy of the firmware, NVS and SPIFFS. Record it in BACKUP.md's 2026-12-04 table.
2. **Settings snapshot right before flashing:** `make backup-device`.
3. **Flash today's firmware:** `make ota` (OTA via `mesmerizer.local`).
4. **Board test** (checklist in OWNER_TODO.md):
   - `make restore-device FILE=<step 2 file>` must say "nothing to restore". That proves the first-boot `effects.cfg`
     migration kept the order, enabled flags and settings.
   - Effects fade (~2 s) instead of the ~4 s blackout.
   - Next/prev, enable/disable, drag-reorder and the settings dialog work.
   - Weather/Stocks/Subs draw.
   - "Reboot Device" restarts cleanly.
   - The UI's Deploy card says "firmware up to date".
   - If anything is off: `make monitor` for logs, `make restore-device … APPLY=1` for settings, `make flash-restore` for
     a full rollback.
5. **After the board test passes**, resume Phase 3:
   - Firmware effect metadata (category, stable key) in `GET /effects`, then switch the UI from index keys to IDs
     (review item U5).
   - Board-profile header and the remaining per-board branches in `main.cpp`/`globals.h`. Prove each removal with
     `tools/macro_snapshot.py` (macro + disassembly diff).
   - Phase 2 leftovers that need measurement: drop `-mfix-esp32-psram-cache-issue`, compile-time log level, matrix calc
     CPU %, serialization stall on save, mDNS AAAA stall (enable IPv6?).
6. **Owner decisions still open** (OWNER_TODO.md): keep or drop the IR remote, incoming-frames socket, ColorData server,
   telnet console, Improv, and the network effects.

## Things to know before touching anything

- **Pushes don't trigger CI.** Start it with `gh workflow run CI.yml -R todddube/NightDriverStrip --ref main` and watch
  it with `gh run watch`. The fix needs the GitHub web UI (OWNER_TODO.md).
- **mDNS stalls ~5 s on macOS.** The ESP32 never answers the AAAA query. Use `curl -4`, or Python
  `socket.gethostbyname`. The Vite dev server already resolves the name to IPv4 at startup.
- **The repo is in iCloud-synced `~/Documents`.** Moving it is deferred by the owner. Expect occasional `" 2"` duplicate
  files; `.gitignore` covers them.
- **Persistence now merges by factory ID.** Adding effects anywhere in `RegisterAll()` is safe. Changing an effect's
  constructor arguments resets that effect's settings.
- **Threading rules:** hold `effectManager.LockEffects()` when walking `EffectsList()` outside the draw task.
  Network effects use `_dataMutex`, always taken after the effects lock.
- **Verify UI work in a headless browser** against the board (browser-automation skill), with device POSTs intercepted
  via `page.route`. In patchright, `page.evaluate` runs in an isolated world, so overrides like `document.hidden` need
  an injected `<script>`.
- **Firmware checks:** `pio run -e mesmerizer` (or `make check` for everything). The UI needs `cd site && npm run lint
  && npm test` (lint must stay at 0 warnings; `exhaustive-deps` is an error).
- **Commit style:** small, focused commits with explanatory messages, pushed to `origin` after each step (the owner
  asked for this). Never push to `upstream`.
