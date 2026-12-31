---
title: "Chord display"
type: entity
created: 2026-12-28
modified: 2026-12-31
schema_version: "1.4.0"
history:
  - "2026-12-28 20:46 hlavamir"
  - "2026-12-31 12:26 hlavamir"
---

# Chord display

> Names the chord the players follow, in the row under the keys, together with its Camelot code.

## Name

A table lists 46 kinds of chord as intervals above the root, each with a cost for how unlikely it is as a reading. Every note is tried as the root. The cheapest reading wins; a root that isn't the lowest note costs extra. That is why C-E-G-A over C reads as C6 and over A as Am7.

If nothing fits, the lowest note is set aside and shown as a slash bass, as in Bbm7b5/E. In chords of four or more notes the fifth may be missing. Single notes and unknown chords show nothing: no name is better than a wrong one.

Roots are spelled the usual way (C#m but Db), and a slash bass in the spelling of its chord.

The name appears 70 ms after the notes have come to rest, because fingers never land at the same instant.

## Camelot code

The Camelot wheel numbers the keys around the circle of fifths: 8B is C major, 9B is G major, 8A is A minor. Neighbours mix well, which is why DJs use it.

The codes stand for **keys, not chords**. The display shows the code of the key that has this chord as its home. That is not necessarily the key of the song. Chords without a plain major or minor triad (sus, dim, aug, bare fifths) have none.

The [Tonnetz](tonnetz.md) shows the same chord as a shape.

## In the code

`readChord` and `camelot` in [ui/chord.js](../../../ui/chord.js), examples in [tests/chord.js](../../../tests/chord.js).
