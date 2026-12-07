# Cave Dive

A Pebble watchface where a team of cave divers explores a new, procedurally
generated underwater cave every hour — and the dive follows the clock.

- **:00** bubble check at the surface → **:02** tie the primary reel into the mainline
- **:04** penetrate: drop stage bottles, follow line arrows, cross gaps on a jump spool
- **:25** turn on thirds → exit, pick up stages, reel in lines
- **:45** slow ascent with deco stops (EAN50 at 21 m, O2 at 6 m) → **:58** surface

Five cave types — Yucatán cenote (halocline), Florida spring (tannic water, flow),
Bahamian blue hole (hydrogen sulfide layer), sidemount sump (restrictions, silt),
and giant decorated rooms. About one dive in three has an incident the team
handles by the book: silt-out, light failure, out of gas (long hose), lost line,
entanglement.

The bottom strip is a dive computer: depth, gas, cylinder pressure with
rule-of-thirds marks, and primary light battery (= the watch battery). Live
weather (Open-Meteo, no API key), time of day, moon phase, seasons and a few
holidays show at the cave entrance. Flick your wrist to watch the dive live for 30 seconds.

Runs on all Pebble models: color and black & white, rectangular and round.

## Screenshots

<p align="center">
  <img src="docs/screenshots/10-pebble-time-2.png" width="240" alt="On a Pebble Time 2: the team exiting a cenote past the halocline"><br>
  <sub>On a real Pebble Time 2: :39 into the dive, exiting along the mainline past the halocline.</sub>
</p>

| | | |
|:---:|:---:|:---:|
| <img src="docs/screenshots/01-cenote-bubble-check.png" width="200" alt="Cenote basin before the dive"> | <img src="docs/screenshots/02-spring-penetration.png" width="200" alt="Florida spring penetration"> | <img src="docs/screenshots/03-cenote-halocline.png" width="200" alt="Cenote halocline"> |
| **:01** Bubble check in a cenote basin | **:09** Florida spring, 35 m on trimix, flow streaks | **:12** Cenote: fresh water over salt at the halocline |
| <img src="docs/screenshots/04-grand-turn.png" width="200" alt="Turn on thirds"> | <img src="docs/screenshots/05-air-share.png" width="200" alt="Out of gas air share"> | <img src="docs/screenshots/06-silt-out.png" width="200" alt="Silt out at night"> |
| **:25** Turn on thirds in a giant room (dawn, rain) | **Incident:** out of gas, sharing the long hose | **Incident:** silt-out in a sidemount sump at night |
| <img src="docs/screenshots/07-bluehole-deco.png" width="200" alt="Blue hole deco"> | <img src="docs/screenshots/08-round-bluehole-night.png" width="200" alt="Round watch, blue hole"> | <img src="docs/screenshots/09-bw-lost-line.png" width="200" alt="Black and white, lost line"> |
| **:52** Deco in a blue hole shaft, switching to O2 at 6 m | Round (Pebble Time Round): blue hole at 45 m, night | Black & white (Pebble 2): lost line, safety-spool search |

## Building & running

```sh
pebble build
pebble install --emulator basalt
pebble install --phone <ip>        # or --cloudpebble after `pebble login`
```

Developer notes (debug overrides, file layout, emulator tips) are in `AGENTS.md`.

## Releases

Download the latest `.pbw` from the [Releases](../../releases) page and open it
with the Pebble app on your phone.

To cut a release:

```sh
scripts/release.sh 1.1.0
```

This bumps `version` in `package.json`, commits, tags `v1.1.0` and pushes. GitHub
Actions (`.github/workflows/build.yml`) then builds with Pebble SDK 4.44 and
publishes a GitHub Release with `cave-dive-1.1.0.pbw` attached and notes
generated from the commits. Every push to `main` and every pull request also
builds; the `.pbw` is downloadable from the run's artifacts.

## Layout

```
src/c/cave.*      procedural cave generation
src/c/dive.*      the hourly dive timeline, gas, deco, incidents
src/c/scene.*     scrolling cave renderer
src/c/hud.*       time bar, status banner, dive computer strip
src/pkjs/         phone-side weather fetch
```
