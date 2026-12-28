---
title: "Resonant bodies"
type: entity
created: 2026-12-28
modified: 2026-12-28
schema_version: "1.4.0"
term: "Resonant body"
definition: "What a player's sound rings in: string, bowed metal, glass, choir or breath"
aliases: ["Body"]
coined: "2026-12-28 (version 1.0.0)"
history:
  - "2026-12-28 20:46 hlavamir"
---

# Resonant bodies

> What a player's sound rings in. A body is excited by the player's grains and tuned to its notes, so the original instrument can no longer be recognized.

| Body | How it is made |
|---|---|
| Giant string | A tuned delay line that feeds itself through a low-pass filter, like a plucked string that never stops being bowed |
| Bowed metal | Six resonators at the uneven overtones of a metal bar (1, 2, 2.756, 4.07, 5.404, 8.933) |
| Glass | Six resonators at the uneven overtones of glass (1, 2, 2.32, 4.25, 6.63, 9.38) |
| Choir | Six even overtones, shaped by two vowel-like peaks that drift slowly |
| Breath | Mostly noise that follows the loudness of the sound, through six short resonators |

Every body adds a little noise that follows the loudness of the input, because pure resonators sound lifeless. In the bodies made of resonators, even and odd overtones lean to different sides, which makes them wide.

**Body amount** crossfades from the plain grains to the body at equal power. **Ring** is the time until the resonance has faded by 60 dB. **Brightness** weighs the upper overtones.

## Notes

Each player has ten places for ringing notes. A note that leaves the chord keeps ringing in its place while it is released. If all ten are taken, the quietest is faded out first and only then used again, so nothing is cut off. A change of body also fades out, changes and fades in.

A make-up gain matches the loudness of the body to what went in, but only while it is being played. Otherwise it would pull up the fading tail.

## In the code

`BODIES` and `Orchestra::bodyFx` in [src/engine.h](../../../src/engine.h). With [pitch bend and glide](../concepts/pitch-bend-and-glide.md) the bodies are retuned as well.
