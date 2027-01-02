---
title: "Setups"
type: entity
created: 2026-12-28
modified: 2027-01-02
schema_version: "1.4.0"
term: "Setup"
definition: "A complete arrangement of all eight players, the main knobs and the eight macros"
aliases: ["Preset"]
coined: "2026-12-28 (version 1.0.0)"
history:
  - "2026-12-28 20:46 hlavamir"
  - "2027-01-01 20:40 hlavamir"
  - "2027-01-01 22:39 hlavamir"
  - "2027-01-02 11:56 hlavamir"
  - "2027-01-02 18:02 hlavamir"
---

# Setups

> The sixteen orchestras that come with the plugin, eight classical and eight experimental, and Surprise me, which makes up a new one.

| Classical | Character |
|---|---|
| Full orchestra | A string drone, a low brass growl, choir, a wandering metal voice, glass and high strings on top. The starting point |
| String section | Strings only, seated from left to right as on a stage |
| String quartet | Four near, narrow players over a drone. Three more are silent until a macro brings them in |
| Slow brass | Few bodies: dark filters that open slowly with their LFOs |
| Woodwinds | Choir bodies as reeds, breath as flutes, one flute wandering |
| Cathedral choir | Choir bodies in all positions, a room of nine seconds |
| Pizzicato | Sustain at 0 and a short decay, started again by [arps](../concepts/wandering-and-patterns.md) in time with the song |
| Harp and celesta | Wandering players as harp and celesta, over soft strings |

| Experimental | Character |
|---|---|
| Glass choir | Vowels below, glass above, a long room |
| Bowed metal | Mostly metal with long rings, slow and wide |
| Broken tape | Short and backward grains, feedback, sudden entries |
| Event horizon | Two drones, one of them metal, backward grains of almost a second, a room of fourteen |
| Solar wind | Breath through resonant filters that wander across the picture |
| Lost satellite | Narrow, resonant blips at random steps, with echoes, over a hum |
| Pulsar | Arps at different note lengths against each other, the lowest one in the deep bass |
| Tears in rain | Drops of glass and metal at free, uneven times over a dark pad |

A setup changes the [players](player.md), the main knobs and the [macros](modulation.md). It leaves the [sound source](sound-source.md), Volume, Dry/Wet, Latch and other playing controls alone, and everything the song automates, see [automation and setups](host-parameters.md).

## Habits

**Every setup stands on a drone.** At least one player, usually the first, takes the lowest note into an [absolute octave](player.md) from E0, so there is sound between 41 and 78 Hz wherever one plays. It is slow, near, and its filter breathes. `DEEP` in the code is the common ground, and each setup gives it a body of its own: string, metal, choir, breath or none. It plays at almost full level and all the others about 2 dB below what is written in their rows, because the ear needs much more energy at the bottom to hear a balance. Until 1.9.5 the lowest player was only an octave below the hands and as loud as the middle, which sounded thin.

The lowest voice stays narrow and in the middle. High players are wide and far away. Every player has slightly different LFO speeds, so nobody moves in step. Players that follow the lowest note have a shorter release, because overlapping bass notes get muddy quickly.

## The macros of a setup

- All rest at 0%, bipolar ones in their middle. So a setup sounds as it is meant to until someone turns them.
- The first is the brightness, under one name or another, the last one the strangest.
- Some bring in players that are silent at first, like the organ of Cathedral choir.
- Brightness has to work with any sound source. Opening a low-pass does nothing if the source has no treble, so it also changes the brightness of the bodies and takes low end away.

## Surprise me

Not a seventeenth setup. It draws new players within sensible limits each time, and its name only stays in the menu while its result is loaded. Its macros are always the same eight, which suit any player.

## How they are checked

`host presets` plays a chord progression through every setup, once as it is and then with each macro turned all the way. All setups must be about equally loud, and every macro must change something one can hear: the balance of ten bands, the width, how it moves, the texture of the grains, or how fast it starts. Nothing may overload, not even with all eight turned up. Below 90 Hz every setup must be about as strong as the loudest octave in the middle, also when the same chords are played two octaves higher. The build refuses a setup that moves a knob that can't be moved, one knob from more than two places, or has a setting without a value. See [test suite](test-suite.md).

What this can't check is whether a setup is beautiful.

## In the code

[ui/presets.js](../../../ui/presets.js), loading in [ui/mod.js](../../../ui/mod.js) (`bring`), Surprise me in [ui/ui.js](../../../ui/ui.js).
