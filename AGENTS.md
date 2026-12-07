---
alwaysApply: true
---

## Project Overview

This is a Pebble smartwatch application written in C using the Pebble SDK.

## Supported Platforms

The app targets multiple Pebble watch models:
- aplite (Pebble classic)
- basalt (Pebble Time)
- chalk (Pebble Time Round)
- diorite (Pebble 2)
- emery (Pebble Time 2)
- flint (Pebble 2 Duo)
- gabbro (Pebble Round 2)

Alloy (embedded JavaScript) projects run on emery and gabbro only.

## Commands

```bash
# Build the app for all platforms
pebble build

# Clean build artifacts
pebble clean

# Install the app on specific emulator
pebble install --emulator basalt

# Screenshot the running emulator
pebble screenshot --scale 6 --no-open screenshot.png
```

If you need more information on the `pebble` command or a sub-command, append `--help`.

## Verify your work

After every change, build, install, look at the result and read the logs. Do not stop at a successful build.

```bash
pebble build
pebble install --emulator emery --logs   # streams APP_LOG output; Ctrl-C once the app is up
pebble screenshot --scale 6 --no-open screenshot.png   # then view screenshot.png
pebble emu-tap                                          # trigger the wrist-flick animation
pebble screenshot --scale 6 --no-open screenshot.png   # check the new state
```

`pebble logs --emulator emery` streams until Ctrl-C, so run it in a second terminal or in the background while you interact with the app, and stop it before moving on.

Only keep a connection open (`pebble logs`, `--logs`) while you actually need its output. On a physical watch (`--phone` / `--cloudpebble`), an open log stream keeps Bluetooth active and drains the battery of the watch and phone. Leave out `--logs` when you only need to install, and stop any log stream as soon as you have what you need.

Repeat with `--emulator <platform>` for each platform in `targetPlatforms` in package.json. Round displays (chalk, gabbro) and the smaller aplite/diorite screens need their own check.

### Headless Environments

If you're running in an environment without a window server (e.g., headless Linux, Docker, CI), you must add `--vnc` to **all commands that interact with the emulator**. This includes app installs, screenshots, button presses, and any `emu-*` commands:

```bash
pebble install --emulator basalt --vnc
pebble screenshot --vnc --scale 6 --no-open screenshot.png
pebble emu-button --emulator basalt --vnc click select
```

The `--vnc` flag enables a VNC-based display backend that doesn't require X11.

## Project Structure

```
src/c/main.c      - window, minute tick, battery, AppMessage (weather), animations: 1.5 s minute glide; wrist flick (accel tap) = 30 s live mode in real time
src/c/cave.*      - procedural cave per hour (seeded by date+hour): 5 types (cenote, spring, blue hole, sidemount sump, grand rooms),
                    passage profile, decorations, silt, halocline / H2S, jump gap, gas plan, incident
src/c/dive.*      - one dive per hour on the clock: :00 S-drill, :02 tie-in, :04 penetrate (stage drop, jump), :25 turn on thirds,
                    :25 exit (stage pickup), :45 deco (21 m EAN50, 6 m O2), :58 surface; gas pressures, status banner text
src/c/scene.*     - scrolling cross-section following the team (world units dm, 4 px/m at 144 wide)
src/c/hud.*       - top bar (time, date, weather, temp), status banner, dive computer strip (depth, gas, pressure+thirds, light battery)
src/c/state.*     - time, battery, weather + derived day phase/season/holiday/moon
src/c/palette.*   - colors per phase/weather/season; B&W fallbacks
src/c/layout.*    - top bar / cave view / HUD rects (rect vs round); S(n) scales 144px-designed sizes
src/pkjs/index.js - phone side: geolocation -> Open-Meteo -> AppMessage (TEMP, WEATHER_CODE, SUNRISE, SUNSET, LATITUDE, FREEZING)
```

Aplite has 24 KB for code + data + heap: `EXTRAS` in scene.c drops trees, fog and holiday dressing there.
Check with `arm-none-eabi-size build/aplite/pebble-app.elf` (keep the total under ~22 KB).

## Releases

`scripts/release.sh X.Y.Z` bumps `package.json`, commits, tags `vX.Y.Z` and pushes; `.github/workflows/build.yml`
builds on Ubuntu with SDK 4.44 and publishes a GitHub Release with `cave-dive-X.Y.Z.pbw`. The tag must match
`package.json` `version` (MAJOR and MINOR 0-255). Pushes to main and PRs build only (the .pbw is a run artifact).

## Configuration

This is a watchface (`"watchface": true` in package.json), so there are no button handlers.
Temperature units are set by `UNITS` in `src/pkjs/index.js`.

## Debug overrides for screenshots

Force scene states at build time (values are enum indexes from `src/c/state.h` / `src/c/cave.h`):

```bash
CAVE_DEBUG="DEBUG_CAVE=1 DEBUG_MINUTE=25 DEBUG_INCIDENT=3 DEBUG_SEED=7 DEBUG_PHASE=2 DEBUG_WEATHER=1" pebble build
```

CAVE: 0 cenote, 1 spring, 2 blue hole, 3 sidemount sump, 4 grand. MINUTE: 0-59 dive time. SEED: pick a cave layout.
INCIDENT: 0 none, 1 silt out, 2 light fail, 3 out of gas, 4 lost line, 5 entangled.
PHASE: 0 night, 1 dawn, 2 day, 3 dusk. WEATHER: 1 clear, 2 partly, 3 cloudy, 4 fog, 5 drizzle, 6 rain, 7 snow, 8 storm.
SEASON: 0 spring .. 3 winter. HOLIDAY: 1 halloween, 2 xmas, 3 new year. FREEZING: 0/1. Run a plain `pebble build` afterwards.

## Emulator on this Mac (macOS 14)

SDK 4.44's `qemu-pebble` needs macOS 26 and won't launch. Use SDK 4.5's emulator (aplite, basalt, chalk, diorite work; emery hangs; no flint/gabbro):

```bash
SDK45="$HOME/Library/Application Support/Pebble SDK/SDKs/4.5/toolchain"
export PEBBLE_QEMU_PATH="$SDK45/bin/qemu-pebble" DYLD_LIBRARY_PATH="$SDK45/lib"
pebble install --emulator basalt --sdk 4.5
```

## SDK Documentation

The full Pebble SDK documentation is available at https://developer.repebble.com.

An index of every page is at https://developer.repebble.com/llms.txt. Use it to discover what's available. Every page also has a Markdown version: append `.md` to any documentation URL to fetch plain Markdown instead of HTML (e.g. `https://developer.repebble.com/guides/events-and-services/buttons.md`). Prefer the `.md` form when reading docs.

Main Categories:
- Tutorials - Step-by-step learning (C watchface tutorial in 5 parts, advanced topics)
- Developer Guides - Comprehensive reference organized by topic

Key Sections:
- App Resources - Images, fonts, vector graphics, 256 resource limit
- User Interfaces - Layer hierarchy, TextLayer, MenuLayer, round vs rectangular displays
- Events & Services - Buttons, accelerometer, compass, health data, background workers
- Communication - Bluetooth AppMessage, PebbleKit JS/Android/iOS integration
- Graphics & Animations - Drawing APIs, property animations, vector graphics
- Debugging - App logs, GDB, common errors and solutions
- Best Practices - Multi-platform support, battery conservation, modular architecture
- Design & Interaction - Glance-first design, one-click actions, platform guidelines
- App Store Publishing - Submission requirements, assets, analytics

Key Entry Points:
- https://developer.repebble.com/tutorials/watchface-tutorial/part1 - C development start
- https://developer.repebble.com/guides/events-and-services/buttons - Button handling
- https://developer.repebble.com/guides/user-interfaces/layers - UI foundations

## Development Best Practices

- Whenever making changes, run `pebble screenshot --scale 6 --no-open screenshot.png` and view the screenshot to make sure it's what the user requested. If not, make more changes until it does what it's supposed to.

## Emulator Button Control

Control emulator buttons programmatically with `pebble emu-button`:

```bash
# Click a button (press and release)
pebble emu-button click select

# Long press (e.g., 2 seconds to exit app)
pebble emu-button click back --duration 2000

# Repeat clicks (e.g., scroll down 5 times)
pebble emu-button click down --repeat 5

# Faster repeat interval
pebble emu-button click up --repeat 3 --interval 100
```

**Actions:**
- `click` - Press then release (use `--duration` for long press)
- `push` - Hold button down (use `release` to let go)
- `release` - Release all buttons

**Buttons:** `back`, `up`, `select`, `down`

**Best Practices:**
- Use `click` for normal navigation and selection
- Use `click --duration 2000` for long press (e.g., back button to exit)
- Use `--repeat` to scroll through menus instead of multiple commands
- After making UI changes, take a screenshot to verify the result

## AI Interaction Guidelines

- When given an image of a watchface to replicate, describe the target watchface in precise detail. Note every visual element present, as well as size, alignment, font weight, spacing, and location.

## AI Code Review Guidelines

- Once you think you've fulfilled the user's request, ask yourself if you see any issues with the current screenshot, and if there are any differences between the screenshot and the reference image or the user's description. If so, fix them.