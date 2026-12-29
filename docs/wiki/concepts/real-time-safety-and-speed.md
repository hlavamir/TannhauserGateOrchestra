---
title: "Real-time safety and speed"
type: concept
created: 2026-12-28
modified: 2026-12-29
schema_version: "1.4.0"
history:
  - "2026-12-28 20:46 hlavamir"
  - "2026-12-29 21:08 hlavamir"
---

# Real-time safety and speed

> The audio thread never waits for anything, and the open window needs more processor time than the sound.

## Never late

At 48 kHz a block lasts 2.7 ms. If its calculation takes longer once, there is a click. So the audio thread doesn't allocate memory, doesn't take locks and doesn't call the system.

- Parameters, levels and notes pass between the threads as single atomic values.
- Notes from a [directly connected keyboard](../entities/midi-input.md) go through a ring buffer without locks.
- A new recording is loaded elsewhere and handed over as a pointer. The audio thread fades the voices that use the old one, swaps, and hands the old one back to be deleted.
- Large calculations are cut into portions, such as the Fourier transform of the [chord listener](../entities/chord-listener.md).
- Extremely small numbers in fading tails are treated as zero, because many processors calculate them slowly.

## What needs the processor

Think of the block as a frame budget: 2.7 ms for the sound, again and again. Measured on an Apple silicon laptop, with all eight players:

| Part | Share |
|---|---|
| Sound engine | About 2.5 to 3.5% of one core. The slowest block took around 0.3 of 2.7 ms |
| Synth | About 0.6% for a normal chord |
| Open window | About twice as much as the sound in the same measurement, most of it for drawing. In [calm mode](../entities/visualizer.md#calm-mode), less than half of that |

A music program's meter usually shows only the sound. The window works on other threads and the graphics processor, so it can't make the sound late, but it does use power. Close it when it isn't needed.

`tests/speed.sh` measures this on any machine.

## What made it faster

- Left and right, and all resonators of a body, are calculated side by side, so the compiler can use the processor's vector units.
- EQ bands of the [Space guard](../entities/space-guard.md) only run while they turn something down.
- Players that are off, and the whole engine in silence, do nothing.
- The [visualizer](../entities/visualizer.md) is drawn 30 instead of 60 times a second, and less in silence or when nobody uses the plugin. This was the largest single saving.
