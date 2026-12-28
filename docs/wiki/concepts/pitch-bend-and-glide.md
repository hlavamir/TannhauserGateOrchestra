---
title: "Pitch bend and glide"
type: concept
created: 2026-12-28
modified: 2026-12-28
schema_version: "1.4.0"
history:
  - "2026-12-28 20:46 hlavamir"
---

# Pitch bend and glide

> The pitch wheel and the synth's glide move the sound and all players together, even those that hear the sound seconds late.

## The problem

Bending the input alone is not enough. [Bodies](../entities/resonant-bodies.md) and note focus are tuned to the notes: a bent sound would simply fall out of their resonance and get quieter. And a player with a long delay would bend seconds after the hand.

## Pitch bend

The wheel gives one pitch factor at every block border, reached smoothly within a few milliseconds.

- Synth and sampler follow it sample by sample.
- The engine remembers the factor along the tape. Each grain knows how bent its piece of tape was when it was recorded, and corrects its speed by the difference from now. So all players bend at once, however old the sound is that they play.
- Bodies and focus are tuned to the bent note.

As long as the wheel has never moved, the result is the same as without this feature, bit for bit.

**Pitch bend range** is 2 semitones at first and can be set from 0 to 24. With an external instrument it has to be the same as on that instrument, because it bends its own sound and the plugin can only assume by how much. When the plugin [listens](../entities/chord-listener.md) for the chord it already hears bent notes, so nothing is added.

## Glide

For the built-in synth. The notes of a new chord slide from the notes of the chord before.

Which note slides where? Keys pressed within 80 ms belong together. Each new note starts at the nearest note of the group before that no other one has taken. A note that was already there stays where it is. This gives the small steps of good voice leading instead of a wild crossing of lines.

The engine gets the same slide, and each player follows it as late as it hears the sound: here the slide is part of what was recorded, unlike the wheel.

## In the code

`Plugin::nextBend` in [src/plugin.cpp](../../../src/plugin.cpp), `Orchestra::bend`, `glide` and `hertz` in [src/engine.h](../../../src/engine.h), `Source::on` and `cameFrom` in [src/source.h](../../../src/source.h).
