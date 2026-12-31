---
title: "Modulation"
type: entity
created: 2026-12-31
modified: 2026-12-31
schema_version: "1.4.0"
history:
  - "2026-12-31 16:56 hlavamir"
  - "2026-12-31 17:41 hlavamir"
---

# Modulation

> Four LFOs and the modulation wheel can move almost every knob. Two of them fit on each.

## The sources

**L1 to L4** are LFOs for the whole orchestra. Each has a shape, a speed and two switches:

| Setting | What it does |
|---|---|
| Shape | Sine, triangle, square, saw down, saw up, noise (smooth, after Ken Perlin) or random (steps) |
| Speed | The time for one turn. Noise and Random take a new direction or value every turn |
| Synced | Note lengths, locked to the position in the song. Free: seconds, running on its own |
| Bipolar | Moves a knob in both directions from where it stands. Unipolar: only in one |

**M** is the modulation wheel of the keyboard. It only ever moves a knob in one direction.

They are not the LFOs every [player](player.md) has for its filter, position and volume. Those stay, and the main knob Motion scales only those.

## On a knob

The sources stand in the row under the keys. Dragging one onto a knob gives it one of the two places there. Dragging its label up or down with the right mouse button, or with Control held, sets how far it moves the knob, from -100% to 100% of the knob's whole way. With the left button it goes to another knob, or anywhere else to remove it. Delete removes the selected one. Two buttons, because one can't tell a change of range from taking the label away.

Around the knob, one ring per place shows the range, and its bright part reaches to where it is right now. The first ring starts where the knob stands. The second starts where the first one is at that moment, so the end of its bright part is the value the sound really has.

Two places are enough for most sounds and still readable at the size of a player's row. Free places only show while something is being dragged, so a window without modulation looks as quiet as before.

**Which knobs.** All without steps, the speeds of the LFOs included. Not the end and the loop of a [recording](sound-source.md), because moving them while they play would click. The start only counts when a note begins.

## How it works

Modulation sits between the settings and the [engine](sound-engine.md). Once per block it works out where each source is, moves the values and hands them over. So the engine knows nothing about it, the knob keeps the value it was set to, and the host and [automation](host-parameters.md) only see that one.

- Values move along the knob's way, not in plain numbers. On a frequency, the same amount is the same interval everywhere.
- Hard edges of square, saw and random are rounded within about 20 ms, and the steps of a wheel too. Without that, several knobs jumping at once clicked.
- Noise and Random are not really chance: the same place in a song always gives the same value, so an export sounds like the playback.
- The wheel arrives as a hidden [parameter](parameters-and-saved-state.md), because VST3 has no plain controller messages.

A [setup](setups.md) brings its own values for the players and most main knobs, and takes the modulation on them away. Modulation on Volume, Dry/Wet, the synth and the sampler stays, like those knobs themselves.

## In the code

[src/mod.h](../../../src/mod.h) and `Plugin::apply` in [src/plugin.cpp](../../../src/plugin.cpp) for the sound, [ui/mod.js](../../../ui/mod.js) for the window. The shapes exist in both, and `tests/lfo.sh` compares them. The browser prototype has no modulation.

## Open questions

- Should the 16 free [host parameters](host-parameters.md) become macros of the user's own, as further sources?
