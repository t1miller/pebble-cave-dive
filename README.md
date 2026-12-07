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

## Building & running

```sh
pebble build
pebble install --emulator basalt
pebble install --phone <ip>        # or --cloudpebble after `pebble login`
```

Developer notes (debug overrides, file layout, emulator tips) are in `AGENTS.md`.

## Layout

```
src/c/cave.*      procedural cave generation
src/c/dive.*      the hourly dive timeline, gas, deco, incidents
src/c/scene.*     scrolling cave renderer
src/c/hud.*       time bar, status banner, dive computer strip
src/pkjs/         phone-side weather fetch
```
