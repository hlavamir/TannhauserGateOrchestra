---
title: "Player"
type: entity
created: 2026-12-28
modified: 2026-12-31
schema_version: "1.4.0"
term: "Player"
definition: "One of the eight virtual musicians; each makes its own part out of the same sound"
coined: "2026-12-28 (version 1.0.0)"
history:
  - "2026-12-28 20:46 hlavamir"
  - "2026-12-31 14:11 hlavamir"
---

# Player

> One of the eight virtual musicians. All hear the same sound; their settings decide what each makes of it.

There are always eight, one row each in the window. A player has 35 settings, spread over the tabs:

| Tab | Settings |
|---|---|
| Notes | Which notes it follows, octave (-2 to +2), arp, and how it [wanders](../concepts/wandering-and-patterns.md) |
| Character | [Body](resonant-bodies.md), its amount, ring and brightness |
| Grains | Size, overlap, delay, scatter, reverse, feedback |
| Filter | High-pass, low-pass, resonance, LFO speed and depth |
| Space | Position, width, distance, pan LFO speed and depth |
| Timing | Late entry, attack, release, volume drift |

On/off, solo and level are in every tab.

## Which notes a player follows

- **All notes:** the chord, at most its five highest notes.
- **Highest, Lowest, Middle:** a single voice, like a section of an orchestra.
- **Wandering:** one note at a time, moving through the chord, see [wandering and patterns](../concepts/wandering-and-patterns.md).

## Knobs for all players together

The knobs beside the picture don't overwrite the players' settings, they bend them. In the middle position everything is "As set".

| Knob | What it moves |
|---|---|
| Alien | Smaller, more scattered and more detuned grains, more reverse and feedback, stronger bodies |
| Motion | The depth of all LFOs, and the volume drift |
| Attack | Slower attacks and later entries |
| Distance | All players nearer or further away |

Each player follows these knobs with a different strength, from 0.6 to 1.4 times. So the orchestra spreads out when a knob is turned, instead of moving as one block.

## How a player comes in and leaves

The Timing tab is an envelope for the volume, but a simpler one than ADSR, because the players are made for held chords.

| Timing | In an envelope | What it does |
|---|---|---|
| Late entry | Delay | Time before the player reacts to new notes, a little different each time |
| Attack | Attack | Time to fade in. At the set time it has reached about 90% |
| (none) | Decay, sustain | A held note stays at full level. **Level** sets how loud that is |
| Release | Release | Time until a note that has left the chord has faded by 60 dB |
| Volume drift | An LFO, no part of the envelope | Slow, irregular changes of volume over 10 to 30 seconds, different for every player. At 0% the volume stands still, at 100% it nearly goes away at times |

When only some notes of a chord change, the player doesn't start from silence, see [fluid chord changes](../concepts/fluid-chord-changes.md). The synth and the sampler have full ADSR envelopes of their own. They shape the [sound](sound-source.md) all players hear; the Timing tab shapes what each makes of it.

## In the code

`PLAYER` in [src/params.h](../../../src/params.h) lists the settings, `Player` and `Orchestra::player` in [src/engine.h](../../../src/engine.h) are the sound. The order of processing is in [sound engine](sound-engine.md).
