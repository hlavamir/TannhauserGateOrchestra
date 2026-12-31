---
title: "Host parameters and controllers"
type: entity
created: 2026-12-31
modified: 2026-12-31
schema_version: "1.4.0"
history:
  - "2026-12-31 11:37 hlavamir"
  - "2026-12-31 12:26 hlavamir"
  - "2026-12-31 13:00 hlavamir"
  - "2026-12-31 13:18 hlavamir"
  - "2026-12-31 13:28 hlavamir"
  - "2026-12-31 14:11 hlavamir"
  - "2026-12-31 15:43 hlavamir"
  - "2026-12-31 16:56 hlavamir"
---

# Host parameters and controllers

> The host sees 48 of the plugin's parameters, sorted so that controllers find them. Mapping is the host's job.

## The list

| Places | What |
|---|---|
| 1 to 8 | Alien, Motion, Attack, Distance, Room length, Space guard, Dry/Wet, Volume |
| 9 to 16 | Level of players 1 to 8 |
| 17 to 24 | Up/Down of players 1 to 8 |
| 25 to 32 | Width of players 1 to 8 |
| 33 to 40 | Solo of players 1 to 8 |
| 41 to 48 | Players 1 to 8 on or off |

Three more entries carry the sustain pedal, the pitch wheel and the modulation wheel, see [MIDI input](midi-input.md). They can't be automated.

**Why so few.** Ableton Live fills a plugin's panel by itself only up to 64 parameters. With more, the panel starts empty and every control has to be added by hand. The plugin has over 300, so it shows the ones that are played, and leaves room for 16 more.

**Why this order.** Controllers go through the list in banks of eight. So every bank is one row that belongs together. The first two are the most important ones, because some controllers reach no more than 16: the main knobs, then the level of each player.

Everything else is changed in the window only. It is saved with the song, but can't be automated, and the host doesn't record its changes for undo.

## Up/Down

It moves a [player's](player.md) high-pass and low-pass together, so the player lets through a lower or a higher part of the sound: darker or brighter, but with the same notes. The player keeps its shape and moves through the picture. The value says where it stands between the lowest and the highest place it can reach. So it follows from the two filters: when one of them is changed in the window, the plugin works Up/Down out again and tells the host. It isn't saved for the same reason. A player that already fills the whole range can't move.

## In the window

When the host moves one player, the window selects that player. It stays with it while the movement goes on, so two that move at the same time don't make it jump, and it never does so while the mouse is in use. The plugin can't tell a hand on a controller from automation.

## In the code

`hosted`, `placeOf` and `moveTo` in [src/params.h](../../../src/params.h), `Plugin::setParamNormalized` and `Plugin::process` in [src/plugin.cpp](../../../src/plugin.cpp), `moved` in [ui/plugin.js](../../../ui/plugin.js).

## In Ableton Live

Tried in Live 12 on 2026-12-31: the panel fills by itself with all 48, a Launch Control XL 3 in its DAW mode moves the selected device with its two upper rows of encoders and shows the names, and Live notices when a setting outside the list has changed.

A MIDI mapping can't be delivered with a plugin, but an Instrument Rack can. The one in `racks/` has the same first 16 on its macros, so a controller finds them no matter whether the rack or the plugin in it is selected. Live keeps a list of the parameters in the rack, in its own order. [tools/rack.py](../../../tools/rack.py) puts that list and the macros right, and refuses a rack that holds a folder path, because Live and the plugin's own state can carry some.

Live saves MIDI mappings with the song only, not with a rack or a device. A template set or a controller that follows the selected device gets around that. For the Launch Control XL 3 there is also a [direct connection](launch-control.md).

## Open questions

- Does Live count the three entries for pedal and wheels towards its 64? It matters once 16 more are added.

## History

- 2026-12-31: the list took over the layout of the direct connection to a [Launch Control XL 3](launch-control.md), which is now off by default.
- 2026-12-27 → 2026-12-31: the host saw all parameters.
