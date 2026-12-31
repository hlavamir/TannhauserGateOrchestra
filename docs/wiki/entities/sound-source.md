---
title: "Sound source"
type: entity
created: 2026-12-28
modified: 2026-12-31
schema_version: "1.4.0"
history:
  - "2026-12-28 20:46 hlavamir"
  - "2026-12-31 19:55 hlavamir"
  - "2026-12-31 20:37 hlavamir"
---

# Sound source

> Where the players get their sound: another track, the built-in synth, or the built-in sampler.

All three write into the same input buffer, so the [players](player.md) can't tell them apart. Setups and Surprise me leave the sound source alone, because it belongs to what you play and not to the orchestra.

## External

Sound from another track, for example a hardware synth, through the side input. The notes still come from the plugin's own MIDI track. Without MIDI the [chord listener](chord-listener.md) works out the chord from the sound.

## Synth

A small subtractive synth, on from the start so that a new instrument makes a sound at once.

- Two waves (saw, square, triangle, sine), the second up to two octaves away, a sine sub an octave below, and noise.
- Left and right are detuned against each other, which gives width without a chorus.
- A 24 dB low-pass filter with resonance and one envelope for filter and loudness.
- Sixteen notes at once. Voices taken away fade out within about 12 ms.
- **Glide**, see [pitch bend and glide](../concepts/pitch-bend-and-glide.md).

The edges of saw and square are smoothed (polyBLEP), so high notes don't produce false tones.

## Sampler

One recording of up to two minutes, in any format the system can read. WAV, FLAC, MP3, M4A and AIFF work on macOS and Windows. Windows doesn't know AIFF, so the plugin reads it itself there, without compression only. CAF works on macOS only, so a song that uses one finds no recording on Windows. It is dropped onto the window or chosen from a dialog.

- When it is loaded by hand, its pitch is found with the YIN method at the loudest place and only accepted if two measurements agree. Otherwise the root note is set to middle C, and the ear decides.
- The loop melts its end into its beginning with a crossfade.
- Peaks are evened out to the same level, so every recording drives the players alike.
- It has the same filter and envelope as the synth.

The saved song holds the **path** of the recording, not the sound. If the file moves, the sampler reports it as missing.

## Timing

Notes start on their exact sample inside a block. The result does not depend on how the host cuts its buffers.

## In the code

[src/source.h](../../../src/source.h) for both, [src/sample_mac.mm](../../../src/sample_mac.mm) and [src/sample_win.cpp](../../../src/sample_win.cpp) read files, with [src/aiff.h](../../../src/aiff.h) for AIFF on Windows, [ui/source.js](../../../ui/source.js) is the tab.

## Open questions

- Should recordings be stored inside the song? Then nothing could go missing, but songs would grow a lot.
