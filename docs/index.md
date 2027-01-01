# Tannhäuser Gate Orchestra — Index

How the plugin works and why it is built this way. New here? Start with [the plugin](wiki/entities/tannhauser-gate-orchestra.md), then [design decisions](wiki/concepts/design-decisions.md).

## Entities

- [Tannhäuser Gate Orchestra](wiki/entities/tannhauser-gate-orchestra.md) — the plugin as a whole
- [Sound engine](wiki/entities/sound-engine.md) — from the input to the output, block by block
- [Player](wiki/entities/player.md) — one of the eight voices, its settings and the knobs for all of them
- [Resonant bodies](wiki/entities/resonant-bodies.md) — string, metal, glass, choir, breath
- [Space guard](wiki/entities/space-guard.md) — keeps players from piling up
- [Sound source](wiki/entities/sound-source.md) — another track, the synth or the sampler
- [MIDI input](wiki/entities/midi-input.md) — notes, pedal and wheel, from the track
- [Host parameters and controllers](wiki/entities/host-parameters.md) — what the host can move, and why only that
- [Launch Control XL 3](wiki/entities/launch-control.md) — a direct connection past the host, off by default
- [Chord listener](wiki/entities/chord-listener.md) — finds the chord when there is no MIDI
- [Chord display](wiki/entities/chord-display.md) — chord names and Camelot codes
- [Tonnetz](wiki/entities/tonnetz.md) — a map in which chords are triangles, with a camera
- [Setups](wiki/entities/setups.md) — the five orchestras and Surprise me
- [Modulation](wiki/entities/modulation.md) — four LFOs, eight macros and the wheel, on any knob
- [Parameters and saved state](wiki/entities/parameters-and-saved-state.md) — the table, the format, old songs
- [Plugin window](wiki/entities/plugin-window.md) — a web page inside the plugin
- [Visualizer](wiki/entities/visualizer.md) — players as lights on film
- [Test suite](wiki/entities/test-suite.md) — what is measured and what was learned

## Concepts

- [Design decisions](wiki/concepts/design-decisions.md) — the choices behind it, with reasons
- [Fluid chord changes](wiki/concepts/fluid-chord-changes.md) — releases, returning notes, short gaps
- [Pitch bend and glide](wiki/concepts/pitch-bend-and-glide.md) — how late players bend in time
- [Wandering and patterns](wiki/concepts/wandering-and-patterns.md) — players that move through the chord
- [Latch and note following](wiki/concepts/latch-and-note-following.md) — from keys to one chord
- [One engine in two languages](wiki/concepts/one-engine-two-languages.md) — JavaScript and C++, sample by sample
- [Real-time safety and speed](wiki/concepts/real-time-safety-and-speed.md) — never late, and what costs what
