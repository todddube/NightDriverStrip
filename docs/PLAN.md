# Plan — Deep Review & Reorganization (2026-12-04)

> Written when this was still a GitHub fork of Dave Plummer's NightDriverStrip; "fork" and "upstream" below refer to
> that period. It is now an independent project: the `upstream` remote was removed on 2026-12-05, and tag
> `upstream-cut-2026-12` marks the last shared commit. Current state and next steps: [STATUS.md](STATUS.md).

Whole-repo review at `main` (`629091d3`). It covers the firmware, the web UI, build/config, tooling, CI, and the relationship with upstream.
It complements `REVIEW.md`, which tracks the earlier UI and web-surface passes.

Every finding below cites `file:line`. The **headline items were re-checked in source**, marked ✔.
Nothing was built, flashed, or tested on the board for this review.

Severity: **P0** bug or risk · **P1** high value · **P2** quality · **P3** nice to have.
Effort: **S** < 1h · **M** half a day · **L** a day or more.

---

## 1. Executive summary

The codebase is in better shape than a typical upstream fork: the UI has had six cleanup passes, and the firmware has a sane task model.
The real problems sit in four places:

1. **Environment.** The repo lives in iCloud-synced `~/Documents`.
   - `.pio` is 11 GB. It contains 341 Finder-style `" 2"` duplicates, and `node_modules` contains about 8.8k more. ✔
   - This is the likely source of the "Finder copy artifacts" you have been cleaning up by hand (REVIEW #1).
   - The build only works because a cached FastLED 3.10.3 happens to be present. `platformio.ini:53` floats `^3.10.1`, and 3.10.4+ breaks the build (upstream pinned it). ✔ A fresh clone or a clean `.pio` would fail.
2. **Firmware concurrency and persistence.**
   - `EffectManager` has no lock, but it is changed from web, IR, and JSON-writer tasks while the draw task is iterating it. ✔
   - Saved effect config is gated on a hash of *all* effect IDs. Adding or removing any effect, even appended at the end, silently wipes the order, enabled flags, and per-effect settings. ✔ The "append at the end" rule in CLAUDE.md does not protect against this.
3. **Scale baggage.**
   - There are 50 build envs, 3 platform versions, web-installer/release CI, and about 11k lines of firmware that never compile for the Mesmerizer.
   - CI has never actually run in the fork; only Dependabot has. ✔
4. **A few real UI bugs.**
   - The preview WebSocket leaks if it is closed while still connecting. ✔
   - Clearing the interval box sets the interval to 0, which pins the current effect. ✔
   - The device-side version banner always reports a mismatch, because of the extra-script order. ✔

**Recommendation: cut loose from upstream deliberately.**
1. Cherry-pick the few upstream fixes that matter to the Mesmerizer.
2. Tag the cut point.
3. Slim the repo to a Mesmerizer-first project with a task runner, a lean CI, and a board-profile header.
4. Then fix firmware concurrency and persistence, which unblocks name-based effect identity across firmware and UI.

---

## 2. Decisions

**Recorded 2026-12-04:** D1 cut loose (yes) · D2 Mesmerizer only for now, structured so more boards can be added · D3 not now · D4 move the repo (pending, see below) · D5 CLI + clangd.


| # | Decision | Recommendation | Why |
|---|---|---|---|
| D1 | Stay mergeable with upstream, or cut loose? | **Cut loose**, after cherry-picking the fixes listed in §5. Keep the `upstream` remote for picking individual commits by SHA | You are 23 ahead and 187 behind. The diff is 236 files, +26k/−19k. Upstream rewrote `site/` (−11.5k lines), which collides with your UI. Every sync would mean redoing the UI merge |
| D2 | Which hardware stays? | **`mesmerizer`, plus a `mesmerizer_usb` recovery env.** Add others only when you own the hardware | Your fork commits never touch `demo` or `umbrella`. CLAUDE.md mentions them, but they are upstream envs |
| D3 | Migrate to pioarduino (Arduino core 3.x) and the HUB75-DMA driver, as upstream did? | **Not now.** Pin today's stack. Revisit as a planned project once the code is slim | It is a large port (SmartMatrix → ESP32-HUB75-MatrixPanel-DMA, core 2 → 3). Do it on purpose, not as a side effect of a merge |
| D4 | Move the repo out of `~/Documents`? | **Yes.** Done 2026-12-05: moved to `~/Github/NightDriverStrip` | Removes duplicate-file corruption and stops 12+ GB of iCloud upload churn |
| D5 | VS Code PlatformIO extension? | **Not needed.** Use the `pio` CLI with a `justfile`, and the **clangd** extension fed by `compile_commands.json` | See §6 |

---

## 3. Phased plan

### Phase 0: Safety (≈1–2 h, do first)

**Status 2026-12-04:** items 1, 3, 4 and 5 are done. `pio run -e mesmerizer` succeeds (flash 63.1%, RAM 19.7%); `npm run lint` shows 0 errors, `npm test` passes. Not yet flashed to the board. Item 2 (repo move) is the owner's to do.
- Item 1: platform `6.13.0` plus every library pinned to the version that was building. SmartMatrix and GifDecoder are pinned to their current HEAD SHAs (unchanged since 2023).
- Item 3: invalid integers are now ignored and logged, instead of throwing.
- Item 4: an empty interval cancels, and an unchanged value sends nothing. Typing `0` still holds the effect on purpose.
- Item 5: the fader now ramps. **Visible change:** you'll now see a real 2 s fade at each effect change, where before the panel went black for about 4 s.

1. **Pin FastLED** to `@ 3.10.3` (`platformio.ini:53`). Also pin `platform` and the `^` libraries exactly, and pin the SmartMatrix and GifDecoder git deps to a SHA. **P0 S**
2. **Move the repo out of iCloud**, then `rm -rf .pio site/node_modules`, then rebuild. **P0 S**
3. **Stop the reboot-by-input crash.** `std::stoi` in `webserver.cpp:92` throws on input like `brightness=abc`, which ends in `std::terminate` and a reboot. Replace it with `strtol` plus validation. **P0 S**
4. **Fix the UI bugs:**
   - Preview socket: always `close()` on cleanup, and reconnect with a delay (`previewDialog.jsx:15-17`).
   - Interval: validate the value, and don't save when it is empty or unchanged (`EffectToolbar.jsx:29`, `useEffectActions.js:30`).
   - Add a confirmation step to the two "Reset …" menu items (`home.jsx:194-201`).
   **P0/P1 S**
5. **Fix the effect fader.** `255 * (e / msFadeTime)` uses integer division, so the value is 0 for the first and last 2 s of every effect (`effectmanager.cpp:1024,1028`). Check on the board whether this causes a visible blackout. **P1 S**

### Phase 1: Cut and slim (≈1 day)

**Status 2026-12-04: done**, with these deviations from the original plan below:
- **Cherry-picks:** applied `e33f7ddb` (ledbuffer crash) and `da346e22` (socket/NTP race), tagged `upstream-cut-2026-12`.
  - Skipped `6d0fb0a2`: it needs upstream's `itaskservice` refactor.
  - Deferred `966c1e8a`, `6d9f9ac2` and `5864c840` to Phase 2 #2. They sit on upstream refactors (`AudioService`, `make_unique_internal`, the split persistence file). `6d9f9ac2` mostly repairs a regression from `966c1e8a` that the fork never had, and the fork's IR remote already installs without the IRAM flag. Phase 2 #2 will reuse their ideas: serialize into an internal-RAM text buffer before the flash write, and a timed SmartMatrix swap wait.
- **`platformio.ini`:** 1421 → about 160 lines. The effective `mesmerizer` config was verified identical with `pio project config`. Envs are `mesmerizer` and `mesmerizer_usb`; per-device settings go in a git-ignored `*.local.ini` (`devices.example.ini`). The build cache moved to `~/.cache/nightdriverstrip-pio`.
- **`build_timestamp.h`:** stays in `include/`, because `vite.config.mjs` reads it, but it is now generated and git-ignored. It is written only by `build_timestamp.py`, which runs first. The UI bundle and firmware now carry the same build time (verified).
- **`bake_site.py`:** the "skip if unchanged" idea was **dropped**. The bundle embeds the firmware build time, so skipping would bring back the mismatch, and the Vite build takes about 2 s. It skips only for `compiledb`/`clean`.
- **Deletions:** everything in item 5 except `3DModel/` (the Mesmerizer stand: your hardware) and `samples/` (frame senders for the incoming-socket server, which is still compiled in; decide in Phase 2 #6). Also deleted `show_envs.py`, `check_syntax.py`, `audit_*.py`, the Postman collection, `config/feature_flags.json`, `config/ci_exclude.json` and `data/`.
- **Docs:** reference docs moved to `docs/`. Dave's original README moved intact to `docs/ORIGINAL_README.md`, and the top-level README is now fork-only.
- **Device address:** the board's DHCP IP moved (.36 → .24), so everything now uses `mesmerizer.local`.
  - macOS waits about 5 s for an IPv6 (AAAA) answer the ESP32 never sends. The Vite dev server resolved the name to IPv4 once at startup (dropped 2026-12-06 once the firmware fix was on the board: the pinned IP went stale on a DHCP move), and the Makefile uses `curl -4`. espota is IPv4-only and unaffected.
  - The firmware-side fix is Phase 2 #5.
- **Tooling:** a `Makefile` instead of `just` (make is already installed, just isn't), plus a `.clangd` file tested with Xcode's clangd: it resolves the full xtensa build.

1. Cherry-pick the upstream fixes in §5, then run `git tag upstream-cut-2026-12`.
2. Replace `platformio.ini` with the slim skeleton in §4, and put per-device ports and OTA auth in a git-ignored `devices.local.ini`.
3. **`build_timestamp.h`:**
   - Untrack it and generate it into `$BUILD_DIR`.
   - Remove the duplicate write in `bake_site.py`.
   - Run `build_timestamp.py` *before* `bake_site.py`. That ordering fixes the "always mismatch" banner, and the tree stops being permanently dirty, which also fixes `__GIT_DIRTY__`.
4. **`bake_site.py`:** skip the npm build when `dist` is newer than its sources (today every `pio run`, including `-t compiledb`, rebuilds the UI). Use `env.Exit(1)` and `$PROJECT_DIR`.
5. **Delete what you don't use:**
   - Web installer: `WebInstaller/`, `tools/installer_*`, `bake_installer.py`, `config/installer_index.html`, `config/manifest_*`, `config/web_projects.json`.
   - Workflows: `release.yml`, `web_installer.yml`.
   - Tools: `buddybuild.sh`, `build_all.py`, `flash*.sh`/`flash.cmd`, `-defines-.cpp`, `show_features.py`, `install_intelhex.py` (install intelhex into the PIO penv once instead).
   - Other: `samples/`, `3DModel/` (6.2 MB), `boards/`, the unused partition CSVs, the GitHub issue/PR templates.
6. **Lean CI:**
   - Job `site`: lint, test, build.
   - Job `firmware`: `pio run -e mesmerizer`, with `~/.platformio` cached, keyed on the `platformio.ini` hash.
   - Ignore `**.md` changes.
   - Then confirm in the Actions tab that it actually runs.
7. **Docs:**
   - Move `REST_API.md`, `CODEBASE_INTRO.md`, `REVIEW.md` and this file into `docs/`.
   - Fix the append-only note in CLAUDE.md (see §1).
   - Once cut loose, trim the upstream README text.

### Phase 2: Firmware hardening (≈2–3 days)

**Status 2026-12-04: items 1–5 coded, built and pushed; not yet run on the board.** Items 6–7 wait for the board and the
owner's answers ([OWNER_TODO.md](OWNER_TODO.md)). Deviations from the original plan:
- **#1:** a recursive mutex in `EffectManager` instead of a command queue (`7c0d31dd`).
  - With a queue, HTTP calls would return before the change applied, and the UI's follow-up `/effects` fetch would race it.
  - The draw loop holds the lock per frame (not during the inter-frame delay), so other tasks wait at most one frame.
  - Deadlock review: listeners run under the lock, but AsyncTCP 3.x queues events without blocking,
    `JSONWriter::FlagWriter` is lock-free, and nothing takes `g_buffer_mutex` before the effects lock.
- **#2:** keyed by **factory ID** (type + constructor args, already computed by `effectfactories.h`), not by name, because
  names are user-editable (`a81dfae4`).
  - Saved as `"fi"`. Legacy entries are matched by type, and by name when two entries share a type (Picasso3in1).
  - `current.cfg` stores the index and the name. Writes are atomic (`.tmp` + rename) with recovery on read.
  - Stayed on SPIFFS (LittleFS would mean a partition/data migration; not worth it yet).
  - Also fixed: `DeviceConfig`'s save was inside `assert()`, so a failed save rebooted the device.
- **#3:** `RequireEffectIndex()`: 400 for a missing or malformed index, 404 when there's no such effect. Copy failures
  return 400/500. The UI now shows the device's error message (`178992b9`).
- **#4:** per-effect `_dataMutex`. Subscribers also stops parsing after a failed GET, and refetches when its GUID
  changes (`e8dea698`).
- **#5:** ring buffer wrap, short packets, palette bounds, `/reset` on its own task with `ESP.restart()`, the
  `CalcDelayUntilNextFrame` return (`05ded0be`).
  - ✔ **mDNS AAAA stall, fixed 2026-12-05:** the station now gets a link-local IPv6 address on every connect
    (`network.cpp`), so the responder answers AAAA. Measured on the board: lookup 5.2 s → 0.18 s, HTTP by name 0.04 s
    (served over IPv6). The IPv4-only workarounds in the tooling stay, for boards on older firmware.
  - **Not done:** flash wear from `current.cfg` on every rotation. It's a small file, SPIFFS wear-levels it, and changing
    it would change what "remember current effect" means.
  - **Not done:** the upstream render-hiccup-on-autosave fix. Serialization now holds the effects lock briefly; measure
    first.
- **Independent review** (a separate reviewer read the diff without the author's reasoning):
  - No P0s and no lock-order problems. All the merge scenarios checked out.
  - Fixed 2 P1s: listener registration racing the draw task, and the network reader using a deleted effect mid-fetch.
  - Fixed 4 P2s: short writes, `.bak` crash safety, two-pass legacy matching, and the temp-effect name in
    `current.cfg`. The CLI also no longer prints while holding the lock.
  - Left for measurement: save-time serialization under the effects lock.

1. **Single-threaded effect control (P0 M).**
   - Web, IR and CLI handlers post commands (`next`, `setCurrent(key)`, `move`, `enable`, …) to a FreeRTOS queue.
   - The draw task drains the queue between frames.
   - This removes the `_vEffects` races (`std::rotate`/`erase` during `Draw()`, and `Start()` running on the web task), with no lock in the hot path.
2. **Name-keyed persistence (P1 M).**
   - Store `{key, enabled, settings}` with a stable string key, and store the current effect by key.
   - On load, merge: keep the saved order, append new effects, drop unknown ones.
   - Remove the all-or-nothing hash gate (`effectmanager.cpp:166-173`, `effects.cpp:584`).
   - Write atomically: write `*.tmp`, then `rename` (today it is `SPIFFS.remove` followed by a write, `jsonserializer.cpp:213`).
   - Consider moving to LittleFS.
3. **Honest HTTP status codes (P1 S).** Enable, disable, move and set-current return 200 even when they fail (`webserver.cpp:386-411`, `:610-617`). Return 400/404 instead, so the UI's `ApiError` handling actually triggers.
4. **Thread-safe network effects (P1 S).** Weather, Stocks and Subscribers write `String` members from the network task while `Draw()` reads them. Use a snapshot struct under a mutex instead (`PatternWeather.h:394,647`, `PatternStocks.h:243`).
5. **Smaller fixes (P2 S):**
   - Ring-buffer wrap bug (`ledbuffer.cpp:186-197`).
   - Short-packet underflow (`network.cpp:612-618`).
   - Palette bound check (`jsonserializer.cpp:139`).
   - `delay(3000)` in an async handler (`webserver.cpp:779`).
   - ✔ mDNS: `.local` lookups are fast for every client (IPv6 link-local enabled, 2026-12-05; was a 5 s stall on macOS).
   - Missing return in `CalcDelayUntilNextFrame` (`drawing.cpp`).
   - Flash wear: `current.cfg` is written on every rotation and on every boot.
6. **Turn off the servers you don't use (P2 S).**
   - Candidates: the incoming-frame socket server with uzlib (`INCOMING_WIFI_ENABLED`), the ColorData TCP server on :12000, telnet (unauthenticated `cat`/`reboot`/`clearsettings`, `debug_cli.cpp:559`), and Improv.
   - That frees two tasks and some RAM.
   - Keep IR (`remotecontrol.cpp`) only if you use the remote.
7. **Performance pass (P2 S, measure each change with the FPS/CPU status line):**
   - ✔ Dropped `-mfix-esp32-psram-cache-issue` (2026-12-05; rev 1.0 errata, the board is D0WD-V3). `tools/bench.py`,
     same 9 effects before/after: fps unchanged, core-1 CPU 2–9 points lower on 8 of 9 (e.g. MetaBalls 72.6 → 63.5 %,
     Spectrum 30.8 → 21.9 %), core 0 lower too; firmware 22 KB smaller. Results in `backups/bench/` (git-ignored).
   - ~~Make the log level compile-time, and remove the per-line `Serial.flush()`~~ Measured 2026-12-05: not worth it (F11).
   - ✔ Save stall: measured 2026-12-05, none visible in the frame stream (see STATUS.md).
   - ✘ Lower the SmartMatrix calc CPU% from 95 to about 80 (`hub75gfx.cpp:214`). **Won't do:** the owner keeps 60 Hz (2026-12-06). the board's
     status line shows the panel refreshing at 60 Hz, not the requested `MATRIX_REFRESH_RATE` 180, because SmartMatrix
     lowers the rate to fit the calc budget. Less calc CPU means a lower refresh (more visible flicker, worse on camera).
   - Add ETag/304 handling for the embedded UI (`webserver.cpp` `ServeEmbeddedFile`).

### Phase 3: Restructure for the fork (≈2–4 days, after Phase 2)

**Status 2026-12-04: web UI items done, dead-code removal started.** Every UI change was checked in a headless browser
against the board, with device writes intercepted.
- **UI, done:**
  - Countdown freeze fixed (`remainingUntil` absolute time; re-fetch on WebSocket change messages).
  - Time formatting fixed, with tests.
  - Polling pauses in hidden tabs (`usePageVisible`).
  - WebSocket reconnects with backoff and falls back to polling.
  - Live preview draws once per frame into reused buffers.
  - The dev Build/Upload panel is tree-shaken out of production (bundle 37.8 → 36.5 KB gz).
  - Notification state no longer mutated in place.
  - Validated settings go through `/settings/validated`.
  - Arrays are JSON-encoded (`util/form.js`, with tests).
  - The dev endpoints require an `X-NightDriver-Dev` header (CSRF).
  - A shared `Modal` (dialog roles, Escape, focus) for all four dialogs; no "Apply & Reboot" in effect settings.
  - Phone layout: the drawer overlays the page with a backdrop; the Deploy card header wraps; the card gear is
    finger-sized on touch screens.
  - `ConfigDialog` keeps specs as data.
  - `npm run lint` is at 0 warnings, and `exhaustive-deps` is now an error. 11 unit tests.
- **Dead code, done:**
  - The display subsystem (AMOLED, OLED/TFT/LCD/M5 screens): about 4.6k lines; all five files compiled to 0 bytes.
  - The 21 other projects' effect lists in `effects.cpp` (280 lines). Its object code is identical apart from one
    `assert` line number.
- **Method for further pruning:** `macro_snapshot.py` (`tools/macro_snapshot.py`; run `make ide` first) diffs every
  translation unit's `-E -dM` macro set and its disassembly before and after an edit, so dead-branch removal can be
  shown to change nothing.
- **Held until the Phase 2 board test:**
  - Firmware effect metadata and stable IDs (and with them the UI's switch from index to ID keys, U5).
  - The board-profile header and the remaining per-board branches in `main.cpp`/`globals.h` (M5, TTGO, HEXAGON,
    WS281x). These are small, scattered savings; not worth stacking on untested firmware.
1. **Board profile header.** *(✔ 2026-12-05: `include/board/mesmerizer.h` holds the board's settings, force-included by
   `platformio.ini`; every firmware symbol and every macro unchanged apart from the build time. Macros, not `constexpr`:
   the code tests them in `#if`. The dead-code part below is done too, see F17.)*
   - Put pins, matrix size, task cores and priorities, refresh rate and feature switches in `include/board/mesmerizer.h` as `constexpr`.
   - Today these are spread across about 582 `#if` lines (117 of them in `globals.h`).
   - Then delete the code that never compiles for you: `src/amoled` and `include/amoled` (~3k lines), `screen*` (~1.3k), `ws281xgfx`, the HEXAGON/M5/TFT branches in `main.cpp:474-513`, and the strip effects you don't use (about 4k of the 6k lines in `include/effects/strip/`).
2. **Effect metadata from the firmware.** *(Stable identity done 2026-12-05: `/effects` returns `id` and `fi`, every
   effect endpoint accepts `effectId`, and the UI keys cards and the settings dialog on it. Deferred: `category`,
   `audioReactive`, `needsWifi`. Categories: the owner chose to keep them in the UI (2026-12-06), as a per-effect list in
   `site/src/util/categories.js` with keywords as the fallback, so `category` won't come from the firmware.)*
   - Register each effect with `key`, `category`, `audioReactive` and `needsWifi`, and return them from `GET /effects`.
   - That replaces the guessing in `site/src/util/categories.js`, and gives the UI a stable identity to key on instead of indices.
3. **Settings schema endpoint.** *(Done in substance by 2026-12-05: `/settings/specs` and `/settings/effect/specs` drive one
   generic form in `ConfigDialog`, `hasValidation` fields go through `/settings/validated`, arrays are JSON-encoded.)*
   - `SettingSpec` already exists. Expose `/settings/schema` and drive one generic settings form from it.
   - Route `hasValidation` fields to `/settings/validated`; the UI never uses it today (`configDialog.jsx:255`).
   - JSON-encode arrays (`api/device.js:19`).
4. **UI restructure:** *(2026-12-05: done in substance. The countdown, reconnect/polling fallback, modals, phone layout and
   bundle items are in; the single effects reducer was skipped: `effectsContext.jsx` already covers its behaviour, and
   folding it into a reducer now would be churn. Hash routes and `@ts-check` remain optional.)*
   - One tested effects reducer, fed by both REST and WebSocket messages, that stores `remainingUntil` as an absolute timestamp. This fixes the countdown freeze, where the WS `currentEffectIndex` message has no remaining time.
   - Hash routes `#/effects`, `#/stats`, `#/device` in place of the panel toggles.
   - Responsive breakpoints; there are none today.
   - Modals: `role="dialog"`, Esc to close, focus trap. Add a toast region.
   - `// @ts-check` plus JSDoc typedefs for the device API.
   - Tests: Vitest with happy-dom for the contexts and hooks.
5. **Bundle.**
   - The UI is actually 152 KB raw / 44 KB gzipped; REVIEW.md's 104/33 KB is stale.
   - Gate the DevBanner pipeline with `import.meta.env.DEV`, which tree-shakes it out. Today the `/__dev/upload` code ships to the device.
   - Consider dropping `preact/compat` and `react-colorful`.

### Phase 4: Optional, later
- The pioarduino / core 3.x / HUB75-DMA migration (D3), done as a planned branch.
- A native unit-test env (`[env:native]`) for the persistence merge logic and the ring buffer.
- A WebSocket fallback: after N failures, set `error` and poll instead of reconnecting silently forever (`effectsContext.jsx:91-95`). On the firmware side, send per client instead of `availableForWriteAll()` (`websocketserver.h:88`), so one slow tab no longer starves every other tab.

---

## 4. Target configuration

### Slim `platformio.ini` (sketch)

```ini
[platformio]
default_envs    = mesmerizer
build_cache_dir = ~/.cache/nds-build          ; was .pio/build_cache (8.8 GB, inside the repo)
extra_configs   = devices.local.ini           ; git-ignored: upload_port, --auth per board

[common]
platform   = platformio/espressif32 @ 6.13.0
framework  = arduino
build_type = release
build_unflags = -std=gnu++11
build_flags   = -std=gnu++2a -O2 -ffunction-sections -fdata-sections
build_src_flags = -g3 -Wformat=2
lib_deps =
    fastled/FastLED @ 3.10.3                  ; 3.10.4+ breaks the build
    esp32async/ESPAsyncWebServer @ 3.10.3
    bblanchon/ArduinoJson @ 7.4.3
    kosme/arduinoFFT @ 2.0.4
    adafruit/Adafruit GFX Library @ 1.12.1
monitor_speed   = 115200
monitor_filters = esp32_exception_decoder
extra_scripts =
    pre:tools/build_timestamp.py              ; must run before bake_site
    pre:tools/bake_site.py
    post:tools/merge_image.py

[env:mesmerizer]
extends = common
board   = esp-wrover-kit
board_build.partitions  = config/partitions_custom_8M.csv
board_upload.flash_size = 8MB
build_flags = ${common.build_flags}
    -DMESMERIZER=1 -DUSE_HUB75=1 -DEFFECTS_FULLMATRIX=1
    -DMATRIX_WIDTH=64 -DMATRIX_HEIGHT=32 -DENABLE_WIFI=1 -DENABLE_AUDIO=1
    -DUSE_PSRAM=1 -DBOARD_HAS_PSRAM=1
lib_deps = ${common.lib_deps}
    https://github.com/PlummersSoftwareLLC/SmartMatrix.git#<sha>
    https://github.com/PlummersSoftwareLLC/GifDecoder.git#<sha>
    ; …remaining Mesmerizer deps, pinned
upload_protocol = espota
upload_port     = mesmerizer.local

[env:mesmerizer_usb]                           ; recovery / first flash
extends = env:mesmerizer
upload_protocol = esptool
upload_port =
upload_speed = 921600
```

`devices.local.ini` (git-ignored) holds one small env per physical board:

```ini
[env:mesm_office]
extends = env:mesmerizer
upload_port  = 192.168.4.36
upload_flags = --auth=…
```

### Proposed repo layout

```
NightDriverStrip/
├── platformio.ini            ← slim; devices.local.ini beside it (ignored)
├── justfile                  ← every admin task (§6)
├── src/  include/            ← firmware (keep PIO defaults)
│   └── include/board/mesmerizer.h   ← new board profile
├── site/                     ← web UI
├── tools/                    ← bake_site, build_timestamp, merge_image, nightdriver_client
├── config/                   ← one partition CSV, timezones.json
├── assets/                   ← embedded images/GIFs
├── docs/                     ← REST_API, CODEBASE_INTRO, REVIEW, PLAN
└── .github/workflows/ci.yml  ← site + firmware(mesmerizer) only
```

I'd keep `src/` and `include/` at the root. Moving them under `firmware/` is possible (`src_dir`/`include_dir`), but it churns every path for little gain.

---

## 5. Upstream cherry-picks, before cutting loose

| Commit | What | Relevance |
|---|---|---|
| `a837953e` | Pin FastLED 3.10.3 | Build breaks without it (or do it by hand) |
| `6d9f9ac2`, `966c1e8a` | Saving `effects.cfg` on the Mesmerizer runs out of internal RAM | **Directly your board** |
| `e33f7ddb` | ledbuffer crash (#842) | Crash fix |
| `da346e22` | Network socket race, NTP init | Robustness |
| `6d0fb0a2` + series | Concurrency and memory safety | Review it; may overlap Phase 2 #1 |
| `5864c840` | Render hiccup on autosave | Visible glitch |
| `1a34137b` | `-g3` → `build_src_flags`, drop the forced `string.h` include | Faster builds |
| `9ada07ae` | CI cache and retry | Template for the lean CI |

Expect conflicts: upstream applied some of these after splitting files. Skip `5583f6e6` (OTA rollback cancel) unless you do D3.

---

## 6. Administering it: CLI-first workflow

**You don't need the VS Code PlatformIO extension.** The Homebrew `pio` CLI already builds, uploads and monitors. The extension's main draw is IntelliSense, and that is slow and gives the false errors CLAUDE.md warns about.

Setup (done in Phase 1):
1. `make ide` runs `pio run -e mesmerizer -t compiledb`, which writes `compile_commands.json` (git-ignored) and skips the UI build.
2. Install the **clangd** VS Code extension (`llvm-vs-code-extensions.vscode-clangd`) and disable C/C++ IntelliSense, or uninstall `cpptools` and the PlatformIO IDE extension.
3. In VS Code settings, set `"clangd.arguments": ["--query-driver=**/xtensa-esp32-elf-*"]`.
4. The committed `.clangd` strips the xtensa-only flags. With it, `clangd --check=src/webserver.cpp` parses the whole file with the real ESP32 headers.

As built, this is a `Makefile` (run `make` to list tasks), not a `justfile`. The original proposal:

| Task | Does |
|---|---|
| `just build` | `pio run -e mesmerizer` |
| `just ota` | build and upload over OTA |
| `just usb` | `pio run -e mesmerizer_usb -t upload` (recovery) |
| `just monitor` | serial monitor with exception decoder |
| `just ui` | `cd site && npm start` (dev server against the board) |
| `just check` | `npm run lint && npm test && npm run build && pio run -e mesmerizer`; the pre-commit gate |
| `just ide` | `pio run -e mesmerizer -t compiledb` |
| `just size` | `pio run -e mesmerizer -t size` |
| `just deps-check` | `git diff --stat -- site/package*.json` (eslint drift guard) |
| `just release v1.2` | tag, build, copy `merged_image.bin` and `firmware.bin` to `releases/v1.2/` (ignored), outside `.pio` |
| `just recover` | `esptool.py erase_flash` + `write_flash 0x0 <last-good merged_image.bin>` |
| `just status` | `curl -s http://mesmerizer.local/statistics/static \| jq` |

**OTA vs. recovery:**
- OTA only works while the running image is healthy.
- If a build hangs before `network.cpp` brings up OTA, use `just usb` (hold BOOT if auto-reset fails).
- A full erase also wipes NVS and SPIFFS: Wi-Fi falls back to `secrets.h`, and effect settings reset.
- Keep the last known-good `merged_image.bin` somewhere safe.

**Device address:** prefer `mesmerizer.local` (mDNS) over the hard-coded `192.168.4.36`. Today the IP appears in `platformio.ini:888`, `README.md` and `espaddr.jsx`. Also, the DevBanner's `IS_DEVICE` check only matches `192.168.x.x`.

---

## 7. Full finding index

### Firmware
| # | Finding | Evidence | Sev | Eff |
|---|---|---|---|---|
| F1 | ✔ No lock on `EffectManager`; it is changed from web, IR and JSON tasks during `Draw()` | `effectmanager.cpp:871-1000`, `webserver.cpp:389-479` | P0 | M |
| F2 | ✔ `std::stoi` on POST params; bad input reboots the device | `webserver.cpp:92` | P0 | S |
| F3 | ✔ Fader integer division gives 0 for the first and last 2 s | `effectmanager.cpp:1024,1028` | P1 | S |
| F4 | ✔ Any change to the effect set wipes all saved effect config (hash gate) | `effects.cpp:584`, `effectmanager.cpp:166-173` | P1 | M |
| F5 | ✔ Non-atomic config writes (remove, then write) | `jsonserializer.cpp:213`, `effectmanager.cpp:505-512` | P1 | S |
| F6 | ✔ Network effects race on `String`s, and allocate per frame | `PatternWeather.h:394,647,662`, `PatternStocks.h:243` | P1 | S |
| F7 | ✔ Mutating endpoints return 200 on failure | `webserver.cpp:386-411,610-617` | P1 | S |
| F8 | ✔ Ring-buffer wrap bug drops incoming frames | `ledbuffer.cpp:186-197` | P2 | S |
| F9 | ✔ Short-packet underflow; unlocked buffer peek | `network.cpp:612-618`, `drawing.cpp:186` | P2 | S |
| F10 | ✔ Palette `fromJson` has no bounds check | `jsonserializer.cpp:139` | P2 | S |
| F11 | ✔ Logging blocks on `Serial.flush()` under a mutex, including on the draw task (2026-12-05: flush is outside the mutex now; at the default level the board logs one ~300-char status line every 5 s from the main loop, ~26 ms of flush off the draw path. Not worth a compile-time level) | `console.cpp:170`, `taskmgr.cpp:222` | P2 | S |
| F12 | ✔ `delay(3000)` inside an async_tcp callback | `webserver.cpp:779,798` | P2 | S |
| F13 | Unauthenticated telnet CLI (`cat` exposes API keys, `reboot`, `clearsettings`) | `debug_cli.cpp:559-561` | P2 | S |
| F14 | Flash wear: `current.cfg` written on every rotation and every boot (2026-12-05: won't fix. ~1,440 tiny writes a day at the default 60 s interval, wear-levelled across SPIFFS, and it is what lets a reboot resume on the same effect) | `effectmanager.cpp:497`, `main.cpp:609` | P3 | S |
| F15 | ✔ Missing return / UB in `CalcDelayUntilNextFrame` (dormant path) | `drawing.cpp:160-209` | P3 | S |
| F16 | Unchecked `leds[XY()]` (40 uses); safe at 64×32 by construction, fragile if the size changes | `gfxbase.h:266` | P3 | S |
| F17 | About 11k lines never compiled for the Mesmerizer; 582 `#if` lines (2026-12-05: mostly done: display subsystem, other projects' effect lists, ws281x/M5/TTGO/ELECROW/HEXAGON branches, all proven unchanged; FAN_SIZE and audio-serial remain, they are features) | §3 Phase 3 | P2 | M |

### Web UI
| # | Finding | Evidence | Sev | Eff |
|---|---|---|---|---|
| U1 | ✔ Preview WS leaks if closed while connecting; tight reconnect loop | `previewDialog.jsx:15-17` | P0 | S |
| U2 | ✔ Version banner always says mismatch (script order); `IS_DEVICE` only matches `192.168.*` | `platformio.ini:344-345`, `DevBanner.jsx:15,89` | P0 | S |
| U3 | ✔ Empty interval saves 0 (pins the effect); every blur writes flash | `EffectToolbar.jsx:29`, `useEffectActions.js:30` | P0 | S |
| U4 | ✔ Countdown can freeze; WS messages carry no remaining time | `countdown.jsx:11,18`, `effectsContext.jsx:70` | P1 | S |
| U5 | ✔ Index-based identity: another tab's reorder can retarget an open settings dialog (fixed 2026-12-05: `id` + `effectId`) | `designer.jsx:42`, `configDialog.jsx:246,255` | P1 | M |
| U6 | ✔ No confirmation on destructive resets | `home.jsx:194-201` | P1 | S |
| U7 | ✔ `hasValidation` and `/settings/validated` unused | `configDialog.jsx:255` | P1 | S |
| U8 | ✔ No responsive layout; gear button is hover-only (unusable on touch) | `styles.css:275-279` | P1 | M |
| U9 | ✔ WS never falls back to polling and never surfaces errors | `effectsContext.jsx:43-48,91-95` | P2 | S |
| U10 | ✔ One slow client makes every client miss WS updates (fixed 2026-12-05: effect events always sent; frames skip only for the full client) | `websocketserver.h:88-106` | P2 | S |
| U11 | ✔ Hidden tabs keep polling stats | `stats.jsx:24-33` | P2 | S |
| U12 | ✔ Preview re-creates the rAF loop and allocates per tick | `previewDialog.jsx:28`, `canvasHook.jsx:24` | P2 | S |
| U13 | ✔ `ConfigDialog` stores JSX in state; two lint warnings are real bugs | `configDialog.jsx:59,70,239` | P2 | M |
| U14 | ✔ Modals: no `role="dialog"`, no Esc, no focus trap; errors are only a dot on the bell icon | grep, `notifications.jsx:12` | P2 | S |
| U15 | ✔ Bundle is 152/44 KB and ships the dev pipeline | `dist/index.js.gz` | P2 | S |
| U16 | ✔ Arrays form-encoded as `"1,2,3"`, but the firmware expects JSON (dormant) | `api/device.js:19`, `ledstripeffect.cpp:496` | P2 | S |
| U17 | Tests cover only `categories` (4 tests) (2026-12-05: 20 tests: categories, time, form, effectRef, storage) | `npm test` | P1 | M |
| U18 | ✔ `/__dev/*` accepts a cross-site POST while `npm start` runs | `vite.config.mjs` | P3 | S |
| U19 | ✔ Notification state mutated in place; time formatting plurals | `home.jsx:77-80`, `util/time.js:13` | P3 | S |

### Build, tooling, CI
| # | Finding | Evidence | Sev | Eff |
|---|---|---|---|---|
| B1 | ✔ Repo in iCloud; 341 duplicates in `.pio`, 11 GB synced | `find .pio -name '* 2.*'` | P0 | S |
| B2 | ✔ FastLED floats onto a build-breaking version | `platformio.ini:53` vs upstream `:58` | P0 | S |
| B3 | ✔ CI has never run in the fork | `gh run list` | P1 | S |
| B4 | ✔ 50 envs, 3 platform versions, floating `^` and git-HEAD deps | `platformio.ini` | P1 | M |
| B5 | ✔ `build_timestamp.h` tracked, written twice, and generated after `bake_site` | `bake_site.py:~64`, `platformio.ini:344` | P1 | S |
| B6 | `bake_site.py` rebuilds the UI on every `pio run`; uses `exit()` and relies on cwd (2026-12-05: resolved. The rebuild is intentional, the UI carries the firmware build time; `exit()`/cwd fixed) | `tools/bake_site.py` | P2 | S |
| B7 | ✔ `build_cache` (8.8 GB) lives inside the repo | `platformio.ini` `[platformio]` | P2 | S |
| B8 | `install_intelhex.py` runs `pip install` during the build (2026-12-05: kept on purpose. esptool's merge_bin needs intelhex; the script only installs it when the import fails) | `platformio.ini:343` | P3 | S |
| B9 | ✔ `-DMESMERIZER=1` duplicated; empty `[remote_flags]`; `upload_speed` is a no-op under espota | `platformio.ini:883` | P3 | S |
| B10 | ✔ Dead tooling, web installer, 3D models, samples | §3 Phase 1 #5 | P3 | S |

---

## 8. What was checked, and what wasn't

- **Re-verified in source (✔):** F1–F5, U1–U3, B1–B3. The other findings come from the review passes and were not individually re-checked; treat them as strong leads.
- **Ran:** `npm test` (4/4 pass) and `npm run lint` (0 errors, 5 warnings). Also `git`/`gh` queries and `du`.
- **Not done:** no firmware build, no flash, no browser or on-device testing. Unverified on the board: whether the F3 fader causes a visible blackout, real CPU load per core, and async_tcp's core.
