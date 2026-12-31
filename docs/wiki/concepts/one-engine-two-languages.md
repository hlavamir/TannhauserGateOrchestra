---
title: "One engine in two languages"
type: concept
created: 2026-12-28
modified: 2026-12-31
schema_version: "1.4.0"
history:
  - "2026-12-28 20:46 hlavamir"
  - "2026-12-31 14:11 hlavamir"
---

# One engine in two languages

> The sound engine exists in JavaScript for the browser and in C++ for the plugin, and a test makes sure both give the same samples.

The [sound engine](../entities/sound-engine.md) began as [ui/dsp.js](../../../ui/dsp.js) in a browser prototype. [src/engine.h](../../../src/engine.h) is a direct port. Ideas can be tried in the browser without building or restarting anything, and the port has an exact reference: if a sample differs, something is wrong.

## The rule

**Change both together, line by line.** That includes the order in which random numbers are drawn. Both use the same small generator with the same seed, so one extra call shifts everything after it.

## The check

`tests/compare.sh` runs all [setups](../entities/setups.md) and three rounds of random, extreme settings through both, with chord changes, bends and glides. The difference stays more than 110 dB below the signal. That is rounding, nothing more.

The random rounds find what the setups don't. They showed, for example, that resonators above the highest usable frequency kept their old state in one version and not in the other, which only mattered once a bend brought them back down.

## Limits

- The samples are the same at 48 kHz. At higher rates the C++ version uses longer blocks and adjusted smoothing, so timing and tone stay the same but not every sample.
- Synth and sampler exist only in C++. The browser version plays test chords, keys and recordings instead.

## Build the browser version

`node tools/build_ui.js web build/web.html`
