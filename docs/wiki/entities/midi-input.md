---
title: "MIDI input"
type: entity
created: 2026-12-28
modified: 2026-12-28
schema_version: "1.4.0"
history:
  - "2026-12-28 20:46 hlavamir"
---

# MIDI input

> How notes, pedal and pitch wheel reach the players: from the host's track, or straight from a keyboard.

## From the track

The usual way. The plugin is an instrument, so the host sends it the notes of its track. The sustain pedal and the pitch wheel arrive as parameters, because VST3 has no plain controller messages: the plugin tells the host which parameter belongs to which controller. Wheel movements take effect on their exact sample.

## Straight from a keyboard

"Keyboard", under the keys, can connect one MIDI input directly through CoreMIDI, past the host. It is off at first, because the track already brings the notes. If the same key arrives both ways within 60 ms, it is played once.

Notes travel from the MIDI thread to the audio thread through a small ring buffer without locks. Channel 10 is ignored, since it usually carries drum pads. Changing the keyboard lets go of all its notes and centres its wheel.

A controller can be connected the same way, see [Launch Control](launch-control.md).

## What happens to the notes

[Latch and note following](../concepts/latch-and-note-following.md) explains how pressed keys become the chord the players follow.

## In the code

`Plugin::note`, `Plugin::keys` and `Plugin::getMidiControllerAssignment` in [src/plugin.cpp](../../../src/plugin.cpp), CoreMIDI in [src/midi_mac.mm](../../../src/midi_mac.mm).
