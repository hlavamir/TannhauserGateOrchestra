---
title: "Space guard"
type: entity
created: 2026-12-28
modified: 2026-12-28
schema_version: "1.4.0"
term: "Space guard"
definition: "Turns down players that crowd the same range at the same place in the stereo picture"
coined: "2026-12-28 (version 1.0.0)"
history:
  - "2026-12-28 20:46 hlavamir"
---

# Space guard

> Keeps eight players from piling up: where several sound in the same range at the same place, it turns the pile-up down, quieter players first.

Eight players that all work on one chord easily build "hot spots". The usual answer is a multiband compressor on the mix, but that turns down everybody, also the players that aren't in the way. The Space guard works inside every player instead.

## How it decides

For each of eight bands, one octave apart from 62 Hz to 8 kHz:

1. Measure the energy of every player in this band.
2. For each player, add up the energy of all players near it in the stereo picture. Wide players count as near over a larger distance.
3. Compare this sum with the loudest single player there. If it is clearly more, the players overlap: turn them down by the difference, the quieter ones more than the loudest.
4. Hold the whole band under a ceiling that gets lower towards the treble.

The result is one EQ per player, never more than 18 dB down, moving slowly enough not to pump. The knob sets how much of it is applied; at 0% it does nothing.

Because the place in the stereo picture counts, moving two players apart is enough to make the guard let go of them.

## In the window

Hatched yellow marks at a player's edge show where it is being turned down, and a line in the picture says by how much. See [visualizer](visualizer.md).

## In the code

`Orchestra::guard` decides, `Orchestra::bell` is the EQ, both in [src/engine.h](../../../src/engine.h).
