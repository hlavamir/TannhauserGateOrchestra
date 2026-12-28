---
title: "Parameters and saved state"
type: entity
created: 2026-12-28
modified: 2026-12-28
schema_version: "1.4.0"
history:
  - "2026-12-28 20:46 hlavamir"
---

# Parameters and saved state

> One table defines all 320 parameters; songs store them by number, so later versions can add to them.

## The table

[src/params.h](../../../src/params.h) lists each parameter once: 48 for the whole orchestra and 34 for each of the eight [players](player.md). The table gives the key, the name shown in the host, the range, the kind (linear, logarithmic, switch, choice, whole steps) and the unit. The host's parameters, the saved state and the window are all made from it.

The starting values come from the setup "Full orchestra" in [ui/presets.js](../../../ui/presets.js). A build step writes them into `src/generated.h`, so they exist in one place only.

**Only add at the end of a list.** The number of a parameter follows from its place: orchestra parameters count from 1, those of player 1 from 100, of player 2 from 200 and so on. Songs and automation refer to these numbers.

## What a song stores

1. A mark, the version of the format, and all parameters as pairs of number and plain value.
2. The name of the setup, keys clicked in the window, window size, chosen keyboard, whether the controller is wanted, and the path of the sampler's recording.
3. The state kept with **Store**, if there is one.

Plain values instead of 0 to 1 mean that a range can be widened later without shifting old songs. When an older song opens, parameters it doesn't know get the starting value, and missing parts at the end are skipped. New parameters are therefore chosen so that their starting value sounds like the version before, for example glide off and the wander pattern Random.

The pitch wheel and the sustain pedal are saved as "at rest". A song should not open with a bent pitch.

## Store and Restore

One complete state can be kept inside the plugin and brought back, recording included. Restore leaves alone how you play: Latch, "Notes from", the pedal, the wheel and "Hear original only".

## Changes in the format

- **Version 2** replaced a knob called "Original", which added the unprocessed sound, with Dry/Wet. Old values are converted so that the balance stays the same.
- The parameter "Film look" is hidden. The look became fixed, but its place in the table has to stay.

## In the code

`Plugin::getState`, `Plugin::setState`, `Plugin::store` in [src/plugin.cpp](../../../src/plugin.cpp). `host old` compares two versions of the plugin, see [test suite](test-suite.md).
