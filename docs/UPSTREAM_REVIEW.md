# Review of Dave's NightDriverStrip since the split

**Reviewed 2026-12-06.** Compared Dave Plummer's `main` (`971c066b`, 2026-11-04) with the merge base `7d6ca597`
(2026-04-11), checked against our `HEAD`. That is 187 commits and 236 files (+26k / −19k lines) from Dave (62 + 7
commits), Rutger van Bergen (53), Robert Lipe (10) and others. Nothing is merged automatically; this is the list
of what is worth taking, item by item. To look again: `git fetch https://github.com/PlummersSoftwareLLC/NightDriverStrip.git main`
(the review used the local ref `refs/review/dave-main`).

Verdicts: **Port** (clear win, do it), **Consider** (owner's call or bigger job), **Skip**.

## Summary

- **Effects:** Dave added **one** Mesmerizer effect, **"On Air"** (a 64×32 animated GIF, 8 KB). His other new effect
  files are for strips, fans, lanterns and RGB+CCT lights. The Mesmerizer list is otherwise identical to ours (we have
  Snow, he doesn't). About half the matrix effects changed, mostly a `g()->` → `g().` rename and style; 20 are
  byte-identical once that rename is removed. Two are real bug fixes we lack (Wave, Stocks graph).
- **Firmware:** four small fixes are worth porting: three input checks on the unauthenticated incoming-frames socket
  (port 49152) and an out-of-bounds read in the HUB75 scroll used by the spectrum effects. The big items (a new HUB75
  DMA driver, a beat-detection subsystem, Arduino core 3) are projects, not cherry-picks.
- **Web UI:** Dave replaced the Preact/Vite UI with a single plain-JavaScript `app.js` (no build step) driven by a new
  `/api/v1/settings/schema`. A different design from ours; nothing to merge. A few small ideas are listed below.
- **CI:** GitHub Actions moved off the retired Node 20 runtime. **Done here** (`d4b13594`).

## Effects (Mesmerizer set)

| Effect | Dave's change | Verdict |
|---|---|---|
| **On Air** (new) | GIF `assets/gif/on_air_64x32.gif`, 64×32, 24 frames at 14 fps, ~8 KB flash (`8f2a817d`) | **Port**: the asset, an `embed_files` line, `GIFIdentifier::OnAir`, a map entry, one registration (new `fi`, appended without touching saved settings) |
| **Wave** | Bug fix (`0bac0028`, `29875f65`): the wave height runs 0–63 but horizontal orientations only draw rows < 32, so half of every horizontal wave is missing. Verified in our `PatternWave.h:111-148` | **Port** |
| **Stocks** | Graph fix: ours draws point 0 at the right edge (`PatternStocks.h:530`), and the server sends oldest first, so the chart is mirrored. Plus PR #899: a v2 API (`?v=2&points=64`, live/extended-hours price, server-side change %), an optional real-time key secret, a two-row 64×32 layout, more default tickers | **Port** the graph fix. **Consider** v2 (the v1 endpoint still answered on 2026-12-06). Don't take his locking/settings code: ours (`_dataMutex`, `NormalizeSymbols`) is already there |
| Circuit | Bug fixes: `Start()` now resets, `msStart` initialised, `snakes` allocated with constructors; `DimAll(252)` instead of 204 random fades | **Consider** (small) |
| Fire2021 | 256-entry colour lookup table per frame (perf) and 30 → 60 fps (animates 2× faster) | **Consider** the lookup table only |
| Rose, Pinwheel | Fill the whole 64×32 as ellipses instead of a centred 32×32 | **Consider** (purely a look) |
| Life | Per-row CRC instead of a 2 KB stack array | Consider (cheap) |
| GhostWave | Audio level `(VURatioFade + 2·VURatio)/3` | Consider (two lines; look on the board) |
| Pulsar, Stars (MusicStar), spectrum VU beat lamp, `BeatEffectBase` | Rewritten around the new beat detector (below) | Defer with the beat subsystem |
| RadialWave | 45 → 60 fps | Skip (calc CPU is the limit) |
| Smoke | Perf (edge-only noise fill) | Skip (needs his gfxbase changes) |
| Weather, Subscribers | Locking (ours already has `_dataMutex`) and layouts for panels under 32 px | Skip |
| AnimatedGIF, Cube, PongClock, SplashLogo | Refactors and scaling for panels larger than 64×32; same output for us | Skip |
| Mandala, QR, Radar, Spiro, Swirl, Serendipity, AlienText, NoiseSmearing, StarDeep, StrobeDiffusion, Boid, Geometry | Style only (`bool`, smart pointers, int widths) | Skip |

## Firmware

| Change | Verdict |
|---|---|
| **HUB75 scroll read past the row** (`6d0fb0a2`): `MoveInwardX`/`MoveOutwardsX` (`src/hub75gfx.cpp:178-208`) `memcpy` overlapping regions and copy `W/2` pixels from `pLinemem2+1`, one past the row (past the buffer on the last row). Called by the spectrum effects | **Port**: `memmove`, `W/2 − 1`, clamp rows |
| **Compressed frame size wrap** (`6d0fb0a2`): `socketserver.cpp:324-349` checks `expandedSize` but not `compressedSize`; `16 + compressedSize` can wrap and uzlib reads out of bounds. A crash from anything on the LAN | **Port**: checked add + bound |
| **Bad pixel packet takes a ring slot** (`6d0fb0a2`): `ProcessIncomingData` takes a new buffer before `UpdateFromWire` validates, leaving a half-written frame queued | **Port**: validate first |
| **`TimeTillDue()` sign** (`6d0fb0a2`): `ledbuffer.cpp:27` returns now − due, so streamed frames never wait for their timestamp | **Port** (one line; test with `extras/frame-senders`) |
| Beat detection (#858): one detector in SoundAnalyzer, `OnBeat` dispatch from EffectManager, about +800 lines | **Consider** as a project: it changes how ~8 audio effects react; judge on the board with music |
| HUB75 DMA driver (#901): replaces SmartMatrix with ESP32-HUB75-MatrixPanel-DMA. Would remove the SmartMatrix calc task (95% CPU, today's 60 Hz limit) | **Consider** later as a planned project (PLAN D3). Unverified on a real Mesmerizer; its pin map puts G1 on GPIO0 (BOOT button) |
| Arduino core 3 / pioarduino 55.03.37 (#902) | Skip (D3; we stay on 6.13.0 / core 2.0.17) |
| IR remote B+/B− resets the effect interval (#895) | Consider if the remote is used: today it silently replaces the interval set in the web UI until reboot |
| OTA progress caption + error log; erase both NVS Wi-Fi keys (#847 leftovers) | Consider (small) |
| Preview streamer woken per frame instead of `delay(10)` (`06884835`) | Consider (low priority) |
| `/healthz` (`262732a9`) | Consider (trivial; handy for doctor/bench) |
| PolarMap published before it's filled (`bed24715`) | Optional (only the draw task calls it) |
| effects.cfg PSRAM save (#912), render-mutex save stall (#893), `EnsureNoise` recursion (#874) | Skip: they fix Dave's own later refactors, which we don't have. Our save is PSRAM + streamed + atomic, measured stall-free |
| OTA rollback confirm (#850/#851) | Skip: core 2.0.17 already confirms the image at boot |
| FastLED 3.10.3 pin (#910), socket/NTP race (#853), ledbuffer crash (#845) | Already ours |
| Schema settings API `/api/v1/*` (#859/#870), web installer + Improv UI (#868), APA102, RGB+CCT, fans, lanterns, M5 Tab5, Panlee removal, 48×16 layouts, file splits | Skip (other boards, or his UI) |

Dependencies: Dave floats ESPAsyncWebServer `^3.7.10` and ArduinoJson `^7.4.2`; our exact pins are newer or equal.
Security: no auth or hardening added upstream beyond the input checks above.

## Web UI, tools and CI

| Change | Verdict |
|---|---|
| Plain-JS `app.js` UI replacing Preact (`cc751b8f`), schema-driven settings | Skip (ours is a different, richer design) |
| Time-zone dropdown fed from `/timezones.json` (we serve it; our dialog has a text field) | **Consider** (UI only) |
| "Requires reboot" warning on settings | Consider (needs a flag per setting) |
| Delete button for user-made effect copies (`/deleteEffect` exists in our firmware) | Consider |
| GitHub Actions off Node 20 (#856) | **Done** (`d4b13594`: checkout v7, setup-python v7, setup-node v7, cache v6, upload-artifact v7) |
| `pio pkg install` retry loop in CI (#907) | Consider |
| `merge_image.py` esptool-5 spelling | Skip for now: our pinned platform ships esptool 4.11 |
| Frame-counted FPS (`54c806e8`) | Skip: our `LED_FPS` reads a steady 30 |
| Audit scripts, multi-env build tools, Pages/installer workflow, Dave's CLAUDE.md | Skip (built for 60 envs) |

## Done (2026-12-06)

Ported: the four frame-socket/scroll/TimeTillDue fixes (`b1b141d1`), Wave + Stocks graph + On Air (`977f5b40`),
and from the UI list the time-zone dropdown, requires-reboot warning and delete button for copies.

## Suggested order

1. Frame-socket hardening + the scroll fix (firmware, one commit, small).
2. Wave fix, Stocks graph fix, On Air (effects, one commit each).
3. Owner decisions: Rose/Pinwheel full-panel look, Fire2021 lookup table, Circuit fixes, IR interval reset,
   time-zone dropdown.
4. Projects, if wanted: beat detection; HUB75 DMA driver (with `tools/bench.py` before/after).
