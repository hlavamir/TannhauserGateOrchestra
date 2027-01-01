---
title: "Chord listener"
type: entity
created: 2026-12-28
modified: 2027-01-01
schema_version: "1.4.0"
history:
  - "2026-12-28 20:46 hlavamir"
  - "2027-01-01 19:43 hlavamir"
---

# Chord listener

> Works out the chord from the sound alone, for when no MIDI arrives.

The bodies and single-note players need to know the notes. MIDI says it exactly; the listener is the fallback. It is only used with an [external sound source](sound-source.md), chosen with "Notes from" on the page of that source: Auto (MIDI as soon as it arrives), MIDI, or Listening.

## How it hears

1. About every 85 ms it analyses the last third of a second with a Fourier transform of 16384 points.
2. For each note from A1 to E6 it adds up the strength of the fundamental and the next four overtones.
3. It takes the strongest note, removes that note and its overtones from the picture, and looks again, up to six times.
4. Every note has a running confidence. A chord is only reported once the picture has settled.

In tests with 36 synthetic chords and three kinds of synth sound it found 170 of 171 notes, named none wrongly, and took 0.8 seconds on average.

## Fitting into real time

One large Fourier transform in a single audio buffer could make that buffer late. So the analysis is cut into about 40 small portions, two per block, see [real-time safety and speed](../concepts/real-time-safety-and-speed.md).

## Limits

- It hears a change about a quarter of a second late. The engine knows this and looks for the old chord that much further back on the tape.
- It corrects itself note by note. Only a really different chord counts as a new entrance, otherwise the players would keep starting over.
- Dense or noisy sounds are harder than the synthetic test chords.

## In the code

`Listener` in [src/detect.h](../../../src/detect.h). [ui/detect.js](../../../ui/detect.js) uses the same scoring on whole recordings in the browser version.
