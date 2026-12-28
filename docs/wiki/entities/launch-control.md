---
title: "Launch Control XL 3"
type: entity
created: 2026-12-28
modified: 2026-12-28
schema_version: "1.4.0"
history:
  - "2026-12-28 20:46 hlavamir"
---

# Launch Control XL 3

> A Novation Launch Control XL 3 in custom mode 4 controls the players directly, with no MIDI mapping in the host.

What each control does is in the [README](../../../README.md#launch-control-xl-3). This page is about how it works.

- **No jumps.** A fader that doesn't stand where the value is moves the value in proportion, so both meet at the ends of the travel. The first message after connecting only tells where the control stands.
- **Up and down.** The middle encoders move high-pass and low-pass together. The player keeps its shape and moves through the picture, which matches what the [visualizer](visualizer.md) shows.
- **Buttons** work whether they send on and off per press or change with every press. Held longer than 0.6 seconds, they only work while held.
- **Feedback.** The plugin sends its values back, for encoder positions and button lights. It ignores what comes back as an echo of its own messages.
- **Selection.** Touching a control selects its player in the window.
- **Automation.** Movements arrive at the host as proper gestures, which end half a second after the control has come to rest. So they can be recorded.
- **One owner.** With several instances of the plugin, one has the controller. A click on its name in the window takes it over.

The unit reports its mode on its second MIDI port. In any mode but custom mode 4 the plugin ignores it, so other modes stay free for other uses.

## In the code

`control`, `set` and `tick` in [src/midi_mac.mm](../../../src/midi_mac.mm).

## Open questions

- Do the encoder positions and button lights always follow the plugin? This is tested with a pretend controller.
