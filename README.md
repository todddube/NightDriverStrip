# Todd Dube's Fork of NightDriverStrip <!-- omit in toc -->

> **This is a personal fork** of [Dave Plummer's NightDriverStrip](https://github.com/PlummersSoftwareLLC/NightDriverStrip).
> Dave's original README begins below the divider.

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

| Task | Command / location |
|------|--------------------|
| Build | `pio run -e mesmerizer` |
| Flash firmware over Wi-Fi (OTA) | `pio run -e mesmerizer --target upload`. `[env:mesmerizer]` in `platformio.ini` sets `upload_protocol = espota` and `upload_port = mesmerizer.local`. Override per device in a git-ignored `devices.local.ini` (see `devices.example.ini`) |
| Flash over USB (first flash / recovery) | `pio run -e mesmerizer_usb --target upload` |
| Update web UI | The UI is embedded in the firmware: every `pio run` rebuilds it (`tools/bake_site.py`), so just run the OTA upload above. No filesystem upload needed |
| UI dev server against the live board | `cd site && npm start`, then open http://localhost:9000. The UI calls the address in `VITE_DEVICE_IP` (default `mesmerizer.local`) directly |
| Live stats | `curl http://mesmerizer.local/statistics` |
| Settings / effect list | `curl http://mesmerizer.local/settings`, `curl http://mesmerizer.local/effects` (see [REST_API.md](REST_API.md)) |

> Everything uses the mDNS name `mesmerizer.local`, so a DHCP address change needs no edits. If mDNS isn't available, put the IP in `devices.local.ini` (`upload_port`) and `site/.env.local` (`VITE_DEVICE_IP`). A DHCP reservation on the router also works.

## My Additions to This Fork

This fork is built on top of Dave's upstream codebase with personal customizations targeting the **Mesmerizer** (64×32 HUB75 LED matrix). My changes include:

### New LED Effects (`PatternSM*`)

Effects live in `include/effects/matrix/` and follow the `PatternSM` naming convention. Only **Snow** was written in this fork; the rest of the table are `PatternSM*` effects that ship in the upstream tree and are registered on the Mesmerizer:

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

The web UI (`site/`, Preact + Vite) has been redesigned: effect categories and search, grid/list/category views, drag-to-reorder, enabled/disabled sections, system/light/dark theme, firmware version display, and a dev banner (on localhost) that can build and upload from the browser. See `CLAUDE.md` for the source map, `REVIEW.md` for the UI review history and `FORK_PLAN.md` for the current plan.

### Weather Integration

Updated weather effect with improved data handling.

## Fork Direction & Roadmap

As of **December 2026** this fork **no longer tracks upstream**. It is being reshaped into a Mesmerizer-first project for my own hardware, and changes are not intended to go back upstream. The `upstream` remote is kept only for cherry-picking individual fixes by SHA.

| Decision | Choice |
|----------|--------|
| Upstream | Cut loose after cherry-picking a short list of Mesmerizer-relevant fixes; the cut point gets the tag `upstream-cut-2026-12` |
| Hardware | `mesmerizer` is the primary target. More boards may be added later as small per-device envs (git-ignored `devices.local.ini`) |
| Platform | Stay on `espressif32 @ 6.13.0` + SmartMatrix for now. The upstream move to pioarduino (Arduino core 3.x) + HUB75-DMA is deferred, and will be done deliberately rather than through a merge |
| Dependencies | Platform and libraries are **pinned exactly** in `platformio.ini` (FastLED 3.10.4+ breaks the build) |
| Tooling | `pio` CLI + a task runner, with clangd for IDE support. The VS Code PlatformIO extension is optional |

The full review and phased plan live in **[FORK_PLAN.md](FORK_PLAN.md)**, which covers the firmware, web UI, build/CI, upstream cherry-picks and admin workflow, with findings referenced by `file:line`. Earlier web-UI review passes are tracked in [REVIEW.md](REVIEW.md).

| Phase | Scope | Status |
|-------|-------|--------|
| 0 · Safety | Pin deps; fix the reboot-on-bad-input crash, the effect fader, the live-preview socket leak and the interval-clear bug; confirmations on destructive resets; move the repo out of iCloud | Code done (Dec 2026); repo move pending |
| 1 · Cut & slim | Upstream cherry-picks, slim `platformio.ini`, generated `build_timestamp.h`, lean CI, remove web-installer and other unused tooling | Next |
| 2 · Firmware hardening | Effect commands through one queue on the draw task, name-keyed atomic persistence, honest HTTP status codes, thread-safe network effects | Planned |
| 3 · Restructure | Board-profile header, dead-code removal, firmware-supplied effect metadata and settings schema, UI restructure and tests | Planned |

> **Known issue until Phase 2:** saved effect settings (`effects.cfg`) are discarded whenever the *set* of registered effects changes, even when an effect is appended at the end. Flashing a build with added or removed effects resets effect order, enabled flags and per-effect settings.

---

# NightDriverStrip <!-- omit in toc -->

- **Mesmerizer kits**, as demonstrated in [this video](https://youtu.be/COJnlehBcKw) and featured in the background of many other Dave's Garage videos, are now [available for sale on eBay](https://www.ebay.com/itm/335801442651)! (If that listing expires before we update the link, check out [Dave's listings](https://www.ebay.com/sch/i.html?_dkr=1&iconV2Request=true&_blrs=recall_filtering&_ssn=davepl&_oac=1); if the kits are available then the listing will be there.)
- We are searching for **talented React and C++ developers** to help out on this project.  Check out the code and if you're interested, contact <davepl@davepl.com>.

&nbsp;

![CI](https://github.com/PlummersSoftwareLLC/NightDriverStrip/actions/workflows/CI.yml/badge.svg) ![Release Web Installer build and deploy](https://github.com/PlummersSoftwareLLC/NightDriverStrip/actions/workflows/release.yml/badge.svg)

<!-- markdownlint-disable MD033 /no-inline-html -->
<img src="assets/NightDriverLogo-small.png" width="400" alt="NightDriver logo" />

<!-- markdownlint-disable-next-line MD036 /no-emphasis-as-heading -->
_Davepl, 9/19/2021_

- See [Discussions](http://github.com/PlummersSoftwareLLC/NightDriverStrip/discussions) for questions and comments.
- See source code and [COPYING.txt](COPYING.txt) for detailed technical and licensing information including versions.

## Table of Contents <!-- omit in toc -->

- [What NightDriverStrip is](#what-nightdriverstrip-is)
- [Project Overview](#project-overview)
- [Key Features](#key-features)
- [Using the Web Installer](#using-the-web-installer)
  - [Introduction](#introduction)
  - [(Re)flashing your device with the Web Installer](#reflashing-your-device-with-the-web-installer)
  - [Reconfiguring WiFi using the Web Installer](#reconfiguring-wifi-using-the-web-installer)
- [Beyond the Web Installer](#beyond-the-web-installer)
- [Device web UI and API](#device-web-ui-and-api)
- [Getting started with the source code](#getting-started-with-the-source-code)
- [Wifi setup](#wifi-setup)
- [Feature defines](#feature-defines)
- [Adding new effects](#adding-new-effects)
- [Notes on JSON persistence](#notes-on-json-persistence)
- [Resetting the effect list](#resetting-the-effect-list)
- [Fetching things from the Internet](#fetching-things-from-the-internet)
- [Build pointers](#build-pointers)
  - [Build tools](#build-tools)
  - [Build commands](#build-commands)
- [File system](#file-system)
- [Tools](#tools)
- [COM port problems](#com-port-problems)
- [Bonus exercise](#bonus-exercise)
- [Super Bonus Exercise](#super-bonus-exercise)
- [Sample parts (Plummer's Software LLC Amazon affiliate links)](#sample-parts-plummers-software-llc-amazon-affiliate-links)
- [Contributing, and the BlinkenPerBit metric](#contributing-and-the-blinkenperbit-metric)
- [Time it takes to build this project](#time-it-takes-to-build-this-project)
- [Old Build times, no longer relevant with current platformio, just historical curiosity](#old-build-times-no-longer-relevant-with-current-platformio-just-historical-curiosity)

## What NightDriverStrip is

NightDriverStrip is a source code package for building a flash program that you upload to the [ESP32 microcontroller](https://en.wikipedia.org/wiki/ESP32). It can drive up to 8 channels of WS2812B style LEDs connected to the chip pins and display fancy colors and patterns and designs on them. There are numerous effects built in that can be configured to be shown on the LED strip, including audio/music/beat-reactive effects for modules equipped with a microphone. It can also optionally receive color data for the LEDs in a simple LZ-compressed (or non-compressed) format over a TCP/IP socket that is opened by default on port 49152. The ESP32 keeps its clock in sync using NTP.

NightDriver can drive both WS2812B style strips and HUB75 style matrices.

More recently, a web installer has been added to the project with which most of the NightDriver projects can be flashed on supported devices, using nothing but a web browser. Please refer to the next section if this is how you'd like to get started.

## Project Overview

- It's an open-source project for controlling LED strips/matrices and doing cool effects on them
- Uses WiFi for remote control and data reception.
- Supports audio reactive effects.
- Includes a web server and telnet debug server.

## Key Features

- Multiple LED control methods (WS2812B, HUB75, etc.)
- WiFi connectivity for remote control and data
- Audio analysis for sound-reactive effects
- OTA (Over-The-Air) updates
- Debug console accessible via telnet and serial
- Display support (OLED, TFT, LCD) for status information
- NTP time synchronization so effects can span multiple ESP32s in sync
- Configurable via web interface that runs on the ESP32

## Using the Web Installer

### Introduction

A web application has been made available that can be used to install the majority of NightDriver projects on supported devices. This will allow you to quickly flash a project on your ESP32 device, have it connect to WiFi and start using it without immediately having to work with the source code.

Note that the installer requires a browser that supports Web Serial. At the time of writing, browsers that include such support are recent versions of Chrome, Edge and Opera.

### (Re)flashing your device with the Web Installer

Please follow these steps to flash and, if supported, set up WiFi on your device:

1. Connect your device to your computer with a USB cable.

2. Navigate to the following URL in your browser: <https://plummerssoftwarellc.github.io/NightDriverStrip>. It should then show a screen that looks like this:
   ![Installer start screen](assets/installer-start.png)

3. Select your device (like "M5StickC Plus") from the drop-down list. A second drop-down with supported projects on that device will then appear.

4. Select the project you want to flash in the second drop-down. When you do, a CONNECT button will appear below it. Note that each project's label includes an indication of the key features enabled in the build in question. The legend for each of the feature letters is shown below the project drop-down.

5. Click the CONNECT button. A dialog will apear asking you to select a serial port. Depending on your system, it may show only one or a list of them. In case multiple are shown, it'll generally be the one plainly called "USB Serial Port (COMn)". Select the correct port and click Connect.

6. A new dialog will show. One of the options it offers is "INSTALL &lt;project&gt; FOR &lt;device&gt;". Click that option.

7. A dialog will show asking you if you want to erase the device. Check the box if this is the first time you flash NightDriverStrip onto your device, or you want to flash a clean install. This will reset all settings to their defaults. Note that the WiFi configuration will be cleared whether you choose to erase or not. Click NEXT.

8. You will now be asked to confirm you want to flash the device. Click INSTALL.

9. A dialog will appear showing you the progress of the installation. Usually, this will take about 2 minutes. When flashing has completed, click NEXT.

10. At this point, four things can happen:
    - The device reboots, and a dialog is shown to ask for WiFi connection  information. In this case you can skip to point 11.
    - The device reboots and it supports WiFi, but the dialog to enter WiFi connection information is not shown. In this case, click on "LOGS & CONSOLE" and check that logging information is shown - please allow a few seconds for the first lines to appear. If and when they do, click BACK. You should now see an option to "CONNECT TO WI-FI". If so, click that option and skip to point 11.
    - The device does not reboot, or the "CONNECT TO WI-FI" option is still not shown while WiFi is supported. In that case, power cycle or reset your device, and give it a few seconds to boot. Then reload your browser window and reconnect to your device by following steps 3 to 5 in these instructions, with the device connected to your computer with the USB cable. The "CONNECT TO WI-FI" option should now either be available, or appear when you open the "LOGS & CONSOLE" window until log lines appear, and then back out of it. Click the "CONNECT TO WI-FI" option when it shows.
    - None of the above. In that case, please open an issue to let us know what you're experiencing.

    If your device does not support WiFi you can skip to point 12.

11. In the WiFi connection information dialog, select or enter your SSID and password. Click CONNECT. In some cases, the WiFi connection dialog appears again after a successful connection was actually made. In that case, click SKIP. It is also possible that a time-out is reported while WiFi has actually successfully connected. In that case, click BACK.

12. Now, a dialog will appear that will show the details of the project you flashed. It will also provide options to flash again and show the device's logs & console. Furthermore, if your device supports WiFi then options will be available to visit the device's web application (provided the on-device web server is also enabled) or change the WiFi settings. Note that if you flashed a device image that includes the web server/web application, it may take a minute or so to come up after the connection to the WiFi network has been made.

### Reconfiguring WiFi using the Web Installer

If you want to change the WiFi configuration on an already flashed device, use the following steps:

1. Connect your device to your computer with a USB cable.

2. Navigate to the following URL in your browser: <https://plummerssoftwarellc.github.io/NightDriverStrip>.

3. Select your device (like "M5StickC Plus") from the drop-down list. A second drop-down with supported projects on that device will then appear.

4. Select the project you flashed earlier, in the second drop-down. When you do, a CONNECT button will appear below it.

5. Click the CONNECT button. A dialog will apear asking you to select a serial port. Depending on your system, it may show only one or a list of them. In case multiple are shown, it'll generally be the one plainly called "USB Serial Port (COMn)". Select the correct port and click Connect.

6. A new dialog will show. If it does not yet show the "CONNECT TO WI-FI" or "CHANGE WI-FI" options, open the "LOGS & CONSOLE" window, and wait until log lines appear. Then close the window by clicking BACK.
   When the "CONNECT TO WI-FI" or "CHANGE WI-FI" option is shown, click it.

7. In the WiFi connection information dialog, select or enter your SSID and password. Click CONNECT. In some cases, the WiFi connection dialog appears again after a successful connection was actually made. In that case, click SKIP. It is also possible that a time-out is reported while WiFi has actually successfully connected. In that case, click BACK.

## Beyond the Web Installer

The images included in the installer are built using the current state of the source code in this repository. If there's anything you'd like to change in (the configuration of) the project you want to use, then it is time to move to the next stage.

As the next stage will quite quickly require some knowledge of the structure of the application that is NightDriverStrip, this may be a good time to read the [Introduction to the NightDriverStrip codebase](./CODEBASE_INTRO.md).

## Device web UI and API

On devices with WiFi, NightDriverStrip can start a webserver that hosts the web UI that is part of the project. It can be used to view and change what effect is running, and get live performance statistics of the device.

When the device is started with the webserver enabled, the web UI can be accessed by opening a web browser and typing the IP address of your device in the address bar. Once loaded, the icons at the left of the screen can be used to toggle views within the UI on and off.

More information about the web UI can be found [in its own README.md](site/README.md).

Besides the web UI, the webserver also publishes a REST-like API. Amongst others, a range of configuration settings can be read and changed using it.
More information about the API is available in [REST_API.md](./REST_API.md).

## Getting started with the source code

I recommend you do the following:

- Copy include/secrets.example.h to include/secrets.h; Set your WiFi SSID and password in include/secrets.h.
- Build the source code. In particular, build the `DEMO` configuration. Some pointers on what's needed to do this can be found [below](#build-pointers).
- Upload the resultant binary to the ESP32
- Connect the wire associated with LED_PIN0 in your include/globals.h and GND and 5V of a WS2812B strip to the ESP32. For
  example, this will be Pin 5 for ATOMLIGHT, but even for DEMO, may be Pin 32 for M5STICKC, M5STICKCPLUS, or M5STACKCORE2
  or 21 for the LILYGOTDISPLAYS3.
- Provide an adequate power source for the LEDs and ESP32
- Enjoy the pretty lights
- Start enabling features in the `globals.h` or platformio.ini file like WiFi and WebServer. See [Feature Defines](#feature-defines) below.
- Connect to the ESP32's web user interface with a browser to its IP address

## Wifi setup

Ensure your WiFi SSID and password are set in include/secrets.h, which can be created by making a copy of include/secrets.example.h.<br/>
Please do make sure you set them in include/secrets.h, NOT in include/secrets.example.h!

Enable WiFi by setting the ENABLE_WIFI define to 1 in globals.h.

```C++
#define ENABLE_WIFI 1
```

This can also be configured in the platformio.ini file, as described in the [Feature Defines](#feature-defines) section below.

## Feature defines

These defines enable the major features of NightDriverStrip. Define them in platformio.ini's build_flags or in globals.h.
Note: Some defines are board specific, this is noted below.

| Feature Define        | Description                                                        |
| --------------------- | ------------------------------------------------------------------ |
| ENABLE_WIFI           | Connect to WiFi                                                    |
| INCOMING_WIFI_ENABLED | Accepting incoming color data and commands                         |
| ENABLE_WEBSERVER      | Turn on the internal webserver                                     |
| TIME_BEFORE_LOCAL     | How many seconds before the lamp times out and shows local content |
| ENABLE_NTP            | Set the clock from the web                                         |
| ENABLE_OTA            | Accept over the air flash updates. Optionally define `OTA_PASSWORD` (e.g. `-DOTA_PASSWORD=\"secret\"`) to require a password; uploads then need `upload_flags = --auth=secret` |
| COLORDATA_SERVER_ENABLED | Turn on the internal color data server; allows TCP clients to receive updates on what's being displayed on the LEDs that the device is driving. |

| Hardware Specific | Description                                         | Supported Boards             |
| ----------------- | --------------------------------------------------- | ---------------------------- |
| USE_M5DISPLAY     | Enable stats display on built in LCD                | M5Stick-C and M5Stick-C Plus |
| USE_OLED          | Enable stats display on built in OLED               | Heltec Wifi Kit 32           |
| USE_LCD           | Enable stats display on external ILI9341 LCD        | Wrover32                     |
| USE_TFTSPI        | Enable stats display on external TTGO LCD           | esp32dev                     |
| ENABLE_AUDIO      | Listen for audio from the microphone and process it | M5Stick-C and M5Stick-C Plus |
| ENABLE_REMOTE     | IR Remote Control                                   | Requires IR Hardware         |

<!-- markdownlint-disable MD033 -->
The webserver, which can be enabled using ENABLE_WEBSERVER as indicated, comes with a number of capabilities that can themselves be enabled or disabled individually. Each of them comes with a default enabled state that depends on the values of other defines. The defaults can be overridden by setting the defines explicitly. Do note that enabling a feature is only sensible if its prerequisites are met - those are the conditions that enable the feature by default.<br>The following table discusses this.
<!-- markdownlint-enable MD033 -->

| Webserver feature | Description | Enabled by default if... |
| - | - | - |
| ENABLE_WEB_UI | Enable the on-board web UI | ENABLE_WEBSERVER is 1 |
| COLORDATA_WEB_SOCKET_ENABLED | Enable the WebSocket for sending color data to connected web UI clients (browsers); required for the effect preview feature of the web UI | ENABLE_WIFI is 1 and ENABLE_WEBSERVER is 1 and COLORDATA_SERVER_ENABLED is 1 |
| EFFECTS_WEB_SOCKET_ENABLED | Enable the WebSocket for pushing updates to connected web UI clients (browsers) about effects, both activation state and configuration. | ENABLE_WIFI is 1 and ENABLE_WEBSERVER is 1 |

Example in platformio.ini (prefix the flags with `-D`, e.g. `ENABLE_WIFI=1` becomes `-DENABLE_WIFI=1`):

```INI
build_flags = -DENABLE_WIFI=1
```

Example in globals.h:

```C++
#define ENABLE_WIFI 1
```

## Adding new effects

To add new effects, you:

1. Derive from `EffectWithId` (or an existing effect class) and the good stuff happens in the only important function, `Draw()`.
Check out what the built-in effects do, but in short you're basically drawing into an array of CRGB objects that each represent a 24-bit color triplet. Once you're done, the CRGB array is sent to the LEDs and you are asked for the next frame immediately. Your draw method should take somewhere around 30ms, ideally, and should `delay()` to sleep for the balance if it's quicker. You **can** draw repeatedly basically in a busy loop, but its not needed.
2. Add an effect number `#define` for your effect class to `effects.h`. Each effect class needs only one effect number, and please make sure the number you choose is not already used by another effect class! More information about the link between an effect class and its associated effect number can be found in `effects.h`.
3. Add your class to the effect list created in the `LoadEffectFactories()` function in `effects.cpp` (under your build configuration section, like `DEMO`). The `ADD_EFFECT()` macro expects the effect number and type name of your new effect as parameters. Any additional parameters are passed to the effect's constructor when it's created.

There is a global `EffectManager` instance that first creates the effect table from a JSON file on SPIFFS, if present. Then it adds any other effects that are registered in `LoadEffectFactories()` but not included in the JSON file. It then rotates amongst those effects at a rate controlled by `DEFAULT_EFFECT_INTERVAL`. Effects are not notified when they go active or not, they're just asked to draw when needed.

Each channel of LEDs has a `WS281xGFX` instance associated with it. `_GFX[0]` is the `WS281xGFX` associated with `LED_PIN0`, and so on. You can get the LED buffer of Pin0 by calling `_GFX[0]->leds()`, and it will contain `_GFX[0]->GetLEDCount` pixels. You can draw into the buffer without ever touching the raw bytes by calling `fill_solid`, `fill_rainbow`, `setPixel`, and other drawing functions.

The simplest configuration, `DEMO`, assumes you have a single meter strip of 144 LEDs and a power supply connected to your ESP32. It boots up, finds a single `RainbowFillEffect` in the `LoadEffectFactories()` function, and repeatedly calls its `Draw()` method to update the CRGB array before sending it out to the LEDs. If working correctly it should draw a scrolling rainbow palette on your LED strip.

That simplest configuration, called here simply 'DEMO', is provided by a board specific build environment. The list of such environments can be seen by running 'python3 tools/show_envs.py', which would tell the reader that, as of this writing, hardware specific variations of 'DEMO' include:

- demo
- m5demo
- m5plusdemo
- heltecdemo
- heltecv2demo
- heltecv3demo
- lilygo-tdisplay-s3-demo

These [build types](#build-pointers) may be chosen by the '-e' argument
to pio or in a menu option inside the PlatformIO IDE/VS Code.

## Notes on JSON persistence

The effects table is persisted to a JSON file on SPIFFS at regular intervals, to retain the state of effects (and in fact the whole effect list) across reboots. This is largely in preparation for future updates to NightDriverStrip, where the composition of the effect list configuration of individual effects can be changed using the device web application. The API endpoints to facilitate this are already available and ready for use (see [Device web UI and API](#device-web-ui-and-api), below.)

This makes that an override of `SerializeToJSON()` and a corresponding deserializing constructor must be provided for effects that need (or want) to persist more than the properties that are (de)serialized from/to JSON by `EffectWithId` (which derives from `LEDStripEffect`) by default.

Throughout the project, the library used for JSON handling and (de)serialization is [ArduinoJson](https://arduinojson.org/). Among others, this means that `SerializeToJSON()` functions _must_ return `true` _except_ when an ArduinoJson function (like `JsonObject::set()`) returns `false` to indicate it ran out of buffer memory.

To get a better understanding of the specifics related to JSON (de)serialization, you could consider taking a look at the respective tutorials in the ["First contact" section](https://arduinojson.org/v7/doc/#first-contact) of the ArduinoJson documentation.

## Resetting the effect list

For instance during development, the (JSON-persisted) effect list on your board can get out of sync with the effects you add in effects.cpp (in the function `LoadEffectFactories()` specifically) to a point it becomes messy or annoying. If this happens, you can reset the effect list on the board to the default, via the network. For this to work, the board has to be connected to WiFi and the webserver has to be running.

The reset can be done by performing an HTTP form POST to http://&lt;device_IP&gt;/reset with the following fields set: effectsConfig=1 and board=1. On systems with "regular" curl available, the following command should do the trick:

```shell
curl -d "effectsConfig=1&board=1" -X POST http://<device_IP>/reset
```

It's possible that the ability to perform this reset is added in a future update to the web UI.

Furthermore, it's also possible to "ignore" the persisted effect list altogether and always load the standard effects list at startup. Documentation on how to do this is available towards the top of the aforementioned `LoadEffectFactories()` function.

## Fetching things from the Internet

If you develop an effect that requires data to be pulled in from the Internet then you can register a network reader function with the `NetworkReader` class, which is available via the `g_ptrSystem->NetworkReader()` global reference. You can use either the `PatternSubscribers` or `PatternWeather` effects as sources of inspiration.  PatternStocks pulls live (15-min delay) stock quotes from a private server.

## Build pointers

### Build tools

The project can be built using [PlatformIO](https://platformio.org/). There's a [PlatformIO IDE](https://platformio.org/platformio-ide) available, which is built on top of Visual Studio Code. Included in it are the command-line [PlatformIO Core](https://platformio.org/install/cli) tools. They can also be installed on their own if you prefer not using the IDE.

To compile the front-end application (which is part of every PlatformIO build) a recent version of NodeJS with NPM is required. They can be downloaded from the [NodeJS website](https://nodejs.org/en). Instructions for supported ways to install NodeJS are available there as well. Please do read and follow them.

**Note** that installing NodeJS using your operating system's/distribution's default package manager is likely to leave you with a much older NodeJS version than you need.

The web UI uses Vite 8, which needs Node `^20.19` or `>=22.12` (enforced by the `engines` field in `site/package.json`); the current release has been built with Node 26. `tools/bake_site.py` runs `npm ci` only when `site/package-lock.json` is newer than `node_modules`.

For details on working with the frontend application see [site/README.md](./site/README.md).

### Build commands

When either the IDE or Core are installed, NightDriverStrip can be built from a command shell by entering the project/repository directory and issuing the following command:

```ShellConsole
pio run -e demo
```

This will build the `demo` config.

> If you get an error that `pio` is not found, you might need to [add it to your path](https://docs.platformio.org/en/stable/core/installation/shell-commands.html).

To build all available configurations, use the following command (this might take a while):

```ShellConsole
pio run
```

## File system

To build and upload the file system that can be used by effects (although currently none do), you will need to build and upload the SPIFFS image to your board's flash using PlatformIO. You can do this using the platformio user interface, or using the `pio` command line tool:

```ShellConsole
pio run --target buildfs --environment <project name>
pio run --target uploadfs --environment <project name>
```

## Tools

This repository includes a number of scrips to perform various tasks during or after building projects. They are included in the [`tools`](tools) directory. Please note that the scripts expect to be started from the project's main directory. So, using:

```shell
tools/buddybuild.sh
```

Instead of:

```shell
cd tools
./buddybuild.sh
```

## COM port problems

Specifically on the Windows platform, there have been cases where people have experienced problems communicating to the serial port that the ESP32 device is connected to from PlatformIO, usually in the shape of PlatformIO showing messages that the COM port in question doesn't exist where it absolutely did before. This tends to be caused by the COM port being used by another process within PlatformIO (the monitor function being a known cause), or some other application effectively blocking the COM port in question. A confirmed example of the latter is Malwarebytes.

If you experience such difficulties accessing serial ports, the tools in the Sysinternals toolkit (particularly Process Explorer and Portmon, available [from Microsoft](https://learn.microsoft.com/en-us/sysinternals/)) may be helpful towards finding the culprit.

## Bonus exercise

Write something simple to send color data to the socket. The format is very basic: which channel, how many LEDs you're drawing, when to draw it, and the color data itself. You can send uncompressed data with a zero timestamp as long as you send the correct header before your data, which is very simple. Data with a zero timestamp will just be drawn immediately with no buffering.

| BYTES   | FUNCTION  |                                                                               |
| ------- | --------- | ----------------------------------------------------------------------------- |
| 0, 1    | CommandID | _(Set it to 3, which is `WIFI_COMMAND_PIXELDATA64`)_                          |
| 2, 3    | ChannelID | _(Set it to 1 for single channel, though 0 works too for historical reasons)_ |
| 4 - 7   | Length    | _(Number of 24-bit `PIXELS` being set)_                                       |
| 8 - 15  | Seconds   | _(Set it to 0)_                                                               |
| 16 - 24 | Micros    | _(Set it to 0)_                                                               |
| 25+     | RGB       | _(24-bit RGB color data, one per `PIXEL` specified in Length above)_          |

If built with `ENABLE_WIFI` and `INCOMING_WIFI_ENABLED`, if the chip is able to get a WiFi connection and DHCP address it will open a socket on port 49152 and wait for packets formed as described above.

## Super Bonus Exercise

Generate a series of 24 frames per second (or 30 if under 500 LEDs) and set the timestamp to "Now" plus 1/2 a second. Send them to the chip over WiFi and they will be drawn 1/2 second from now in a steady stream as the timestamps you gave each packet come due.

## Sample parts (Plummer's Software LLC Amazon affiliate links)

- BTF-Lighting WS2812B Strip, 144 pixels per meter, white: [Amazon.com](https://amzn.to/3CtZW2g)
- BTF-Lighting WS2812B Strip, 144 pixels per meter, black: [Amazon.com](https://amzn.to/39ljqcO)
- MakerFocus ESP32 Module with 8M Flash (not PSRAM) and built-in blue OLED: [Amazon](https://amzn.to/3ApdF9H)
- M5StickCPlus ESP32 Module with built-in LCD, Mic, buttons, battery, PSRAM, and more: [Amazon.com](https://amzn.to/3CrvCFh)
- 16x16 LED Matrix panels (3 per Spectrum Analyzer) [Amazon.com](https://amzn.to/3ABs5DK)
- Infinity Mirror for use with the MAGICMIRROR config: [Amazon.com](https://amzn.to/3lEZo2D)
- Super-handy breakout board for ESP32-DevKitC: [Amazon.com](https://amzn.to/3nKX7Wt)

Full Disclosure: As an Amazon Associate, PlummersSoftwareLLC earns commission from qualifying purchases. It's not added to the purchase price, and does not increase your cost at all. Plus, all 2021 profits from the Dave's Garage Channel, which includes these sales, will go to the UW Autism Center.

## Contributing, and the BlinkenPerBit metric

Rather than produce a complex set of guidelines, here's what I hope open-source collaboration will bring to the project: that folks will add important features and fix defects and shortcomings in the code. When they're adding features, they'll do it in a way consistent with the way things are done in the existing code. They resist the urge to rearchitect and rewrite everything in their own image and instead put their efforts towards maximizing functional improvement while reducing source code thrash and change.

Let's consider the inconsistent naming, which should be fixed. Some is camelCase, some is pszHungarian, and so on, depending on the source. I'd prefer it were all updated to a single standard TBD. Until the TBD is determined, I lean towards [the Win32 standard](https://docs.microsoft.com/en-us/windows/win32/stg/coding-style-conventions?redirectedfrom=MSDN).

When working in a function, work in the style of the function. When working on a class, work in the style of the class. When working on a file, work in the style of the file. If those are inconsistent, do whatever minimizes changes. Stylistic changes should only be introduced after discussion in the group, and generally should entain owning that style change across the entire project.

Next, let's consider `#define`s to control the build. There may be better and more elegant ways of doing things. There could be entire configuration platforms. But I'd prefer to keep it simple. And I define simplest to be "the least that an experienced C++ programmer needs to learn before being constructive with the code in question". I don't want to learn a new class library if I can avoid it!

A lifetime of coding has taught me to err on the side of simplicity, so please don't introduce variadic template constructs unless they demonstrably shrink the source code. Anything that grows the complexity AND length of the code should be suspect.

Add whatever you want and/or need to make your LED dreams come true. Fix my blunders. Fill in the obvious gaps in my knowledge. Whatever has the most blinken for the fewest bits get my vote. You only get so much additional cool blinken for every byte of code and program. That return is measured in BlinkenPerBit, the amount of blinking awesomeness the code adds divided by the impact on the source (and binary).

## Time it takes to build this project

To replicate, build the mesmerizer project.  Then delete pio/build_cache and build again, taking the time for the second build.

- ASUS 7995WX [96-core, 192-thread]
  -> [davepl, 02/11/2024] 20.73 seconds

- HP Z6 G5A, 7995WX, 128GB [96-core, 192-thread]
  -> [davepl 11/29/2023] 25.270 seconds

- 3970X, 128GB [32-core, 64-thread] Windows11+WSL2/Ubuntu02.04LTS
  -> [davepl 11/29/2023] 34.292 seconds

- Mac M1 Ultra Studio [10-core, 20-thread]
  -> [davepl 11/29/2023] 48.368 seconds

## Old Build times, no longer relevant with current platformio, just historical curiosity

Time to build the SPECTRUM config (`pio run -e spectrum`). Assumes a clean build after everything has been installed and downloaded.

- AMD 3970 32-cores, 128GB, RAID SSD
  -> [davepl 09/19/2021] 12.93 seconds (Running Under WSL)

- AMD 5950X 16-cores, 64GB, SSD
  -> [davepl 09/19/2021] 16.90 seconds

- Apple MacBook Pro M1 MAX, 8+2 cores, 64GB, 4TB SSD
  -> [davepl 12/15/2021] 20.90 seconds

- Apple MacBook Air M2, 16GB, 256GB SSD
  -> [vaaski 02/28/2023] 56.17 seconds

- MacBook Pro 2020, 8 Cores 2.4GHz i9, 64GB, 4TB SSD
  -> [davepl 09/19/2021] 34.09 seconds

- Mac Mini, 4 Perf cores, 16GB
  -> [davepl 09/19/2021] 39.06 seconds

- Mac Pro, 6 cores, 3.5 GHz, 64GB, 1TB SSD
  -> [davepl 09/19/2021] 48.42 seconds

- Xeon Silver, 20 cores, 2.1GHz, 16GB VM
  -> [davepl 10/10/2022] 53.11 seconds

- Raspberry Pi 4, 64-bit Ubuntu LTS, 4 core, 4GB
  -> [davepl 09/23/2021] 6 min 25 seconds

- Jetson Nano 2G, 4 Core ARM A57
  -> [davepl 10/04/2021] 2 min 56 seconds
