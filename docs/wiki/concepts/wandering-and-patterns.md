---
title: "Wandering and patterns"
type: concept
created: 2026-12-28
modified: 2026-12-31
schema_version: "1.4.0"
term: "Wandering"
definition: "A player that follows one note at a time and moves through the chord by itself"
coined: "2026-12-28 (version 1.0.0)"
history:
  - "2026-12-28 20:46 hlavamir"
  - "2026-12-31 14:11 hlavamir"
  - "2026-12-31 14:51 hlavamir"
---

# Wandering and patterns

> A wandering player follows one note of the chord at a time and moves on by itself, freely or like an arpeggiator.

## When it moves

- **Free:** about every *Time*, each time between half and one and a half times as long. It breathes instead of ticking.
- **Sync:** exactly on the beat grid of the song, from 1/16 to 8 bars, with triplets and dotted notes. It follows tempo, time signature and jumps in the song. While the song stands still it keeps counting at the last tempo.
- **Chance:** how likely it is to move at each of these moments. At 100% it takes every step.

## Where it moves

| Pattern | Order in a chord of four notes, counted from the lowest |
|---|---|
| Random | Any other note |
| Up | 1 2 3 4 |
| Down | 4 3 2 1 |
| Up Down | 1 2 3 4 3 2 |
| Down Up | 4 3 2 1 2 3 |
| Converge | 1 4 2 3, from the outer notes inwards |
| Diverge | 3 2 4 1, from the middle outwards |
| Played | As the keys were pressed |

After a chord change the player stays on its note if it can, and the pattern goes on from there. After silence it begins at its beginning.

## Arp for the others

Any other player can have an **Arp** too, with the same Time, Sync and Chance. It has no pattern, because it has nothing to choose from: the highest, lowest or middle player repeats its note, and one that follows all notes repeats the chord. A wandering player is an arpeggiator by nature, so the switch is fixed there.

- An arp starts with Sync on, 1/4 and a chance of 100%.
- Every step starts the [envelope](../entities/player.md) again, from where it is. It is held for half the step and then released. With the usual release it is still at about 40% when the next step comes; a shorter one makes it staccato.
- The attack takes at most 0.4 of a step, and a release counts as at most four steps. So even a slow, soft player still pulses at 1/16.
- A step that Chance leaves out is a rest.
- New notes start at once and don't wait for the next step.
- After the keys are up, the sound fades without further steps.

## A detail

Notes left by the player's own moves are released faster than notes that leave the chord, within 0.4 seconds at most. With long releases a fast pattern would otherwise turn into a cluster of the whole chord.

A strict arpeggio: Sync on, Chance 100%, a short attack, little delay and scatter. With a sustain below 100% every note gets an accent.

## In the code

`Orchestra::roam`, `seat`, `onward`, and "repeats" in `Orchestra::player`, in [src/engine.h](../../../src/engine.h). `host wander` measures timing and order in the sound, see [test suite](../entities/test-suite.md).
