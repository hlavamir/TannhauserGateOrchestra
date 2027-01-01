---
title: "Modulation"
type: entity
created: 2026-12-31
modified: 2027-01-01
schema_version: "1.4.0"
history:
  - "2026-12-31 16:56 hlavamir"
  - "2026-12-31 17:41 hlavamir"
  - "2027-01-01 19:43 hlavamir"
---

# Modulation

> Four LFOs, eight macros and the modulation wheel can move almost every knob. Two of them fit on each.

## The sources

**L1 to L4** are LFOs for the whole orchestra. Each has a shape, a speed and two switches:

| Setting | What it does |
|---|---|
| Shape | Sine, triangle, square, saw down, saw up, noise (smooth, after Ken Perlin) or random (steps) |
| Speed | The time for one turn. Noise and Random take a new direction or value every turn |
| Synced | Note lengths, locked to the position in the song. Free: seconds, running on its own |
| Bipolar | Moves a knob in both directions from where it stands. Unipolar: only in one |

**MW** is the modulation wheel of the keyboard. It only ever moves a knob in one direction.

**M1 to M8** are macros: knobs of the user's own, on a page of their own. They are [host parameters](host-parameters.md), so they can be automated and mapped. Each has a name and a polarity:

- Unipolar, as at the start, a macro gives 0 to 100%. At 0% it does nothing, so putting one on a knob changes no sound until it is turned.
- Bipolar, it gives -100 to 100% and does nothing in the middle. Switching the polarity moves the macro so that it goes on giving the same, and the sound stays. Only a bipolar one below its middle can't be kept and goes to 0.
- An empty name shows as "Macro 1" to "Macro 8". A name has up to 24 characters.
- The page lists what each macro moves.

A macro can't be moved by another source itself. That keeps the order clear in which everything is worked out.

They are not the LFOs every [player](player.md) has for its filter, position and volume. Those stay, and the main knob Motion scales only those.

## On a knob

The sources stand in the row under the keys. Dragging one onto a knob gives it one of the two places there. Dragging its label up or down with the right mouse button, or with Control held, sets how far it moves the knob, from -100% to 100% of the knob's whole way. With the left button it goes to another knob, or anywhere else to remove it. Delete removes the selected one. Two buttons, because one can't tell a change of range from taking the label away.

Around the knob, one ring per place shows the range, and its bright part reaches to where it is right now. The first ring starts where the knob stands. The second starts where the first one is at that moment, so the end of its bright part is the value the sound really has.

Two places are enough for most sounds and still readable at the size of a player's row. Free places only show while something is being dragged, so a window without modulation looks as quiet as before.

**Which knobs.** All without steps, the speeds of the LFOs included. Not the end and the loop of a [recording](sound-source.md), because moving them while they play would click. The start only counts when a note begins.

## How it works

Modulation sits between the settings and the [engine](sound-engine.md). Once per block it works out where each source is, moves the values and hands them over. So the engine knows nothing about it, the knob keeps the value it was set to, and the host and [automation](host-parameters.md) only see that one.

- Values move along the knob's way, not in plain numbers. On a frequency, the same amount is the same interval everywhere.
- Hard edges of square, saw and random are rounded within about 20 ms, and the steps of a wheel or a macro too. Without that, several knobs jumping at once clicked.
- Noise and Random are not really chance: the same place in a song always gives the same value, so an export sounds like the playback.
- The wheel arrives as a hidden [parameter](parameters-and-saved-state.md), because VST3 has no plain controller messages.

A [setup](setups.md) brings its own values for the players and most main knobs, and takes the modulation on them away. It also brings its own eight macros: names, polarity, resting place and what they move. If it uses one of the LFOs, it brings that LFO's settings too. Modulation on Volume, Dry/Wet, the synth and the sampler stays, like those knobs themselves, unless it came from a macro or from an LFO the setup now uses. **Store** and **Restore** include them.

## In the code

[src/mod.h](../../../src/mod.h) and `Plugin::apply` in [src/plugin.cpp](../../../src/plugin.cpp) for the sound, [ui/mod.js](../../../ui/mod.js) for the window. The shapes exist in both, and `tests/lfo.sh` compares them. The browser prototype has no modulation.

## Open questions

- Should the LFOs or the wheel be able to move a macro, and with it everything it moves?
