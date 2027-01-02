---
title: "Test suite"
type: entity
created: 2026-12-28
modified: 2027-01-02
schema_version: "1.4.0"
history:
  - "2026-12-28 20:46 hlavamir"
  - "2026-12-31 11:37 hlavamir"
  - "2026-12-31 12:26 hlavamir"
  - "2026-12-31 13:28 hlavamir"
  - "2026-12-31 14:11 hlavamir"
  - "2026-12-31 14:57 hlavamir"
  - "2026-12-31 16:56 hlavamir"
  - "2027-01-01 22:39 hlavamir"
  - "2027-01-02 18:03 hlavamir"
---

# Test suite

> The checks measure the sound itself: pitch, loudness, clicks and timing, in a small host that loads the finished plugin.

Commands are in [DEVELOPMENT.md](../../DEVELOPMENT.md#commands). This page says what they are for.

## What is checked

| Check | Question |
|---|---|
| Steinberg's validator | Does it follow the rules of VST3? 47 tests |
| `host render` | Levels, tuning, silence, state, odd buffer sizes, listening |
| `host automation` | Does the host see the right parameters, and does Up/Down keep a player's shape? |
| `host xl3` | Does a pretend [Launch Control](launch-control.md) move the right things, only on its channel, and only when switched on? |
| `host latch` | What do the players follow after the keys are let go? |
| `host source` | Synth and sampler, saved recordings |
| `host bend` | Pitch bend and glide, measured in cents |
| `host wander` | Does a wandering player move on the beat, and in the right order? Do players with an arp repeat on the beat? Does the envelope keep its times, and start again without a jump? |
| `tonnetz` | Does every chord get the closest place on the map, and does the camera take the short way? |
| `host mod` and `lfo` | Does [modulation](modulation.md) move what it should, is it saved, and does the window draw the shapes the engine plays? |
| `host presets` | Are all [setups](setups.md) equally loud, do they have deep bass wherever one plays, and does every one of their macros change something one can hear? |
| `host modwindow` | Does drag and drop work, and the Delete key? |
| `host ledwindow` | Does a setup leave automation alone? Once in a host like the standard describes, once in one that acts like Live |
| `clicks` and `fluid` | Are there clicks? Do chord changes and short gaps stay continuous? |
| `compare` | Do the C++ and the JavaScript engine give the same samples? |
| `host old` | Do songs from an older version open and sound the same? |
| `window.sh` | Does every control reach the plugin, does everything fit, does resizing stay clean? |
| `speed` | What needs the processor? |

## How it works

`host` is a small program that loads the built plugin as a music program would. It plays notes, moves parameters, reads the state back and measures the result. For the window it opens a real one and presses its controls with JavaScript.

## Things learned

- **Grains fall at random,** so a single take can be 3 dB louder or softer than the next. Checks of level or pitch take several and use the mean or the middle one.
- **Clicks** show up as jumps in the third difference of the signal, far above their quiet surroundings. A very short attack makes a small corner too, so click tests use a softer one.
- **Test tones must not share overtones.** A detector that decides which of four notes is playing gets confused when one is the octave or twelfth of another.
- **Snapshots of a web page are no proof** of what is on the screen: they paint a background even where the window shows through. The resize test reads the real screen.
- **"It fits" needs the longest values.** The window test tries every chord name and the longest entries in each column, and checks that no neighbour is squeezed.

Measuring doesn't replace listening. Whether a release or a pattern feels right is decided by ear.

## In the code

[tests/host.mm](../../../tests/host.mm) and the `.inc` files beside it, [tests/run.sh](../../../tests/run.sh), [tests/window.sh](../../../tests/window.sh).
