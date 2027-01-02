---
title: "Player"
type: entity
created: 2026-12-28
modified: 2027-01-02
schema_version: "1.4.0"
term: "Player"
definition: "One of the eight virtual musicians; each makes its own part out of the same sound"
coined: "2026-12-28 (version 1.0.0)"
history:
  - "2026-12-28 20:46 hlavamir"
  - "2026-12-31 14:11 hlavamir"
  - "2026-12-31 14:51 hlavamir"
  - "2026-12-31 16:56 hlavamir"
  - "2027-01-01 22:39 hlavamir"
  - "2027-01-02 11:56 hlavamir"
---

# Player

> One of the eight virtual musicians. All hear the same sound; their settings decide what each makes of it.

There are always eight, one row each in the window. A player has 39 settings, spread over the tabs:

| Tab | Settings |
|---|---|
| Notes | Which notes it follows, octave (relative or absolute), arp, and how it [wanders](../concepts/wandering-and-patterns.md) |
| Timing | Attack, decay, sustain, release, amp LFO |
| Character | [Body](resonant-bodies.md), its amount, ring and brightness |
| Grains | Size, overlap, delay, scatter, reverse, feedback |
| Filter | High-pass, low-pass, resonance, LFO speed and depth |
| Space | Position, width, distance, pan LFO speed and depth |

On/off, solo and level are in every tab.

## Which notes a player follows

- **All notes:** the chord, at most its five highest notes.
- **Highest, Lowest, Middle:** a single voice, like a section of an orchestra.
- **Wandering:** one note at a time, moving through the chord, see [wandering and patterns](../concepts/wandering-and-patterns.md).

## Octave: relative or absolute

**Relative** shifts what the player hears by -2 to +2 octaves. So it moves with the hands.

**Absolute** is a place. The player brings its note into the octave that begins at a chosen note, from E-1 to C6 (20 Hz to 2.1 kHz, middle C is C3), whatever is played. *Lowest* from E0 is a bass that always lies between 41 and 78 Hz. With a shift alone that isn't possible: with the lowest key at middle C and one octave down, nothing is left below 90 Hz.

- A chord (*All notes*) moves as one, and its lowest note decides. Every note in an octave of its own would need a pitch shifter per note.
- A melody leaps where the octave ends. That is why the octave can begin at any note, not only at C.
- Far up, a grain reads its piece of tape many times faster. Grains get shorter there, and more of them play, so that no holes appear.
- In the window, a click on the text between the buttons changes over. The player keeps the octave it is in at that moment, as far as the other way can express it.

In the code: `home` and `shiftOf` in [src/engine.h](../../../src/engine.h). Version 1.9.6 had a choice "Bass" under Follows instead, see [saved state](parameters-and-saved-state.md).

## Knobs for all players together

The knobs beside the picture don't overwrite the players' settings, they bend them. In the middle position everything is "As set".

| Knob | What it moves |
|---|---|
| Alien | Smaller, more scattered and more detuned grains, more reverse and feedback, stronger bodies |
| Motion | The depth of all LFOs of the players, not of [L1 to L4](modulation.md) |
| Attack | Slower or faster attacks |
| Distance | All players nearer or further away |

Each player follows these knobs with a different strength, from 0.6 to 1.4 times. So the orchestra spreads out when a knob is turned, instead of moving as one block.

## The envelope

The Timing tab is an ADSR envelope for the player's volume, and an LFO on top.

| Knob | What it does |
|---|---|
| Attack | Time from where the envelope is to full level, in a straight line |
| Decay | Time from there down to the sustain level |
| Sustain | The level of a held note, 100% at first. Then there is no decay to hear |
| Release | Time until a note that has left the chord has faded by 60 dB |
| Amp LFO speed, depth | Lets the volume go up and down, like the LFOs of the filter and the position |

**It never starts from zero while something still sounds.** A new start leads from the present level to the top, and takes the whole attack for that. A player that has faded to 40% goes from 40% to 100%. So nothing jumps, however fast the keys or the steps come.

What starts it: new notes for this player, a key that is pressed again, every step of an [arp](../concepts/wandering-and-patterns.md) and every move of a wandering player. A note that simply stays while the chord changes around it does not, see [fluid chord changes](../concepts/fluid-chord-changes.md).

The synth and the sampler have envelopes of their own. They shape the [sound](sound-source.md) all players hear; the Timing tab shapes what each makes of it.

Up to version 1.7 there was a *Late entry* instead of decay and sustain. When an older song opens, it is added to the attack.

## In the code

`PLAYER` in [src/params.h](../../../src/params.h) lists the settings, `Player` and `Orchestra::player` in [src/engine.h](../../../src/engine.h) are the sound. The order of processing is in [sound engine](sound-engine.md).
