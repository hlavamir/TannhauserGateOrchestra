---
title: "Latch and note following"
type: concept
created: 2026-12-28
modified: 2026-12-28
schema_version: "1.4.0"
history:
  - "2026-12-28 20:46 hlavamir"
---

# Latch and note following

> How keys that go down and up become the one chord that all players follow.

## Latch

On from the start: the last chord stays until the next one is played. It makes slow, evolving sound possible while the hands do something else.

- A new key replaces everything that was only latched.
- A key let go while others stay down is a change of chord. Its note leaves after 0.2 seconds. Fingers lifted together never take that long, so a complete chord stays complete.
- The built-in synth and sampler keep sounding with the latch. With sound from outside, only the notes stay; the sound itself ends when that instrument stops.
- It ends with the next chord, with Release, when Latch is switched off, or, with the built-in synth and sampler, when the song is stopped.

## Without latch

When a chord only gets smaller, the plugin waits 90 ms before it follows. Otherwise, at the end of a chord, all players would jump to the note of the slowest finger.

## Where the notes come from

In this order: keys clicked in the window, then MIDI, then the [chord listener](../entities/chord-listener.md). In Auto, MIDI takes over as soon as a note arrives. If only sound comes in for 8 seconds after the last key, the plugin listens again.

## In the code

`Plugin::follow` and `Plugin::note` in [src/plugin.cpp](../../../src/plugin.cpp). What the players do with a new chord is in [fluid chord changes](fluid-chord-changes.md).
