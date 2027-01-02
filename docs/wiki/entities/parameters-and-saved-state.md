---
title: "Parameters and saved state"
type: entity
created: 2026-12-28
modified: 2027-01-02
schema_version: "1.4.0"
history:
  - "2026-12-28 20:46 hlavamir"
  - "2026-12-31 11:37 hlavamir"
  - "2026-12-31 13:28 hlavamir"
  - "2026-12-31 14:51 hlavamir"
  - "2026-12-31 16:56 hlavamir"
  - "2027-01-01 19:43 hlavamir"
  - "2027-01-02 11:56 hlavamir"
  - "2027-01-02 18:03 hlavamir"
---

# Parameters and saved state

> One table defines every parameter; songs store them by number, so later versions can add to them.

## The table

[src/params.h](../../../src/params.h) lists each parameter once: 85 for the whole orchestra and 41 for each of the eight [players](player.md),      413 in all. The table gives the key, the name shown in the host, the range, the kind (linear, logarithmic, switch, choice, whole steps) and the unit. The saved state and the window are made from it, and so is the short list of [host parameters](host-parameters.md).

The starting values come from the setup "Full orchestra" in [ui/presets.js](../../../ui/presets.js). A build step writes them into `src/generated.h`, so they exist in one place only. Names and modulation of its macros are in there too. A song that doesn't know macros opens without them, not with these. The same goes for absolute octaves.

**Only add at the end of a list.** The number of a parameter follows from its place: orchestra parameters count from 1, those of player 1 from 100, of player 2 from 200 and so on. Songs and automation refer to these numbers.

## What a song stores

1. A mark, the version of the format, and all parameters as pairs of number and plain value.
2. The name of the setup, keys clicked in the window, window size, an unused field (up to 1.7 a keyboard), the channel of the [Launch Control](launch-control.md), and the path of the sampler's recording.
3. The state kept with **Store**, if there is one.
4. The [modulation](modulation.md) on the knobs, in use and stored. Older versions stop reading before it, so they still open such a song, without modulation.
5. The names of the eight macros, in use and stored.
6. Which parameters the song automates, as far as the plugin knows, since 1.9.8 and only if there are any. See [host parameters](host-parameters.md).

Plain values instead of 0 to 1 mean that a range can be widened later without shifting old songs. When an older song opens, parameters it doesn't know get the starting value, and missing parts at the end are skipped. New parameters are therefore chosen so that their starting value sounds like the version before, for example glide off and the wander pattern Random.

The pitch wheel and the sustain pedal are saved as "at rest". A song should not open with a bent pitch. The modulation wheel keeps its place, because it can be part of the sound.

## Store and Restore

One complete state can be kept inside the plugin and brought back, recording included. Restore leaves alone how you play: Latch, "Notes from", the pedal, the wheels and "Hear original only".

## Changes in the format

- **Version 2** replaced a knob called "Original", which added the unprocessed sound, with Dry/Wet. Old values are converted so that the balance stays the same.
- **Version 3** (1.8) dropped the setting *Late entry*. It is added to the attack. For players that don't wander, steps that were never changed move from 4 seconds and 75% to 1/4 and 100%, where an arp starts now. Wandering players keep their timing.
- **Version 1.9.6** had a sixth choice under Follows, "Bass" (value 5). It is read as Lowest with an [absolute octave](player.md) from E0, moved by the octave that was set (`unbass` in the code). Older versions don't know absolute octaves: they open a newer song with the shift instead.
- "Up/Down" follows from the two filters and is saved as 0.
- The parameter "Film look" is hidden. The look became fixed, but its place in the table has to stay.

## In the code

`Plugin::getState`, `Plugin::setState`, `Plugin::store` in [src/plugin.cpp](../../../src/plugin.cpp). `host old` compares two versions of the plugin, see [test suite](test-suite.md).
