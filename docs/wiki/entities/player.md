---
title: "Player"
type: entity
created: 2026-12-28
modified: 2026-12-28
schema_version: "1.4.0"
term: "Player"
definition: "One of the eight virtual musicians; each makes its own part out of the same sound"
coined: "2026-12-28 (version 1.0.0)"
history:
  - "2026-12-28 20:46 hlavamir"
---

# Player

> One of the eight virtual musicians. All hear the same sound; their settings decide what each makes of it.

There are always eight, one row each in the window. A player has 34 settings, spread over the tabs:

| Tab | Settings |
|---|---|
| Notes | Which notes it follows, octave (-2 to +2), and how it [wanders](../concepts/wandering-and-patterns.md) |
| Character | [Body](resonant-bodies.md), its amount, ring and brightness |
| Grains | Size, overlap, delay, scatter, reverse, feedback |
| Filter | High-pass, low-pass, resonance, LFO speed and depth |
| Space | Position, width, distance, pan LFO speed and depth |
| Timing | Swell, late entry, come and go, release |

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
| Motion | The depth of all LFOs, and of coming and going |
| Swell | Slower swells and later entries |
| Distance | All players nearer or further away |

Each player follows these knobs with a different strength, from 0.6 to 1.4 times. So the orchestra spreads out when a knob is turned, instead of moving as one block.

**Come and go** is a slow swell and ebb that is different for every player. It keeps a held chord from standing still.

## In the code

`PLAYER` in [src/params.h](../../../src/params.h) lists the settings, `Player` and `Orchestra::player` in [src/engine.h](../../../src/engine.h) are the sound. The order of processing is in [sound engine](sound-engine.md).
