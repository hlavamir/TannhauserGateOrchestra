---
title: "Tonnetz"
type: entity
created: 2026-12-31
modified: 2026-12-31
schema_version: "1.4.0"
history:
  - "2026-12-31 12:26 hlavamir"
  - "2026-12-31 13:00 hlavamir"
  - "2026-12-31 15:04 hlavamir"
---

# Tonnetz

> A map of the notes in which chords are triangles, beside the main knobs. A camera follows the chord that is played, and a click plays one.

## The map

One step to the right is a fifth (7 semitones), one step up right a major third (4), one step down right a minor third (3). So three neighbouring notes always form a chord: major if the triangle stands on its side, minor if it stands on its tip. Triangles that share a side share two notes, which makes them natural next chords. Their names are shown around the chord.

The map has no end. The same note comes back again and again, never closer than three steps.

## Which place is shown

A chord exists in endless places, and larger chords can be spread out in many ways. The plugin starts from every copy of every note near the camera and adds the other notes one by one, each where it lies closest to those already there. The closest group wins. Among equal ones it is the one nearest to the camera, so the way from chord to chord stays short. For C to A minor it is little more than half a step.

Chords that aren't made of triangles still have a shape: an augmented or a diminished chord is a line. The root has a ring around it if the [chord display](chord-display.md) knows the chord, and the notes are spelled to fit it.

## The camera

It glides after the middle of the group like something on a soft spring, and comes to rest after about a second and a half. All triangles that touch the chord stay in view. For wide chords it moves back a little. When the notes stop, the light fades and the camera stays.

The map has a drawing loop of its own that runs as fast as the screen, but only while something moves. So the camera stays smooth in [calm mode](visualizer.md), and a held chord costs nothing.

## A second keyboard

A click plays what lies under the mouse: a note, a line (two notes) or a triangle (a chord). Shift-click adds it to what is playing, or takes it away if it is already there. Triangles beside it stay whole: of two triangles side by side, taking one away removes only the note the other one doesn't need. A second click on the same place stops it.

- **As few voices as possible move.** Notes that sound already stay on their key, new ones come in close by. From C to A minor two of three voices stay.
- **A triangle also plays its root in the bass**, for the players that follow the lowest note.
- **What is clicked lights up where it was clicked**, even if the same notes would lie closer together elsewhere. Only when other notes arrive does the map look for the closest place again.

To the plugin these are the same as keys clicked on the keyboard: they are held, and saved with the song.

## In the code

`netPlace`, `netHit`, `netVoice`, `netPlay` and `netDraw` in [ui/tonnetz.js](../../../ui/tonnetz.js), checks in [tests/tonnetz.js](../../../tests/tonnetz.js).

## See also

- [Plugin window](plugin-window.md)
- [Latch and note following](../concepts/latch-and-note-following.md), for which notes count as the chord
