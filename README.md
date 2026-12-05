# Todd Dube's NightDriverStrip (Mesmerizer) <!-- omit in toc -->

> **My own project for my Mesmerizer**, built on [Dave Plummer's NightDriverStrip](https://github.com/PlummersSoftwareLLC/NightDriverStrip)
> (GPL-3.0, see [COPYING.txt](COPYING.txt)). It is maintained independently: since December 2026 it no longer follows the
> original project and nothing here is meant to go back to it. Dave's original README is kept in
> [docs/archive/ORIGINAL_README.md](docs/archive/ORIGINAL_README.md).

**Start here:** `make doctor` checks tools, the board, git, backups and CI in one go; `make` lists every task.

**Documentation:** [docs/STATUS.md](docs/STATUS.md) (where things stand, next steps) · [docs/PLAN.md](docs/PLAN.md) (review and roadmap) ·
[docs/REST_API.md](docs/REST_API.md) (device HTTP/WebSocket API) ·
[docs/CODEBASE_INTRO.md](docs/CODEBASE_INTRO.md) (architecture tour) ·
[site/README.md](site/README.md) (web UI) · [CLAUDE.md](CLAUDE.md) (source map and conventions) ·
[docs/archive/REVIEW.md](docs/archive/REVIEW.md) (UI review history) · [docs/CONTRIBUTING.md](docs/CONTRIBUTING.md) (the original project's C++ style rules) ·
**[docs/OWNER_TODO.md](docs/OWNER_TODO.md) (things that need me)** · [docs/BACKUP.md](docs/BACKUP.md) (backup & restore)

## A Note of Gratitude — Standing on the Shoulders of Dave Plummer

I discovered NightDriverStrip through **Dave's Garage**, Dave Plummer's YouTube channel, and it pulled me back into programming after years away from it. Dave has this rare gift for making complex systems feel approachable and genuinely fun — watching him build and explain software reignited something in me that had gone quiet. This project became the catalyst for my resurgence as a hobbyist programmer, and I owe that entirely to Dave's enthusiasm and generosity in sharing his work with the world.

Dave Plummer is a former Microsoft engineer (he wrote Task Manager, among other things), a gifted teacher, and one of the most entertaining technical communicators on YouTube. If you haven't seen his channel, go watch it. His Mesmerizer LED matrix project — the hardware this firmware runs on — is a beautiful piece of work, and the firmware behind it is equally impressive.

**Thank you, Dave.** Seriously.

## My Board — Mesmerizer @ `mesmerizer.local`

My device is a **Mesmerizer** on my home network at **<http://mesmerizer.local>** (mDNS hostname `Mesmerizer`; its DHCP address changes, it was `192.168.4.24` on 2026-12-04). Both the OTA upload and the web UI dev server use the mDNS name.

### Hardware (as reported by the device, inspected 2026-10-11)

| Property | Value |
|----------|-------|
| Chip | ESP32-D0WD-V3, 2 cores @ 240 MHz |
| Flash | 8 MB (custom partitions: `config/partitions_custom_8M.csv`) |
| PSRAM | 4 MB |
| Display | 64×32 HUB75 RGB matrix (2048 LEDs), `COLOR_ORDER=RGB` |
| Audio | On-board mic, VU meter enabled (~66 audio FPS) |
| Typical load | ~30 LED FPS, ~26% CPU, ~97 KB heap free |
| Firmware | Build date and version are shown in the web UI app bar (`/statistics/static` → `BUILD_INFO`) |
| Effects | 62 registered at last inspection (`EFFECTS_FULLMATRIX`); the live list is at `/effects` |

### Device settings

| Setting | Value |
|---------|-------|
| Location | ZIP 23059, US — `America/New_York`, 12-hour clock, °F |
| NTP | `0.pool.ntp.org` |
| Power limit | 4500 mW |
| Effect interval | 60 s, `rememberCurrentEffect` on |

### Working with the board

Everyday tasks are in the `Makefile`; run `make` to list them. They wrap the `pio` CLI and npm, so the VS Code PlatformIO extension isn't needed (see [docs/PLAN.md §6](docs/PLAN.md) for the clangd IDE setup).

| Task | Command |
|------|---------|
| Build (firmware + embedded web UI) | `make build` (= `pio run -e mesmerizer`) |
| Flash over Wi-Fi (OTA) | `make ota`. Uses `upload_port = mesmerizer.local`; override per board in a git-ignored `devices.local.ini` (see `devices.example.ini`) |
| Flash over USB (first flash / recovery) | `make usb`, then `make monitor` for the serial console |
| Web UI dev server against the live board | `make ui`, then open http://localhost:9000. Set `VITE_DEVICE_IP` in `site/.env.local` to use another board |
| Pre-commit gate | `make check` (dependency drift guard, lint, tests, firmware build) |
| Board status / effect list | `make status`, `make effects`, or see [docs/REST_API.md](docs/REST_API.md) |
| Check everything at once | `make doctor` (tools, board firmware, git, backups, CI) |
| Publish a version | `make publish` (GitHub builds it and attaches flashable images to a [Release](https://github.com/todddube/NightDriverStrip/releases)) |
| Install a published version | `make ota-release TAG=v2026.12.05` (over Wi-Fi, no local build; keeps settings) |
| Keep a local known-good image | `make release`, which copies `firmware.bin` and `merged_image.bin` to `releases/<tag>/` (git-ignored) |
| Bricked board | `make recover IMAGE=releases/<tag>/merged_image.bin` (USB, erases all flash) |
| IDE support | `make ide` writes `compile_commands.json` for clangd |

The web UI is embedded in the firmware: every build rebuilds it (`tools/build/bake_site.py`), so a firmware upload ships the new UI. No filesystem upload is needed.

> Everything uses the mDNS name `mesmerizer.local`, so a DHCP address change needs no edits. If mDNS isn't available, put the IP in `devices.local.ini` (`upload_port`) and `site/.env.local` (`VITE_DEVICE_IP`). A DHCP reservation on the router also works.

## What's Different From the Original

Built on Dave's codebase, customized for the **Mesmerizer** (64×32 HUB75 LED matrix). Changes include:

### New LED Effects (`PatternSM*`)

Effects live in `include/effects/matrix/` and follow the `PatternSM` naming convention. Only **Snow** was written for this project; the rest of the table are `PatternSM*` effects that ship in the upstream tree and are registered on the Mesmerizer:

| Effect | File | Description |
|--------|------|-------------|
| Snow | `PatternSMSnow.h` | Falling snowflakes — 60 particles, pale ice-blue, 5-pixel cross for large flakes |
| Amber Rain | `PatternSMAmberRain.h` | Warm amber rainfall cascade |
| Blurring Colors | `PatternSMBlurringColors.h` | Soft color diffusion and blur |
| Fire 2021 | `PatternSMFire2021.h` | Classic fire simulation |
| Flow Fields | `PatternSMFlowFields.h` | Perlin noise-driven particle flow |
| Gamma | `PatternSMGamma.h` | Gamma correction visualizer |
| Holiday Lights | `PatternSMHolidayLights.h` | Festive twinkling holiday palette |
| Hypnosis | `PatternSMHypnosis.h` | Spinning hypnotic rings |
| Meta Balls | `PatternSMMetaBalls.h` | Organic blob animation |
| Noise | `PatternSMNoise.h` | Smooth Perlin noise color field |
| Picasso 3-in-1 | `PatternSMPicasso3in1.h` | Three abstract geometric modes |
| Radial Fire | `PatternSMRadialFire.h` | Fire emanating from the center |
| Radial Wave | `PatternSMRadialWave.h` | Circular wave propagation |
| Rainbow Tunnel | `PatternSMRainbowTunnel.h` | Zooming rainbow perspective tunnel |
| Smoke | `PatternSMSmoke.h` | Wispy smoke simulation |
| Spiro Pulse | `PatternSMSpiroPulse.h` | Spirograph-style pulsing lines |
| Star Deep | `PatternSMStarDeep.h` | Deep-space starfield |
| Strobe Diffusion | `PatternSMStrobeDiffusion.h` | Strobing diffusion patterns |
| Supernova | `PatternSMSupernova.h` | Explosive radial burst |
| Twister | `PatternSMTwister.h` | Rotating vortex columns |
| Walking Machine | `PatternSMWalkingMachine.h` | Mechanical walking animation |
| 2D DPR | `PatternSM2DDPR.h` | 2D dynamic particle rendering |

### UI Overhaul

The web UI (`site/`, Preact + Vite) has been redesigned: effect categories and search, grid/list/category views, drag-to-reorder, enabled/disabled sections, system/light/dark theme, firmware version display, and a dev banner (on localhost) that can build and upload from the browser. See `CLAUDE.md` for the source map, `docs/archive/REVIEW.md` for the UI review history and `docs/PLAN.md` for the current plan.

### Weather Integration

Updated weather effect with improved data handling.

## Direction & Roadmap

As of **December 2026** this is an **independent project**. It is being reshaped around my own hardware, and nothing is meant to go back to the original project. The local `upstream` remote was removed, and on 2026-12-05 the repository left GitHub's fork network, so it is no longer shown as "forked from".

| Decision | Choice |
|----------|--------|
| Origin | Split off after cherry-picking a short list of Mesmerizer-relevant fixes. Tag `upstream-cut-2026-12` marks the last commit shared with the original project |
| Hardware | `mesmerizer` is the primary target. More boards may be added later as small per-device envs (git-ignored `devices.local.ini`) |
| Platform | Stay on `espressif32 @ 6.13.0` + SmartMatrix for now. The original project's move to pioarduino (Arduino core 3.x) + HUB75-DMA is deferred, and will be done deliberately rather than through a merge |
| Dependencies | Platform and libraries are **pinned exactly** in `platformio.ini` (FastLED 3.10.4+ breaks the build) |
| Tooling | `make` on top of the PlatformIO command line tool (Homebrew), with clangd for IDE support. The VS Code PlatformIO extension is not used (uninstalled) |

The full review and phased plan live in **[docs/PLAN.md](docs/PLAN.md)**, which covers the firmware, web UI, build/CI, the split from the original project and the admin workflow, with findings referenced by `file:line`. Earlier web-UI review passes are tracked in [docs/archive/REVIEW.md](docs/archive/REVIEW.md).

| Phase | Scope | Status |
|-------|-------|--------|
| 0 · Safety | Pin deps; fix the reboot-on-bad-input crash, the effect fader, the live-preview socket leak and the interval-clear bug; confirmations on destructive resets; move the repo out of iCloud | Done (Dec 2026); repo move pending |
| 1 · Cut & slim | Cherry-picks from the original + tag, slim `platformio.ini` (`mesmerizer`, `mesmerizer_usb`), generated `build_timestamp.h`, lean CI, `Makefile` + clangd, docs in `docs/`, web installer and unused tooling removed | Done (Dec 2026) |
| 2 · Firmware hardening | Effect-list lock, merged + atomic persistence, 400/404 from the API, thread-safe network effects, ring buffer / reset / packet fixes | **Flashed 2026-12-04**, automated checks passed; visual checks in OWNER_TODO. Server trimming and perf pass next |
| 3 · Restructure | UI fixes (countdown, polling, preview, dialogs, phone layout, validated settings, lint at 0); display subsystem and other projects' effect lists removed (~4.9k lines); `make doctor` | UI done and running on the board; firmware metadata/IDs and board profile next |

> **Effect settings survive firmware changes (Phase 2):** the saved effect list is merged with the built-in one on boot. New effects are appended, removed ones are dropped, and your order, enabled flags and settings are kept. Before this, adding any effect reset all of them. The first boot of this firmware migrates the existing `effects.cfg` (see [docs/OWNER_TODO.md](docs/OWNER_TODO.md) for what to check).
