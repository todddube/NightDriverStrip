# NightDriverStrip for my Mesmerizer <!-- omit in toc -->

Firmware and a web control panel for my **Mesmerizer**, a 64×32 RGB LED matrix driven by an ESP32. It runs 62 light shows
(fire, weather, starfields, audio-reactive spectrums, clocks…), listens to the room through its microphone, and is
controlled from a browser over Wi-Fi.

![The web UI: System section with per-core CPU gauges, RAM cells and frame rate, and effect cards with animated LED panels](assets/ui-dark.png)

This project grew out of [Dave Plummer's NightDriverStrip](https://github.com/PlummersSoftwareLLC/NightDriverStrip), and
it exists because of him. [See the thank-you below.](#thank-you-dave)

- [What's in it](#whats-in-it)
- [Gallery](#gallery)
- [Build, deploy and run locally](#build-deploy-and-run-locally)
- [Everyday commands](#everyday-commands)
- [My board](#my-board)
- [How the repository is organized](#how-the-repository-is-organized)
- [Status and roadmap](#status-and-roadmap)
- [Documentation](#documentation)
- [Thank you, Dave](#thank-you-dave)
- [License](#license)

## What's in it

- **Firmware for one board, done carefully.** Only the Mesmerizer is built, with the platform and every library pinned,
  so a fresh clone builds the same firmware every time.
- **A web UI served by the board itself.** Each effect card has a tiny animated LED panel showing its kind of light show.
  There's a live frame preview, a System section with per-core CPU gauges, RAM cells and the LED frame rate, and the
  layout works on a phone.
- **Settings that survive updates.** Adding or removing effects no longer resets your effect order, on/off choices or
  per-effect settings. Config files are written crash-safe.
- **Hardened firmware.** The effect list is locked against concurrent changes, the API returns real errors, bad input no
  longer reboots the board, and the network effects are thread-safe. Effects have stable ids, so two open browser tabs
  can't make each other act on the wrong effect, and `mesmerizer.local` resolves instantly (it used to take 5 s on a Mac).
- **Calm firmware updates.** During an upload the board pauses its effects and audio and shows "UPDATING nn%" with a
  progress bar on the panel; every open web UI dims behind a large progress popup and reconnects after the restart.
- **Kept current with Dave's project.** His later changes were reviewed item by item ([docs/UPSTREAM_REVIEW.md](docs/UPSTREAM_REVIEW.md));
  the bug fixes that apply here (incoming-frame checks, scrolling, Wave, the Stocks chart) and his **On Air** effect are in.
- **Simple management.** `make` wraps everything. `make doctor` checks the whole setup, and GitHub builds release
  images you can flash over Wi-Fi without a toolchain.
- **Backups.** A settings export/restore over the network, and full flash dumps over USB.
- **Snow**, the one effect written here: falling flakes in pale ice-blue.

## Gallery

### On the panel

Recorded from the board itself: each clip is 3 seconds of the real 64×32 frames, taken from its live preview stream
(`/ws/frames`). The green dots along the top edge are the audio VU meter. Snow is the one effect written here.

| | | | |
|:-:|:-:|:-:|:-:|
| <img src="assets/gallery/fireplace.gif" width="176" alt="Fireplace effect on the LED panel"> | <img src="assets/gallery/plasmawave.gif" width="176" alt="PlasmaWave effect on the LED panel"> | <img src="assets/gallery/metaballs.gif" width="176" alt="MetaBalls effect on the LED panel"> | <img src="assets/gallery/hypnosis.gif" width="176" alt="Hypnosis effect on the LED panel"> |
| **Fireplace** | **PlasmaWave** | **MetaBalls** | **Hypnosis** |
| <img src="assets/gallery/star-deep.gif" width="176" alt="Star Deep effect on the LED panel"> | <img src="assets/gallery/supernova.gif" width="176" alt="Supernova effect on the LED panel"> | <img src="assets/gallery/smoke.gif" width="176" alt="Smoke effect on the LED panel"> | <img src="assets/gallery/color-rain.gif" width="176" alt="Color Rain effect on the LED panel"> |
| **Star Deep** | **Supernova** | **Smoke** | **Color Rain** |
| <img src="assets/gallery/tesseract.gif" width="176" alt="Tesseract effect on the LED panel"> | <img src="assets/gallery/spiro.gif" width="176" alt="Spiro effect on the LED panel"> | <img src="assets/gallery/life.gif" width="176" alt="Life effect on the LED panel"> | <img src="assets/gallery/snow.gif" width="176" alt="Snow effect on the LED panel"> |
| **Tesseract** | **Spiro** | **Life** | **Snow** |
| <img src="assets/gallery/weather.gif" width="176" alt="Weather effect on the LED panel"> | <img src="assets/gallery/clock.gif" width="176" alt="Clock effect on the LED panel"> | <img src="assets/gallery/nyancat.gif" width="176" alt="Nyancat effect on the LED panel"> | <img src="assets/gallery/pacman.gif" width="176" alt="Pacman effect on the LED panel"> |
| **Weather** | **Clock** | **Nyancat** | **Pacman** |

### In the browser

Every effect card has a small animated LED panel that hints at its kind of light show:

<img src="assets/ui-cards.gif" alt="A row of effect cards in the web UI, each with a small animated LED panel">

<a href="assets/ui-light.png"><img src="assets/ui-light.png" width="640" alt="The web UI in light mode"></a>

To refresh the panel clips: `node tools/gallery/capture.mjs <board-ip> <dir> <index-to-restore> 61:snow …`, then
`MAXMS=3000 COLORS=64 python3 tools/gallery/frames_to_gif.py <dir>/snow assets/gallery/snow.gif`.

## Build, deploy and run locally

### What you need

On a Mac with [Homebrew](https://brew.sh):

```bash
brew install platformio node gh    # pio (build tool), Node 22 for the web UI, GitHub CLI (releases only)
```

PlatformIO here is just the `pio` command line tool; `make` wraps it. The first build downloads the pinned ESP32
platform, toolchain and libraries into `~/.platformio` and `.pio/`, which takes a few minutes. The VS Code PlatformIO
extension isn't used. For code completion, run `make ide` (writes `compile_commands.json`) and use clangd.

### First-time setup

```bash
git clone https://github.com/todddube/NightDriverStrip.git
cd NightDriverStrip
cp include/secrets.example.h include/secrets.h   # put your Wi-Fi name and password in it (git-ignored)
make doctor                                      # checks tools, config, the board, git, backups and CI
```

### Build

```bash
make build      # = pio run -e mesmerizer
```

One build makes everything: `tools/build/bake_site.py` runs `npm install` and `npm run build` in `site/`, and the web
UI is embedded in the firmware image. There is no separate filesystem upload. Output lands in `.pio/build/mesmerizer/`
(`firmware.bin`, and `merged_image.bin` for a full USB flash). `make check` runs the whole pre-commit gate: dependency
guard, lint, UI tests and the firmware build.

### Deploy to the board

| How | Command | When |
|---|---|---|
| USB serial | `make usb` | The very first flash, or a board that won't boot. Then `make monitor` for the serial log |
| Wi-Fi (OTA) | `make ota` | Everyday updates. Uploads to `mesmerizer.local`; settings and Wi-Fi are kept |
| A published release, no build | `make ota-release TAG=v2026.12.05` | Downloads a [GitHub Release](https://github.com/todddube/NightDriverStrip/releases), checks its SHA-256, flashes it over Wi-Fi |

Take a settings backup first (`make backup-device`; see [docs/BACKUP.md](docs/BACKUP.md)). The board is reached as
`mesmerizer.local`, so DHCP address changes don't matter. To use an IP address or another board, copy
`devices.example.ini` to `devices.local.ini` (git-ignored) and set `upload_port` there.

### Run the web UI locally

```bash
make ui         # = cd site && npm start
```

That serves the UI with live reload at <http://localhost:9000>, talking to the real board. To point it at another
address, copy `site/.env.example` to `site/.env.local` and set `VITE_DEVICE_IP`. The dev page also has a Deploy card that
builds and uploads the firmware for you. UI-only commands: `make ui-build`, `make lint`, `make test`; more in
[site/README.md](site/README.md).

Once the board is running, its own UI is at <http://mesmerizer.local>, and `make status` and `make effects` show what
it is doing from the terminal.

## Everyday commands

Run `make` to see them all.

| I want to… | Command |
|---|---|
| Check that everything is healthy | `make doctor` |
| Build and flash over Wi-Fi | `make ota` |
| See what's on the board | `make status`, `make effects` |
| Work on the web UI with live reload | `make ui`, then open <http://localhost:9000> |
| Run the checks before committing | `make check` (dependency guard, lint, tests, firmware build) |
| Publish a version | `make publish` (GitHub builds it into a [Release](https://github.com/todddube/NightDriverStrip/releases)) |
| Install a published version | `make ota-release TAG=v2026.12.05` (no local build; keeps settings and Wi-Fi) |
| Back up the settings | `make backup-device`, and restore with `make restore-device FILE=… APPLY=1` |
| Back up everything, bit for bit (USB) | `make flash-dump PORT=/dev/cu.usbserial-…01 BAUD=230400` |
| Recover a board that won't boot (USB) | `make flash-restore IMAGE=…`, or `make recover IMAGE=…-full.bin` |
| Watch the serial log (USB) | `make monitor` |
| Measure performance per effect | `python3 tools/bench.py` |

## My board

| | |
|---|---|
| Board | Mesmerizer: ESP32-D0WD-V3 (2 cores, 240 MHz), 8 MB flash, 4 MB PSRAM |
| Display | 64×32 HUB75 RGB matrix, 2048 LEDs |
| Audio | On-board microphone, VU meter |
| Address | <http://mesmerizer.local> (mDNS; the DHCP address moves) |
| Settings | ZIP 0xxxx (kept private; set on the device), `America/New_York`, 12-hour clock, °F, 4.5 W power limit, a new effect every 60 s |
| Typical load | 20–60 fps depending on the effect, about 95 KB heap free |

Another physical board can get its own section in a git-ignored `devices.local.ini` (see `devices.example.ini`).

## How the repository is organized

| Path | What's there |
|---|---|
| `src/`, `include/` | Firmware: boot and tasks (`main.cpp`), effect rotation and persistence (`effectmanager.*`), web server and API (`webserver.*`), Wi-Fi/OTA/NTP (`network.cpp`) |
| `include/effects/matrix/` | The matrix effects, one header each; registered in `src/effects.cpp` |
| `site/` | The web UI (Preact + Vite), built and embedded into the firmware on every build |
| `tools/` | Scripts run by hand or by `make`: `doctor.py`, `device_backup.py`, `bench.py`, `macro_snapshot.py`, `nightdriver_client.py` |
| `tools/gallery/` | Records the README's LED clips from the board and turns them into GIFs |
| `tools/build/` | Scripts PlatformIO runs during a build (build timestamp, UI bake, merged image) |
| `config/` | Flash partition table and time zone data |
| `assets/` | Images and GIFs embedded in the firmware (weather icons, animations); README screenshots, and the gallery clips in `assets/gallery/` |
| `extras/` | The 3D-printable Mesmerizer stand, and PC scripts that stream frames and audio to the board |
| `docs/` | Status, plan, backups, API and architecture notes; `docs/archive/` holds history |
| `.github/workflows/` | CI on every push, and the release build |

## Status and roadmap

Where things stand right now, and what's next, is in **[docs/STATUS.md](docs/STATUS.md)**. The phases behind it:

| Phase | What | State |
|---|---|---|
| 0 · Safety | Pinned dependencies; fixed the bad-input reboot, the 4-second blackout between effects, a leaking live preview and a stuck rotation | Done |
| 1 · Make it mine | Split from the original project, one board target, `make`, lean CI, docs reorganized | Done |
| 2 · Firmware hardening | Effect-list lock, merged and crash-safe settings, real API errors, thread-safe network effects | Done, running on the board |
| 3 · Restructure | New web UI, dead code removed (~5.6k lines, proven unchanged), stable effect ids, fast mDNS, PSRAM tuning, `make doctor`, GitHub releases | Done (owner decisions open) |

The full review that started all this, with findings down to the file and line, is in [docs/PLAN.md](docs/PLAN.md).

## Documentation

- [docs/STATUS.md](docs/STATUS.md): where things stand and what's next
- [docs/OWNER_TODO.md](docs/OWNER_TODO.md): things only I can do (hardware checks, decisions)
- [docs/BACKUP.md](docs/BACKUP.md): backup layers and how to restore each one
- [docs/REST_API.md](docs/REST_API.md): the board's HTTP and WebSocket API
- [docs/UPSTREAM_REVIEW.md](docs/UPSTREAM_REVIEW.md): what Dave's repository changed after the split, and what was taken
- [docs/CODEBASE_INTRO.md](docs/CODEBASE_INTRO.md): a tour of the firmware's architecture
- [docs/PLAN.md](docs/PLAN.md): the original whole-repository review and phased plan
- [docs/CODE_STYLE.md](docs/CODE_STYLE.md): code style (Dave's principles plus this project's conventions)
- [site/README.md](site/README.md): the web UI
- [CLAUDE.md](CLAUDE.md): source map and conventions
- [docs/archive/](docs/archive/): Dave's original README and contributing guide, and the earlier UI review log

## Thank you, Dave

<img src="assets/NightDriverLogo-small.png" width="260" alt="NightDriver logo" align="right" />

I discovered NightDriverStrip through **Dave's Garage**, Dave Plummer's YouTube channel, and it pulled me back into
programming after years away from it. Dave has this rare gift for making complex systems feel approachable and genuinely
fun — watching him build and explain software reignited something in me that had gone quiet. This project became the
catalyst for my resurgence as a hobbyist programmer, and I owe that entirely to Dave's enthusiasm and generosity in
sharing his work with the world.

A few things worth knowing about the man whose code this started as. Dave spent years as an engineer at Microsoft in
the MS-DOS and Windows days. He wrote **Windows Task Manager**, ported **Space Cadet Pinball** to Windows NT, and wrote the
ZIP support that became Windows' built-in compressed folders. These days he runs
**[Dave's Garage](https://www.youtube.com/@DavesGarage)**, where he takes things apart, builds things, and explains how
computers really work with more good humor than anyone has a right to. He's also written openly about being autistic, in
*Secrets of the Autistic Millionaire*. He designed the Mesmerizer this firmware runs on, and he gave NightDriverStrip to
everyone, free and open source.

He's a genuinely cool dude, and generous with what he knows. If you haven't watched his channel, go do that.

- The original project: **[PlummersSoftwareLLC/NightDriverStrip](https://github.com/PlummersSoftwareLLC/NightDriverStrip)**.
  It supports many more boards (LED strips, fans, umbrellas, lanterns, spectrum analyzers) and has a browser-based
  installer. If you're starting out, start there.
- Thanks also to the [NightDriverStrip contributors](https://github.com/PlummersSoftwareLLC/NightDriverStrip/graphs/contributors),
  whose effects and fixes are in this code too.
- Dave's original README is preserved in [docs/archive/ORIGINAL_README.md](docs/archive/ORIGINAL_README.md).

**Thank you, Dave.** Seriously.

This repository split from the original in December 2026 (tag `upstream-cut-2026-12` marks the last shared commit). It's
maintained independently for my own hardware, and changes here aren't sent back to the original project.

## License

GPL-3.0, the same as the original: see [COPYING.txt](COPYING.txt). NightDriverStrip is copyright Plummer's Software LLC
and its contributors. The changes in this repository are released under the same license.
