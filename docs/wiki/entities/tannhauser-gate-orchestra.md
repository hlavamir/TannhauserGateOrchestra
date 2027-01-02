---
title: "Tannhäuser Gate Orchestra (the plugin)"
type: entity
created: 2026-12-28
modified: 2027-01-02
schema_version: "1.4.0"
history:
  - "2026-12-28 20:46 hlavamir"
  - "2026-12-31 11:37 hlavamir"
  - "2026-12-31 15:55 hlavamir"
  - "2026-12-31 19:30 hlavamir"
  - "2026-12-31 19:55 hlavamir"
  - "2026-12-31 21:09 hlavamir"
  - "2027-01-02 18:45 hlavamir"
---

# Tannhäuser Gate Orchestra (the plugin)

> A VST3 instrument for macOS and Windows that turns one sound into eight virtual players, each with its own part of the chord, its own body and its own place in the room.

You play a chord. Eight [players](player.md) listen to the same sound, and each makes something else of it: one keeps only the lowest note an octave down, one rings like bowed metal, one scatters the sound into fine grains far away in the room. Together they sound like an orchestra of instruments that don't exist.

## What it consists of

```mermaid
flowchart LR
  N[MIDI notes] --> P[Plugin shell]
  S[Another track, synth or sampler] --> T[Input]
  P --> E
  T --> E[Eight players]
  E --> G[Space guard]
  G --> R[Shared room]
  R --> M[Dry/Wet, volume, limiter]
  M --> O[Output]
  E -. levels .-> W[Window]
```

- **The sound:** the [sound engine](sound-engine.md) with its [players](player.md), [resonant bodies](resonant-bodies.md) and the [Space guard](space-guard.md). What the players work with comes from the [sound source](sound-source.md).
- **The notes:** [MIDI from the track](midi-input.md), or the [chord listener](chord-listener.md) when there is no MIDI. [Latch](../concepts/latch-and-note-following.md) decides how long they stay.
- **The window:** a [web page inside the plugin](plugin-window.md) with the [visualizer](visualizer.md) and the [chord display](chord-display.md).
- **What the host can move:** the 56 [host parameters](host-parameters.md), with any controller mapped there.
- **What is remembered:** [parameters and saved state](parameters-and-saved-state.md), and the [setups](setups.md) that come with it.

## Name

It comes from the "Tannhäuser Gate" in the closing speech of *Blade Runner*; Tannhäuser is also an opera by Wagner. Inside the window it is written with "ä", everywhere else with "a", because file names and plugin lists handle umlauts unreliably.

## Facts

| | |
|---|---|
| Format | VST3 instrument |
| Systems | macOS 11 or later, Apple silicon and Intel. Windows 10 or 11, 64 bit, Intel and AMD |
| Input | MIDI, and an optional stereo side input for sound from another track |
| Output | Stereo |
| Delay | 96 samples at 48 kHz (2 ms), reported to the host. 4 ms up to version 1.8.1 |
| Made with | C++17 and Objective-C++ on Steinberg's VST 3 SDK, HTML and JavaScript for the window |
| Licence | MIT |

Why it is built this way is in [design decisions](../concepts/design-decisions.md).

## Open questions

- It was made for and tried in Ableton Live 12. How it behaves in other hosts is not known.
- There is no Audio Unit version.
- On Windows it has only been tried on one computer, with Windows 11 and Ableton Live 12. Only four things differ between the systems, each in a file of its own: the window, the reading of audio files, the direct connection to a Launch Control, and a few calls to the system in `src/platform.h`. The direct connection is missing on Windows. The main thread there is the one on which the host makes the first plugin; a hidden window on it receives what other threads hand over. What the page and the plugin tell each other is shared.
