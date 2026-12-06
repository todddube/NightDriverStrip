# Session Status — read this first

**Last updated:** 2026-12-06. Everything is committed and pushed to `origin` (todddube/NightDriverStrip); run
`make doctor` for the live picture (tools, board firmware, git, backups, CI).

This is the hand-off for the next working session: where things stand, what is verified, and what to do next, in order.
Background: [PLAN.md](PLAN.md) (full review + phases), [OWNER_TODO.md](OWNER_TODO.md) (owner-only items),
[BACKUP.md](BACKUP.md) (backup/restore).

## Where we are

**2026-12-06 (morning):**
- **The board is back** after being unreachable from ~17:15 on 2026-12-05. Once it was plugged back in it rebooted and
  got a new DHCP address (192.168.4.45, found by its MAC in `arp -a`). `mesmerizer.local` works, which is why the
  docs use the name and never the IP. The outage's cause is unknown (it wasn't on USB, so there's no log). The
  `/dev/cu.usbmodem…` device that showed up is the USB-C hub's "BillBoard" controller, not the board.
- **Flashed** 08:35 (`make ota` of `e3adaade`; firmware = `9c190a1d`, build `Dec 06 2026 08:32:48`) after
  `make backup-device` (`backups/2026-12-06/device/device-backup-20261206-083245.json`). Before this it ran
  `ae7dabce` (build `Dec 05 2026 16:36:33`); the settings backup from before the 2026-12-05 flashes is
  `backups/2026-12-05/device/device-backup-20261205-162106.json`.
- **Board-tested, all pass:**
  - **U5 effect ids** (12/12 checks): `id` integers are unique, and core effects carry a 16-hex-digit `fi`. After
    another client reorders the list, `currentEffect` and `/settings/effect` by `effectId` still reach the right
    effect. An unknown id gives 404, a malformed id 400, and the id wins over the index. Order and current effect
    were restored afterwards.
  - **U10 WebSockets:** one `/ws/frames` viewer gets 27 fps (LEDs at 30). Two viewers share the link
    (11.7 + 15.4 fps), and both keep receiving. `/ws/effects` delivers the change event, and the device closed no
    socket.
  - **Board profile header** (`include/board/mesmerizer.h`): the board runs normally. Audio runs at 66 fps, CPU is
    52%, 97 KB heap is free, mDNS works over IPv6, and all 62 effects are present.
- **Released** `v2026.12.06` from this commit (`make publish`).
- **Owner decisions:** keep the 60 Hz refresh; effect categories are chosen in the web UI (`EFFECT_CATEGORIES` in
  `site/src/util/categories.js`, first pass by Claude, browser-checked: all 62 placed, none in "Other").
- **mDNS name from boot** (flashed 09:42, build `Dec 06 2026 09:39:33`): the board registers its Hostname setting
  (else the unique `esp32-XXXXXX`) when the network task starts, instead of the fixed "esp32" until OTA renamed it.
  Matters once there is a second board. Also ships the new category UI.
- **Ported from the review** (flashed 09:58, build `Dec 06 2026 09:55:37`): frame-socket input checks (four malformed
  packets sent to port 49152 on the board: no crash), HUB75 scroll fix, `TimeTillDue` sign, Wave, Stocks chart,
  **On Air** (63 effects now). UI: time-zone suggestions from `/timezones.json`, a `requiresReboot` spec flag (Hostname)
  with a restart notice, and a delete button on user-made effect copies. Fixed the Open Weather key spec, which was a
  copy, so `writeOnly`/`hasValidation` never reached the UI (a bogus key is now rejected in 0.1 s).
- **Firmware uploads pause the device** (flashed 10:06, build `Dec 06 2026 10:03:12`): effects and audio stop, the
  panel shows "UPDATING nn%" with a bar, and the device pushes progress on `/ws/effects` (verified during a second
  upload: 96 progress messages, preview frames dropped to 0). The web UI shows a full-screen overlay (dims and blocks
  the page, large progress ring); on the board since 10:15 (build `Dec 06 2026 10:12:06`, also carries the
  `timezones.json` fix). Preview it under `npm start` with `?simulateUpdate` (or `=fail`).
- **Released** `v2026.12.06.2` (`d93eed2c`): everything above.
- **Upstream review** ([UPSTREAM_REVIEW.md](UPSTREAM_REVIEW.md)): Dave's 187 commits since the split. One new
  Mesmerizer effect (On Air); bug fixes to port: frame-socket input checks, HUB75 scroll over-read, Wave, Stocks graph.
  CI actions moved off Node 20 (`d4b13594`).
- **Dev server** no longer pins the board's IP at startup (it had pinned .24 and broke when DHCP moved the board).
  A stale Vite from the old `~/Documents` checkout was holding port 9000 (serving 404s); it was stopped.

**2026-12-05 (evening):**
- **Dead per-board code removed** (`3ef2152c`): ws281xgfx, the M5 microphone backend, TTGO/ELECROW/HEXAGON/
  HELMET/LANTERN branches, USE_ALL_NETWORKING (614 lines). Proven with `macro_snapshot.py` + an `nm` diff: every
  firmware symbol is unchanged except a FastLED RMT global that ws281xgfx dragged in. Also dropped uzlib's Windows
  binary, prebuilt `.a` and x86 asm (`028a4f13`). The PlatformIO setup itself was reviewed and is already lean.
- **mDNS fixed** (`9350f0d2`, on the board): lookups 5.2 s → 0.18 s, HTTP by name 0.04 s (served over IPv6). The
  station gets a link-local IPv6 address via `WiFi.enableIpV6()`. A call in the STA_CONNECTED handler alone did
  **not** produce an address on the board (cause unknown); the address appeared once the network loop's logged
  backstop was added too, so keep both.
- **PSRAM errata flag dropped** (`ae7dabce`, on the board): fps unchanged, CPU 2–9 points lower, 22 KB smaller.
- **Releases:** `make publish` now picks `vYYYY.MM.DD`, then `.2`, `.3`, … for later releases the same day.
**2026-12-05:**
- **README gallery** (`dc79fe36`): 16 LED clips recorded from `/ws/frames` (`assets/gallery/`, refresh with
  `tools/gallery/`), an animated effect-card strip and fresh light/dark screenshots of build 16227d3c.
- **Splash 20 s** (`16227d3c`): flashed over Wi-Fi 2026-12-05 ~13:57 (build `Dec 05 2026 13:54:24`); settings
  identical to the backup taken just before. Seeing the new splash needs a power cycle or reboot (owner check).
- **Cleanup (afternoon):** the repo moved to `~/Github/NightDriverStrip`. Cleared the stale local PlatformIO state (an
  8.9 GB `.pio/build_cache` left over from before the cache moved to `~/.cache/nightdriverstrip-pio`, plus the
  extension-generated `.vscode/`) and removed the unused pioarduino platform/toolchains from `~/.platformio`
  (5.3 GB → 1.1 GB; only `espressif32@6.13.0` is left). Removed the dead `site/.babelrc`. README now has a full
  "Build, deploy and run locally" section; links in every Markdown file were checked.
- **Management simplified:** `make doctor` checks everything in one pass. The VS Code PlatformIO extension was
  uninstalled; PlatformIO is now only the Homebrew `pio` command line tool behind `make`.
- **Independent project:** the `upstream` remote was removed, and the docs no longer call this a fork. Renamed:
  `docs/FORK_PLAN.md` → `docs/PLAN.md`, `docs/UPSTREAM_README.md` → `docs/archive/ORIGINAL_README.md`. On GitHub the repository
  left the fork network on 2026-12-05 (`fork: false`).
- **Releases:** GitHub builds them now. `make publish` → <https://github.com/todddube/NightDriverStrip/releases>. The
  first is `v2026.12.05` (`a12c7521`); `make fetch-release` downloaded it and its checksums verified. `make ota-release`
  was **verified on the board** (2026-12-05 09:25): the release build came back on Wi-Fi using the stored credentials,
  and its settings matched the snapshot taken before. The board now runs release `v2026.12.05`.
- **CI on push:** working (`a12c7521` started CI by itself).
- **Web UI redesign** (`57c50811`): animated LED-panel motifs on effect cards, and a System section (CPU ring gauges
  per core, RAM cells, frame rate with an LED heartbeat). It was **flashed on 2026-12-05 09:50** (`27d75d3c`, build
  `Dec 05 2026 09:48:33`); the board's own page serves it. Settings were unchanged against the pre-flash snapshot.
- **Splashes:** the web UI splash links `github.com/todddube/NightDriverStrip` and thanks Dave Plummer. The LED panel's
  power-on splash (`SplashLogoEffect`, `include/effects/strip/misceffects.h`) scrolls the same ("github.com/todddube/
  NightDriverStrip - Thank you, Dave Plummer!") under the logo, with the build date. Its end was confirmed from
  captured boot frames.
- **Repo organized as Todd's own** (`99df43cf`…`e5a20dfa`):
  - `extras/` (stand + frame senders), `tools/build/` (PlatformIO scripts), `docs/archive/` (Dave's original README
    and contributing guide, the old UI review).
  - Removed unused assets, five dead strip-effect headers (proven: all 14,416 firmware symbols unchanged) and `lib/`.
  - The README was rewritten with a "Thank you, Dave" section; there is a new `docs/CODE_STYLE.md`, and fresh screenshots.
- **Effects:** the owner re-enabled Bananaman, Subs and Twister (2026-12-05), so all 62 are enabled.
- **Next (Claude):** stable effect IDs + effect metadata (U5), then the remaining perf items (log level, matrix calc CPU %).
  **Owner:** visual checks on the board.

**Update 2026-12-04 16:55:** the Phase 0–3 firmware (`e7282756`) is now **flashed and running** on the board. The
automated checks passed (step 4); the visual and interactive checks are left to the owner.

| Phase | State |
|---|---|
| 0 · Safety | Done. Pinned deps; fixed the stoi reboot, fader blackout, preview socket leak, interval clear; reset confirmations |
| 1 · Cut & slim | Done. Split from the original project at tag `upstream-cut-2026-12`; `platformio.ini` has only `mesmerizer` + `mesmerizer_usb`; Makefile; clangd; lean CI; docs in `docs/` |
| 2 · Firmware hardening | **Coded + reviewed, NOT run on hardware**: effect-list lock, merged + atomic persistence (`"fi"` factory IDs), 400/404 API, network-effect mutexes, NetworkReader lifetime, ring buffer / packets / palette / reset fixes |
| 3 · Restructure | Web UI items done and browser-verified. Display subsystem and other projects' effect lists removed. Firmware metadata/IDs and the board profile are **held until the Phase 2 board test** |
| Backup | **Complete** for 2026-12-04: git tag `backup/pre-2026-12-04` → `629091d3`, bundle, settings JSON, rebuilt firmware, and a **verified bit-exact 8 MB USB flash dump** (see BACKUP.md) |

**The board** (`mesmerizer.local`, currently 192.168.4.24) still runs the **pre-session firmware** (built Nov 01 2026
11:07:32, from `629091d3`). Nothing from today has been flashed.

## Next steps, in order

1. ~~USB flash dump~~ **done** 2026-12-04 15:36 (`backups/2026-12-04/flash/`). For the next one: the board is on the
   FTDI's second port (`/dev/cu.usbserial-…01`) and needs `BAUD=230400`.
2. ~~Settings snapshot~~ **done**: `backups/2026-12-04/device/device-backup-20261204-164959.json`.
3. ~~Flash~~ **done** 2026-12-04 16:52: `make ota` of `e7282756`. The board runs build `Dec 04 2026 16:50:03`.
4. **Board test.** Verified by Claude right after flashing:
   - **Migration:** `make restore-device FILE=<step 2 file>` reports "nothing to restore", so the effect order, enabled
     flags and every effect's settings survived the first-boot `effects.cfg` migration.
   - **API:** `effectIndex=999` → 404, `effectIndex=abc` → 400 with a message.
   - **Bad input:** POST `brightness=abc` is ignored (brightness stayed 255, no reboot). It used to reboot the board.
   - **Health:** 30 LED fps, 98 KB heap free, CPU 24/45%.
   - **UI from the device:** 62 cards, 0 console errors; the banner says "firmware up to date … (e7282756)".
   **Still for the owner (needs eyes on the panel or deliberate actions):**
   - Effects fade (~2 s) instead of the ~4 s blackout.
   - Next/prev, enable/disable, drag-reorder and the settings dialog.
   - Weather/Stocks/Subs draw.
   - "Reboot Device" restarts cleanly and resumes on the same effect.
   - If anything is off: `make monitor` for logs, `make restore-device … APPLY=1` for settings, `make flash-restore` for
     a full rollback.
5. **Phase 3, resumed 2026-12-05.** Done: stable effect ids (U5, `a80b6d44`), per-client WebSockets (U10, `9807e330`),
   dead per-board branches, PSRAM flag, mDNS, board profile header (`include/board/mesmerizer.h`, proven unchanged).
   All of them are on the board and tested (2026-12-06, see above).
   PLAN.md §7 now marks every finished review item.
   Measured, nothing to fix: a save of `effects.cfg` doesn't hitch the frame stream (frame gaps on `/ws/frames` around
   a no-op save look like control runs; Wi-Fi jitter, up to 1.4 s, is far bigger). Serialization holds the effects
   lock only while building the JSON in memory; the flash write runs after it is released.
   Left:
   - Phase 4: a native unit-test env for the persistence merge and the ring buffer.
   - Refresh stays 60 Hz (owner, 2026-12-06). Effect categories live in the UI's per-effect list (owner, 2026-12-06).
6. **Owner decisions still open** (OWNER_TODO.md): keep or drop the IR remote, incoming-frames socket, ColorData server,
   telnet console, Improv, and the network effects.

## Things to know before touching anything

- **CI runs on every non-docs push** (since 2026-12-05). To run it by hand:
  `gh workflow run CI.yml -R todddube/NightDriverStrip`. Always pass `-R`, because gh can default to the old parent repo.
- **mDNS is fast since 2026-12-05** (the board has a link-local IPv6 address and answers AAAA; lookups 5.2 s → 0.18 s).
  Firmware older than that stalls ~5 s on macOS, which is why some tooling still resolves the name to IPv4 (`curl -4`,
  `socket.gethostbyname`). The Vite dev server no longer pins an IP at startup (2026-12-06): a pinned address went
  stale when DHCP moved the board, and the name is fast now.
- **The repo lives at `~/Github/NightDriverStrip`** (moved out of iCloud-synced `~/Documents` on 2026-12-05), so the
  `" 2"` duplicate files should stop; `.gitignore` still covers them.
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
  asked for this). There is no `upstream` remote anymore; this is an independent project.
