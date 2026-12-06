# NightDriverStrip — Claude Code Guide

> **Starting a session? Read [`docs/STATUS.md`](docs/STATUS.md) first, then run `make doctor`.** STATUS.md is the
> hand-off: current state, what is verified vs. not, and the next steps in order. Update it at the end of every session.

Todd's own project, built on [Dave Plummer's NightDriverStrip](https://github.com/PlummersSoftwareLLC/NightDriverStrip)
(GPL-3.0; keep the attribution and COPYING.txt). It is independent: not a fork anymore, nothing goes back upstream, and
there is no `upstream` remote. The original is only referenced through tag `upstream-cut-2026-12` (last shared commit).
ESP32 firmware (PlatformIO + Arduino + FastLED) for addressable LED strips and matrices, plus a Preact web UI
served from the device. The primary target is the author's **Mesmerizer** (64×32 HUB75) at `mesmerizer.local`
(mDNS; the DHCP address changes, it was `192.168.4.24` on 2026-12-04).

Related docs: `README.md` (overview, board, roadmap), `docs/PLAN.md` (whole-repo review and phased plan), `docs/REST_API.md` (device HTTP/WebSocket API),
`docs/CODEBASE_INTRO.md` (architecture tour), `docs/CODE_STYLE.md` (code style), `docs/archive/` (history: Dave's original README and
contributing guide, the earlier UI review log),
`docs/BACKUP.md` (backup layers and restore; take `make backup-device`, and `make flash-dump` when on USB, before
flashing), `docs/UPSTREAM_REVIEW.md` (what Dave's repo changed after the split, item by item, with port/skip verdicts), `docs/OWNER_TODO.md` (items that need the owner: GitHub settings, flashing, decisions; add to it rather than burying them in chat).

## Repository Layout

| Path | Contents |
|------|----------|
| `src/`, `include/` | Firmware. `main.cpp` boot/task setup, `effectmanager.*` effect rotation + JSON persistence, `webserver.*` REST + WebSocket, `network.cpp` Wi-Fi/OTA/NTP |
| `include/effects/matrix/` | Matrix effects (`PatternSM*`, header-only) |
| `include/effects/strip/` | Strip effects |
| `src/effects.cpp` | Effect includes + `LoadEffectFactories()` registration |
| `site/` | Web UI (Preact + Vite). See "Web UI" below |
| `platformio.ini` | `mesmerizer` (OTA) and `mesmerizer_usb` (serial). Exact-pinned platform and libs. The original's ~50 envs: `git show upstream-cut-2026-12:platformio.ini` |
| `tools/` | `tools/build/` holds the scripts PlatformIO runs during a build: `build_timestamp.py` (generates the git-ignored `include/build_timestamp.h`; runs first), `bake_site.py` (builds the UI into firmware), `merge_image.py` (`merged_image.bin` for USB recovery), `install_intelhex.py`. Top-level tools are run by hand or by `make`: `doctor.py`, `device_backup.py`, `bench.py`, `nightdriver_client.py` (device CLI client), `gen-tz-json.py`, `macro_snapshot.py` (before/after macro + disassembly snapshots to prove a dead-code removal changes nothing). `tools/gallery/` records the README's LED clips (`assets/gallery/`) from `/ws/frames` |
| `config/` | `partitions_custom_8M.csv` (2×3.2 MB OTA + SPIFFS), `timezones.json` |
| `include/secrets.h` | Wi-Fi credentials. **Git-ignored**; copy from `include/secrets.example.h` |
| `docs/` | Status/hand-off, plan, backup, API, architecture, and the archived original README |
| `devices.example.ini` | Template for git-ignored `*.local.ini` (per-board upload port, OTA password, extra envs) |
| `extras/` | `mesmerizer-stand/` (3D-printable stand: STL + gcode), `frame-senders/` (Python scripts that stream frames/audio from a PC to the incoming-frames socket) |

## Build & Flash

`make` lists the admin tasks; `make doctor` checks everything (tools, board, git, backups, CI). The VS Code PlatformIO
extension is not used: PlatformIO is just the Homebrew `pio` command line tool that the `make` targets wrap:

```bash
pio run -e mesmerizer                      # build (also builds the web UI — see below)
pio run -e mesmerizer --target upload      # OTA upload to mesmerizer.local (espota; override in devices.local.ini)
pio run -e mesmerizer_usb --target upload  # USB/serial upload: first flash or recovery
pio device monitor -e mesmerizer           # serial monitor
pio run -e mesmerizer -t compiledb        # compile_commands.json for clangd (skips the UI build)
```

Releases: `make publish` (tag `vYYYY.MM.DD`, or `vYYYY.MM.DD.2`, `.3`, … for a later release the same day; override with `VERSION=`) runs `.github/workflows/release.yml` on GitHub. It builds without Wi-Fi
credentials and publishes `nightdriverstrip-mesmerizer-<tag>-{ota,full,bootloader,partitions}.bin` + `SHA256SUMS`.
`make ota-release TAG=…` flashes one over Wi-Fi. CI (`CI.yml`) runs on every non-docs push to `main`. Always pass
`-R todddube/NightDriverStrip` to `gh` (cheap insurance against gh picking another remote).

Build is validated by `pio run`, not the IDE. The local clang IDE shows false-positive errors
(undeclared identifiers, missing includes) because it lacks the ESP32/Arduino include paths — ignore them.

The board is addressed as `mesmerizer.local` everywhere, so a DHCP change needs no edits. To use an IP or another board,
override `upload_port` in a git-ignored `devices.local.ini` and `VITE_DEVICE_IP` in `site/.env.local`; don't commit IPs.

## Hardware Targets

| Env | Display | Notes |
|-----|---------|-------|
| `mesmerizer` | HUB75 64×32 (2048 LEDs) | ESP32-D0WD-V3, 8 MB flash, 4 MB PSRAM, on-board mic. ZIP 0xxxx (private: never commit the real one; it is set on the device), `America/New_York` |
| `mesmerizer_usb` | same | Same firmware, `esptool` serial upload (auto-detected port) for first flash / recovery |

New boards: add a committed env if it's a new hardware type, or a `*.local.ini` env if it's another physical Mesmerizer.

The board profile is `include/board/mesmerizer.h` (since Dec 2026): `MESMERIZER`, `USE_HUB75`, `MATRIX_WIDTH/HEIGHT`,
pins, audio and network feature switches, each commented. `platformio.ini` force-includes it into every file
(`-include`, libraries too), so it acts like `-D` flags; they stay macros because the code tests them in `#if`.
Only `BOARD_HAS_PSRAM` remains a `-D` flag (the Arduino core reads it). Defaults for anything unset are in `globals.h`.

## Adding a New Effect

1. Create `include/effects/matrix/PatternSMYourEffect.h` (matrix) or `include/effects/strip/YourEffect.h` (strip). Header-only — no `.cpp`.
2. `#include` it in `src/effects.cpp` inside the `#if USE_MATRIX` block, alphabetical.
3. Register it in `LoadEffectFactories()` inside the `RegisterAll()` under `#if defined(EFFECTS_FULLMATRIX)` (anywhere;
   it is appended to the device's saved list on the next boot).
4. Build with `pio run -e mesmerizer`.

**Persistence** (since Dec 2026, `EffectManager::LoadJSONEffects`): the saved `effects.cfg` (order, enabled flags,
per-effect settings, user copies) is **merged** with the `RegisterAll()` list on boot, by factory ID (`"fi"`: effect type
plus constructor arguments). New entries are appended to the device's list, removed ones dropped, and the saved order is
kept, so adding effects anywhere in `RegisterAll()` no longer wipes settings. Changing an entry's constructor arguments
makes it a new entry (its saved settings reset). `current.cfg` stores the index and the effect name. Config files are
written atomically (`WriteFileAtomically`: `.tmp` + rename). The original project's version discarded the whole file whenever
the effect set changed.
A `customeffects.h`, if present, overrides the standard set (checked first).

**Threading:** `EffectManager` has a recursive mutex. The draw loop holds it for each frame, and every mutator takes it.
Code outside the draw task that walks `EffectsList()` or keeps an effect reference must hold
`effectManager.LockEffects()`. Effects with data written by the network reader (Weather, Stocks, Subscribers) guard
it with their own `_dataMutex`, taken after the effects lock, never across an HTTP request.

```cpp
#pragma once
#include "effectmanager.h"

class PatternSMMyEffect : public EffectWithId<PatternSMMyEffect>
{
  public:
    PatternSMMyEffect() : EffectWithId<PatternSMMyEffect>("Display Name") {}
    PatternSMMyEffect(const JsonObjectConst& jsonObject) : EffectWithId<PatternSMMyEffect>(jsonObject) {}

    void Start() override { g()->Clear(); }
    void Draw() override  { /* called every frame */ }
};
```

### Drawing APIs (`g()` returns the active `GFXBase*`)

| API | Description |
|-----|-------------|
| `g()->drawPixel(x, y, CRGB)` | Single pixel, bounds-checked |
| `g()->leds[XY(x, y)] += color` | Direct access, **no bounds check** — guard with `isValidPixel` |
| `g()->isValidPixel(x, y)` | Bounds check |
| `g()->DimAll(uint8_t)` | Multiply all LEDs by value/255 (210 ≈ 82%) |
| `g()->Clear()` | All black |
| `fadeAllChannelsToBlackBy(n)` | FastLED fade |
| `g()->drawPixelXYF_Wu(x, y, color)` | Anti-aliased sub-pixel draw |

Matrix coordinates: X `0..MATRIX_WIDTH-1` left→right, Y `0..MATRIX_HEIGHT-1` top→bottom, `XY(x,y)` row-major.
Mesmerizer: 64×32, `MATRIX_CENTER_X=31`, `MATRIX_CENTER_Y=16`.

Utilities: `random(min, max)` ([min,max)), `random8()`, `random16(n)`, `beatsin8(bpm, lo, hi)`, `sin8/cos8` (0–255 in/out).

### Effects added in this project

`PatternSMSnow` is the only effect authored here (60 particles, pale ice-blue, 5-px cross for large flakes).
The other `PatternSM*` headers (AmberRain, Fire2021, …) came from the original project's contributors.

## Web UI (`site/`)

Preact 10 + Vite 8 (Node 20.19+ or 22.12+; CI uses 22), imports written as `react`/`react-dom` and aliased to Preact by `@preact/preset-vite`.

```bash
cd site
npm install
npm start          # Vite dev server on http://localhost:9000, talks to the board at the IP in src/espaddr.jsx
npm run build      # production bundle -> site/dist/ (single index.js + index.html, gzip'd)
npm run local      # uncompressed build -> dist-preview/, served by vite preview on :4173
npm test           # node --test (util tests, e.g. category matching)
npm run lint       # ESLint; errors fail CI
```

**How the UI reaches the device:** it is **embedded in the firmware**. Every `pio run` executes `tools/build/bake_site.py`,
which runs `npm install` + `npm run build` and `platformio.ini` embeds `site/dist/index.html.gz` into the image.
There is **no separate filesystem upload** — a firmware upload (`--target upload`) ships the new UI. `site/dist/` is git-ignored.

In dev mode `espaddr.jsx` points API/WebSocket calls at `VITE_DEVICE_IP` (set in git-ignored `site/.env.local`, see `site/.env.example`; defaults to `mesmerizer.local`); in production they use
relative URLs / `window.location.host`. The Vite dev server also exposes `POST /__dev/build` and `/__dev/upload`
(spawns `npm run build` / `pio ... upload`) for `DevBanner.jsx`. These exist only under the `vite` dev server, which is pinned to `localhost`.

### Source map

| Path | Purpose |
|------|---------|
| `src/espaddr.jsx` | Device address (dev vs prod); exports `httpPrefix`, `wsPrefix` |
| `src/api/device.js` | **All device REST calls go here**: `apiUrl(path)`, `getJson(path, params, init)`, `post(path, params)`. Non-2xx responses throw `ApiError` |
| `src/util/storage.js`, `src/hook/usePersistedPrefs.js` | Safe localStorage/sessionStorage access (try/catch, type-checked merge over defaults). Use `usePersistedPrefs(key, defaults)` for persisted UI prefs |
| `src/styles.css` | All CSS; design tokens as CSS vars, light/dark themes |
| `src/context/effectsContext.jsx` | Effect list/current effect: REST fetch + WebSocket (`/ws/effects`) with polling fallback |
| `src/context/statsContext.jsx` | One-shot `/statistics/static` fetch (build info, chip, matrix size, socket flags) |
| `src/components/home/home.jsx` | App shell: app bar, drawer, panels, theme toggle, notifications |
| `src/components/home/designer/designer.jsx` | Effects panel: filtering, sections, grid/list/category views, drag reorder. Split into `EffectToolbar.jsx`, `EffectSection.jsx`, `useEffectActions.js` (all device commands) |
| `src/components/home/designer/effect/effect.jsx` | Effect card |
| `src/components/home/config/configDialog.jsx` | Per-effect / device settings dialog |
| `src/components/home/statistics/` | Stats panel and charts |
| `src/components/home/DevBanner.jsx` | Dev "Deploy" card: local-vs-device build comparison, Build → Upload pipeline (per-step status/progress, "Build & Upload"), colorized log. Collapsible (state remembered in `devBannerConfig`; auto-expands when a run starts). Full panel only under `npm start`; compact version check on the device |
| `src/components/App.jsx`, `src/components/home/lite/LiteView.jsx`, `src/util/uiMode.js` | `?ui=lite` / `?ui=full` (remembered in localStorage): lite is a minimal now-playing + Previous/Next page with no stats polling and no live preview |
| `src/components/Icon.jsx` | SVG icon registry — add Material Icons `d` paths to `PATHS`, use `<Icon name="key" />` |
| `src/util/categories.js` | Effect categories: the owner's per-effect list (`EFFECT_CATEGORIES`), then name keywords as the fallback |
| `src/util/theme.js` | system/light/dark preference |

Device API is documented in `docs/REST_API.md`. Endpoints used by the UI: `GET /effects`, `POST /currentEffect|nextEffect|previousEffect|enableEffect|disableEffect|moveEffect`, `GET|POST /settings`, `GET /statistics/static`.

### UI conventions

- Call the device through `src/api/device.js` (never raw `fetch` + `httpPrefix`); never hard-code the device IP outside `espaddr.jsx`.
- Style with CSS variables from `styles.css`; avoid inline `style={{}}` for anything reusable.
- Persisted UI preferences go through `usePersistedPrefs` / `util/storage.js` — never call `localStorage` or `JSON.parse` on it directly.
- Modal dialogs render through `createPortal(..., document.body)` (a card with a transform would otherwise trap `position: fixed`).
- Don't create "`Foo 2.jsx`" duplicates — they are Finder copy artifacts and get tracked by `git add -A` (see `docs/archive/REVIEW.md`).

## Lite web UI (device side)

`DeviceConfig::liteUi` (setting "Lite web UI", REST key `liteUi`, default off). When on, `GET /` and `/index.html` serve a
~1.5 KB control page (`LiteUiPage` in `src/webserver.cpp`) instead of the embedded full UI, new `/ws/frames` connections are
refused (`WebSocketServer` filter) and `FRAMES_SOCKET` reports false so the UI greys out Preview. `/?ui=full` always serves
the full UI, so the setting can be switched back from the Device Settings dialog. The REST API is unaffected. The UI also has
a client-only lite view (`?ui=lite`, see `util/uiMode.js`).

## Effects panel ordering

The grid is A–Z by default. Drag-to-reorder changes the device's rotation order, so it is only enabled in "rotation order"
sort (toolbar sort button) and not while grouped by category.

## Conventions

- OTA password is opt-in: `-DOTA_PASSWORD=\"x\"` in build flags + `upload_flags = --auth=x`. Off by default.
- C++: follow `docs/CODE_STYLE.md` (Dave's rules: match the style of the function/class/file; keep changes small; no template cleverness).
- Don't commit `include/secrets.h` or `site/dist`.
- Run `git diff --stat -- site/package.json site/package-lock.json` before committing: an external `npm audit fix --force` has twice downgraded `eslint` to ^4 (see docs/archive/REVIEW.md).
- After changing firmware, build `pio run -e mesmerizer`; after changing UI, at minimum `cd site && npm run build`.
- Swift review rule from global config does not apply (no Swift here).
