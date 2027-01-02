---
title: "Design decisions"
type: concept
created: 2026-12-28
modified: 2027-01-02
schema_version: "1.4.0"
history:
  - "2026-12-28 20:46 hlavamir"
  - "2026-12-31 11:37 hlavamir"
  - "2026-12-31 13:28 hlavamir"
  - "2026-12-31 17:05 hlavamir"
  - "2027-01-02 18:45 hlavamir"
---

# Design decisions

> The choices that shape the whole project, and why they were made.

**An instrument, not an effect.** It began as an audio effect. But the [bodies](../entities/resonant-bodies.md) need to know the notes, and a host gives a track's MIDI to its instrument, not to effects behind it. As an instrument the plugin gets the notes directly. Sound from outside comes in through a side input, and the built-in [synth and sampler](../entities/sound-source.md) make it playable on its own.

**Prototype in the browser first.** The sound engine was written in JavaScript and tried there before any plugin existed. It then became the reference for the C++ version, see [one engine in two languages](one-engine-two-languages.md).

**Steinberg's SDK directly, without a framework.** The plugin needs one format on one system, and its window is a web page. A framework such as JUCE would have brought a large dependency and its own licence terms for little use. The price: everything specific to macOS is written by hand.

**A web page as the interface.** It could be taken over from the prototype, and it is quick to change. The price is processor time and some care in the [window](../entities/plugin-window.md), since the page lives in another process.

**One shared harmony.** All players follow the same chord, and everything tuned follows it too. That is what makes eight strange sounds one orchestra.

**MIDI before listening.** Working out a chord from sound can go wrong, MIDI can't. So the [chord listener](../entities/chord-listener.md) is only the fallback.

**Mapping belongs to the host.** The plugin offers a short, sorted list of [host parameters](../entities/host-parameters.md), and any controller the host knows can use it. One exception: a [Launch Control XL 3](../entities/launch-control.md) can be connected directly, because no host mapping reaches all its 48 controls in every song without work. It is off by default, so nobody gets it by surprise.

**Collisions are solved per player.** See [Space guard](../entities/space-guard.md).

**Continuity before everything.** The result should flow, without sudden breaks, whatever the hands do. See [fluid chord changes](fluid-chord-changes.md).

**Modulation stays outside the engine.** The LFOs change the settings before the engine sees them, see [modulation](../entities/modulation.md). So both versions of the engine stay as they are, and a knob, the host and automation all keep the value that was set.

**Old songs keep opening.** Parameters are only added, never moved, see [parameters and saved state](../entities/parameters-and-saved-state.md).

**Everything under the MIT licence.** Only code and data whose licence allows this go into the repository. Code under the GPL, for example, can't be used.

**Small steps, each with a version.** Every fix and every feature is released on its own, after all checks have passed. Since 2027-01-02 a version always comes out for macOS and Windows together, built from the same commit.
