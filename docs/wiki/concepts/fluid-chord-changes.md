---
title: "Fluid chord changes"
type: concept
created: 2026-12-28
modified: 2027-01-02
schema_version: "1.4.0"
history:
  - "2026-12-28 20:46 hlavamir"
  - "2026-12-31 14:11 hlavamir"
  - "2026-12-31 14:51 hlavamir"
  - "2027-01-01 22:39 hlavamir"
  - "2027-01-02 11:56 hlavamir"
---

# Fluid chord changes

> When the chord changes, old notes fade out under the new ones, notes that stay play on, and notes that come back rise again from where they are.

Until version 1.2.0 a new chord replaced the old one almost at once. That sounded abrupt. Three rules now apply, for every [player](../entities/player.md) on its own:

1. **A note that stays is not triggered again.** A player only looks at its own notes. If the chord changes around it, it plays on as if nothing had happened.
2. **A note that leaves is released.** It fades over the time set with **Release** in the Timing tab, 0.1 to 10 seconds.
3. **A note that comes back during its release rises from there,** instead of starting from zero.

New notes that come in while others sound fade in with the **Attack**. They start at about a third of their level if the whole chord is new, and higher if only some of its notes are.

## How a sound can outlive its input

Once the keys change, the input contains only the new chord. But the old one is still on every player's tape. For as long as the release lasts, each new grain gets a **twin** that reads the tape from just before the change. The twins get quieter, the new grains louder. Bodies let the old notes ring on, and the note focus keeps resonators for up to three notes it has left.

The player's loudness is always the louder of the two, the fading old sound or the rising new one. So there is no hole in between, even with a slow attack.

A player in an [absolute octave](../entities/player.md) may have to move the new note further than the old one. Grains and twins that read the tape from before the change therefore keep the octaves of that time.

## Short gaps

The same happens when the sound stops while the notes stay, for example between two strokes on a hardware synth: the engine notices the drop and bridges it with what was there just before.

## The first chord

Fingers never land at the same instant. Without care, a player would start on the first finger's note and release it again a moment later. For the first 80 ms, notes a player only passes through are therefore stopped instead of released.

## In the code

`Orchestra::chord`, `gaps`, `landing` and the grain part of `Orchestra::player` in [src/engine.h](../../../src/engine.h). `tests/fluid.sh` checks all of this in every [setup](../entities/setups.md).
