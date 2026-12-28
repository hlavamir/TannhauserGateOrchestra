---
title: "Setups"
type: entity
created: 2026-12-28
modified: 2026-12-28
schema_version: "1.4.0"
term: "Setup"
definition: "A complete arrangement of all eight players and the main knobs"
aliases: ["Preset"]
coined: "2026-12-28 (version 1.0.0)"
history:
  - "2026-12-28 20:46 hlavamir"
---

# Setups

> The five orchestras that come with the plugin, and Surprise me, which makes up a new one.

| Setup | Character |
|---|---|
| Full orchestra | Low strings and choir, a wandering metal voice, glass and high strings on top. The starting point |
| Bowed metal | Mostly metal with long rings, slow and wide |
| Glass choir | Vowels below, glass above, a long room |
| Slow brass | Few bodies: dark filters that open slowly with their LFOs |
| Broken tape | Short and backward grains, feedback, sudden entries |

A setup changes the [players](player.md) and the main knobs. It leaves the [sound source](sound-source.md), Latch and other playing controls alone.

A few habits run through all of them. The lowest voice stays narrow and in the middle. High players are wide and far away. Every player has slightly different LFO speeds, so nobody moves in step. Players that follow the lowest note have a shorter release, because overlapping bass notes get muddy quickly.

**Surprise me** is not a sixth setup. It draws new players within sensible limits each time, and its name only stays in the menu while its result is loaded.

## In the code

[ui/presets.js](../../../ui/presets.js), Surprise me in [ui/ui.js](../../../ui/ui.js).
