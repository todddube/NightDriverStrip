# Owner To-Do

Things that need the owner: GitHub settings, hardware, local machine setup, or decisions.
Everything else is tracked in [PLAN.md](PLAN.md). Tick items off here when done.

_Last updated 2026-12-04._

## Now

- [ ] **Remove the GitHub "forked from" link** (web UI only; GitHub has no API for it, and it is permanent):
  1. Open <https://github.com/todddube/NightDriverStrip/settings>.
  2. In **Danger Zone** at the bottom, click **Leave fork network**.
  3. Type `todddube/NightDriverStrip` to confirm.
  - Eligibility checked 2026-12-05: public, 51 MB, no child forks, 0 stars, 0 issues.
  - Kept: all commits, tags, branches, Actions settings and secrets.
  - Lost: the 3 closed Dependabot pull requests and the "forked from" banner.
  - Done locally already: the `upstream` remote was removed, and the docs no longer describe this as a fork.
  - Then tell Claude, who will confirm with `gh api repos/todddube/NightDriverStrip --jq .fork` (should be `false`) and
    retest CI on push (forks restrict push-triggered workflows, so this may also fix the next item).
- [ ] **Turn on CI for pushes.** The `CI` workflow runs when started by hand (Actions → CI → *Run workflow*, or
      `gh workflow run CI.yml -R todddube/NightDriverStrip`), but has never started on a push.
  - Try "Leave fork network" first (above).
  - If pushes still don't trigger it, open <https://github.com/todddube/NightDriverStrip/actions> and enable workflows
    if a banner says they are disabled.
  - Then check *Settings → Actions → General*: "Allow all actions" is already set.
  - Verify with any non-docs push. The run should appear without a manual trigger.
  - Status 2026-12-04: GitHub records the pushes (activity API) but creates no runs. Disabling and re-enabling the
    workflow through the API did **not** help (later code pushes still started nothing), so this needs the web UI.
  - Also on 2026-12-04: the only failed run (the Node 22 test glob) is fixed. Dependabot PR #3 (vite 8.0.16) was
    closed as superseded (main has 8.3.5). Dependabot alerts: 0. Issues are disabled on this repo.
- [x] **Bit-exact backup first (USB):** done 2026-12-04, `make flash-dump PORT=/dev/cu.usbserial-21201 BAUD=230400`
      (verified; see [BACKUP.md](BACKUP.md)).
- [x] **Flashed** 2026-12-04 16:52 (`e7282756`, build `Dec 04 2026 16:50:03`).
  - Automated checks passed: settings and effect list identical to the pre-flash snapshot, 404/400 responses, bad
    brightness ignored without a reboot, UI loads from the device with "firmware up to date" (details in STATUS.md).
- [ ] **Remaining board checks (need eyes on the panel):**
  - Effect changes **fade over about 2 s**. Before, the panel went black for about 4 s.
  - After a reboot, the board resumes on the same effect.
  - Next/Previous, enable/disable, drag-reorder and the settings dialog still work. These now go through the new lock.
  - Weather, Stocks and Subs still draw, and changing their settings doesn't hang the panel.
  - **Reboot Device** from the menu restarts cleanly (it now runs on its own task).
  - If anything is wrong, run `make monitor` and save the output; `make usb` + `make recover` are the fallback.
- [ ] **Save a known-good image** once the board looks right: `make release`. This copies the images to
      `releases/<tag>/` (git-ignored), and `make recover IMAGE=...` can restore them over USB.
- [ ] **Delete the old build cache:** `rm -rf .pio/build_cache` (8.8 GB). The cache now lives in
      `~/.cache/nightdriverstrip-pio`.

## Decisions for Phase 2 (answer in chat or edit here)

These subsystems are compiled into the Mesmerizer build. Each one costs RAM, a task and/or an open port. Which do
you use?

| Subsystem | What it does | Default if unanswered |
|-----------|--------------|-----------------------|
| IR remote (`ENABLE_REMOTE`, pin 39) | Change effects and colors with the IR remote | Keep |
| Incoming frames socket (`INCOMING_WIFI_ENABLED`, port 49152) | Shows frames streamed from a PC (`samples/videoserver`, `audioserver`) | Keep (until you say otherwise) |
| ColorData server (port 12000) | Streams the current frame to a PC viewer | Keep |
| Telnet debug console (port 23) | Unauthenticated `cat`/`reboot`/`clearsettings` on the LAN | Keep, flagged as a risk |
| Improv serial | Wi-Fi setup over USB serial from a browser | Keep |
| Stocks / Subscribers / Weather effects | Network effects (Weather needs an OpenWeather key) | Keep |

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

- [ ] **Move the repo out of iCloud-synced `~/Documents`** (e.g. to `~/Code`, then `rm -rf .pio site/node_modules` and
      rebuild). iCloud creates "` 2`" duplicate files in `.pio` and `node_modules`, and uploads gigabytes of build
      output. Deferred by the owner on 2026-12-04.
