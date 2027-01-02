---
title: "Launch Control XL 3"
type: entity
created: 2026-12-28
modified: 2027-01-02
schema_version: "1.4.0"
history:
  - "2026-12-28 20:46 hlavamir"
  - "2026-12-31 13:28 hlavamir"
  - "2027-01-01 21:05 hlavamir"
  - "2027-01-02 18:45 hlavamir"
---

# Launch Control XL 3

> A Novation Launch Control XL 3 can control all players directly, past the host. Off until a channel is chosen in the window.

What each control does is in the [README](../../../README.md#launch-control-xl-3). This page is about how it works. The usual way for a controller is through the [host parameters](host-parameters.md); this one adds faders, buttons and the third row of encoders without any mapping.

- **Top encoders are the macros.** So they do what the chosen [setup](setups.md) has made for them, and the rings show where each [macro](modulation.md) stands. A bipolar macro finds its exact middle, which lies between two of the 128 steps. The main knobs are not on the unit, neither in this mode nor in its DAW mode, which has the macros and the levels through the [host parameters](host-parameters.md). A macro can move them.
- **Off by default.** The choice is in the row under the keys, and only shows when a unit is connected or a channel is set. While it is off, the plugin opens no MIDI input. The channel is saved with the song.
- **By channel.** The plugin listens to one channel and leaves the others alone. In the factory layout custom mode 4 sends on channel 4.
- **One orchestra per channel.** Several can be played with a custom mode each. A channel chosen in the window is taken from whoever has it. A copy of a track, or a song that opens later, doesn't take it: the first one keeps it, the other goes back to off.
- **No jumps.** A fader that doesn't stand where the value is moves the value in proportion, so both meet at the ends of the travel. The first message after connecting only tells where the control stands.
- **Buttons** work whether they send on and off per press or change with every press. Held longer than 0.6 seconds, they only work while held.
- **Feedback.** The plugin sends its values back, for encoder positions and button lights. It ignores what comes back as an echo of its own messages. The unit reports its mode on its second MIDI port, but only when it changes. While it shows another mode than the one that was heard on the channel, it gets no values.
- **Selection.** Moving a control selects its player, the same way as a movement from the host.
- **Automation.** Everything it moves is a [host parameter](host-parameters.md), and arrives at the host as a proper gesture that ends half a second after the control has come to rest. So it can be recorded.

## In the code

`control`, `shows` and `tick` in [src/xl3_mac.mm](../../../src/xl3_mac.mm), `Plugin::turn` and `Plugin::settle` in [src/plugin.cpp](../../../src/plugin.cpp). The connection uses CoreMIDI, so it only exists on macOS.

## Open questions

- Do the encoder positions and button lights always follow the plugin? This is tested with a pretend controller.

## History

- 2026-12-27 → 2026-12-31: on by itself whenever a unit was connected, and fixed to custom mode 4.
- 2026-12-31: removed on the development branch in favour of the host's own mapping, and brought back the same day as a choice.
- 2027-01-01: the top encoders turn the macros. Before, they turned the eight main knobs.
