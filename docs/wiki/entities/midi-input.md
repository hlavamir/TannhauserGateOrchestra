---
title: "MIDI input"
type: entity
created: 2026-12-28
modified: 2026-12-31
schema_version: "1.4.0"
history:
  - "2026-12-28 20:46 hlavamir"
  - "2026-12-31 11:37 hlavamir"
  - "2026-12-31 13:28 hlavamir"
  - "2026-12-31 16:56 hlavamir"
---

# MIDI input

> How notes, pedal and wheels reach the players: always from the host's track.

## From the track

The plugin is an instrument, so the host sends it the notes of its track. The sustain pedal, the pitch wheel and the modulation wheel arrive as parameters, because VST3 has no plain controller messages: the plugin tells the host which parameter belongs to which controller. Movements of the pitch wheel take effect on their exact sample. The modulation wheel does nothing until it is put on a knob, see [modulation](modulation.md).

## What happens to the notes

[Latch and note following](../concepts/latch-and-note-following.md) explains how pressed keys become the chord the players follow.

Controllers don't come in here, see [host parameters](host-parameters.md) and the [Launch Control XL 3](launch-control.md).

## In the code

`Plugin::note`, `Plugin::event` and `Plugin::getMidiControllerAssignment` in [src/plugin.cpp](../../../src/plugin.cpp).

## History

- 2026-12-27 → 2026-12-31: one MIDI input could be connected directly through CoreMIDI, past the host. Needed while the plugin was an audio effect; an instrument gets the notes from its track.
