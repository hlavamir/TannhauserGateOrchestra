---
title: "Sound engine"
type: entity
created: 2026-12-28
modified: 2026-12-31
schema_version: "1.4.0"
history:
  - "2026-12-28 20:46 hlavamir"
  - "2026-12-31 14:11 hlavamir"
  - "2026-12-31 14:51 hlavamir"
  - "2026-12-31 15:55 hlavamir"
---

# Sound engine

> The part that makes the sound: a block-based engine in one C++ header that sends the input through eight players and a shared room.

The engine is the class `Orchestra`. It knows nothing about VST3, windows or files: it gets a block of stereo sound, the settings and the current notes, and returns a block of stereo sound. The same engine exists in JavaScript for the browser, see [one engine in two languages](../concepts/one-engine-two-languages.md).

## Blocks

It always works in blocks of the same length, whatever buffer size the host uses: 64 samples up to 60 kHz, 128 up to 120 kHz, 256 above. That is about 1.3 ms each time. The [plugin](tannhauser-gate-orchestra.md) collects incoming samples until a block is full. This costs one block of delay, but the sound does not depend on the host's buffers. Together with the limiter's look-ahead the delay is one and a half blocks, 2 ms. Up to version 1.8.1 blocks were twice as long and the delay was 4 ms. Halving them cost less than a tenth more processor time; even shorter blocks would cost more and save less.

Settings change once per block and are then drawn as a ramp across it, so moving a knob makes no steps. The rates of these smoothers are written for two blocks; `ease()` turns them into the rate for one.

## The way of the sound through a player

```mermaid
flowchart LR
  A[Tape] --> B[Grains, octave] --> C[Note focus] --> D[Body] --> E[High-pass, low-pass] --> F[Auto level, envelope] --> G[Space guard EQ] --> H[Pan, width] --> I[Distance]
  B -- feedback --> A
  I --> J[Direct sound]
  I --> K[Shared room]
```

1. **Tape.** Every player records the input into its own circular memory of about 5.5 seconds. Feedback writes the player's grains back onto it, softly saturated, up to 85%.
2. **Grains.** Short overlapping pieces of the tape, 20 ms to 1 s long, up to 32 at a time. Each fades in and out, sits at its own place in the stereo picture and is detuned by up to 5 cents. Reading faster or slower gives the octave. Start times vary, so no rhythm is heard. Pieces can run backwards.
3. **Note focus.** A player that follows a single note runs its sound through eight narrow resonators at that note's harmonics. A note can't be cut cleanly out of a chord, so this brings it forward and lets some of the rest through.
4. **Body.** One of the [resonant bodies](resonant-bodies.md), tuned to the player's notes.
5. **Filters.** A high-pass, then a low-pass with resonance and an LFO.
6. **Auto level and envelope.** A player that is filtered down to a thin slice is raised, so it is still heard. Its [envelope](player.md) decides how it comes in and leaves, and an [arp](../concepts/wandering-and-patterns.md) repeats that at every step.
7. **Space guard EQ.** Eight bands, turned down where players collide, see [Space guard](space-guard.md).
8. **Place.** Pan, width and distance. A distant player is darker, sends more to the room and has less direct sound.

## Room

All players share one reverb: eight delay lines between about 50 and 100 ms that feed each other through a Householder matrix, behind four diffusing all-pass filters. The lines are slowly modulated, so the tail doesn't ring at fixed pitches. Its length goes from 1 to 15 seconds.

## End of the chain

Dry and wet sound are mixed at equal power. At the usual volume of 80%, fully dry is exactly as loud as the input. A limiter sees peaks 0.7 ms before they arrive and turns down smoothly, so loud chords don't clip; it holds the output below about -1 dB.

After 8 seconds of complete silence the engine rests and costs almost nothing.

## In the code

[src/engine.h](../../../src/engine.h): `Orchestra::process`, `Orchestra::player`, `Room`, `Orchestra::limiter`. Note changes are in `Orchestra::chord`, see [fluid chord changes](../concepts/fluid-chord-changes.md).
