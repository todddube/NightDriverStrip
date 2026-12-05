# Owner To-Do

Things that need the owner: GitHub settings, hardware, local machine setup, or decisions.
Everything else is tracked in [PLAN.md](PLAN.md). Tick items off here when done.

_Last updated 2026-12-05._

## Now

- [x] **Left the fork network** (2026-12-05). GitHub reports `fork: false` with no parent; CI, Releases and the
      workflows are intact.
- [x] **CI on push:** working. Commit `a12c7521` (2026-12-05) started CI by itself and passed. Pushes that only touch
      `*.md` files are skipped on purpose (`paths-ignore`).
- [x] **Bit-exact backup first (USB):** done 2026-12-04, `make flash-dump PORT=/dev/cu.usbserial-21201 BAUD=230400`
      (verified; see [BACKUP.md](BACKUP.md)).
- [x] **Flashed** 2026-12-04 16:52 (`e7282756`, build `Dec 04 2026 16:50:03`).
  - Automated checks passed: settings and effect list identical to the pre-flash snapshot, 404/400 responses, bad
    brightness ignored without a reboot, UI loads from the device with "firmware up to date" (details in STATUS.md).
- [ ] **Remaining board checks (need eyes on the panel):**
  - Effect changes **fade over about 2 s**. Before, the panel went black for about 4 s.
  - After a reboot, the board resumes on the same effect.
  - At power-on, the panel's 20 s splash scrolls "github.com/todddube/NightDriverStrip - Thank you, Dave Plummer!"
    under the logo (only its last second was captured remotely, because Wi-Fi comes up late in the splash).
  - Next/Previous, enable/disable, drag-reorder and the settings dialog still work. These now go through the new lock.
  - Weather, Stocks and Subs still draw, and changing their settings doesn't hang the panel.
  - **Reboot Device** from the menu restarts cleanly (it now runs on its own task).
  - If anything is wrong, run `make monitor` and save the output; `make usb` + `make recover` are the fallback.
- [ ] **Save a known-good image** once the board looks right: `make release`. This copies the images to
      `releases/<tag>/` (git-ignored), and `make recover IMAGE=...` can restore them over USB.
- [x] **Delete the old build cache** (8.8 GB `.pio/build_cache`). Done 2026-12-05; the cache lives in
      `~/.cache/nightdriverstrip-pio`.

## Decisions for Phase 2 (answer in chat or edit here)

These subsystems are compiled into the Mesmerizer build. Each one costs RAM, a task and/or an open port. Which do
you use?

| Subsystem | What it does | Default if unanswered |
|-----------|--------------|-----------------------|
| IR remote (`ENABLE_REMOTE`, pin 39) | Change effects and colors with the IR remote | Keep |
| Incoming frames socket (`INCOMING_WIFI_ENABLED`, port 49152) | Shows frames streamed from a PC (`extras/frame-senders/videoserver`, `audioserver`) | Keep (until you say otherwise) |
| ColorData server (port 12000) | Streams the current frame to a PC viewer | Keep |
| Telnet debug console (port 23) | Unauthenticated `cat`/`reboot`/`clearsettings` on the LAN | Keep, flagged as a risk |
| Improv serial | Wi-Fi setup over USB serial from a browser | Keep |
| Stocks / Subscribers / Weather effects | Network effects (Weather needs an OpenWeather key) | Keep |

## Decisions added 2026-12-05

- [ ] **Panel refresh vs. CPU.** The panel refreshes at **60 Hz**; the config asks for 180, but SmartMatrix lowers it to
      fit its calculation budget (`setMaxCalculationCpuPercentage(95)`, `hub75gfx.cpp`). Does it flicker to your eye or
      on camera? If not, nothing to do. If you'd rather have CPU back, the calc budget can go down (refresh drops); if
      you'd rather have less flicker, `MATRIX_CALC_DIVIDER` can be tried. Either needs your eyes on the panel.
- [ ] **Effect categories.** The web UI groups effects by keywords in their names (`site/src/util/categories.js`).
      The plan was to have the firmware report a category per effect. Only worth doing if you want to choose the
      groups yourself; otherwise the keyword grouping stays.

## Optional

- [ ] **VS Code with clangd** instead of the PlatformIO extension:
  1. Install *clangd* (`llvm-vs-code-extensions.vscode-clangd`).
  2. Disable C/C++ IntelliSense, or uninstall `cpptools` and the PlatformIO IDE extension.
  3. Add `"clangd.arguments": ["--query-driver=**/xtensa-esp32-elf-*"]` to your settings.
  4. Run `make ide`.
- [ ] **OTA password:** add `-DOTA_PASSWORD=\"…\"` and `upload_flags = --auth=…` in a git-ignored `devices.local.ini`
      (see `devices.example.ini`).
- [ ] **DHCP reservation** for the board on the router. With mDNS this is no longer required.

## Deferred

- [x] **Move the repo out of iCloud-synced `~/Documents`.** Done 2026-12-05: it now lives at `~/Github/NightDriverStrip`,
      and `.pio` was cleared and rebuilt from scratch.
