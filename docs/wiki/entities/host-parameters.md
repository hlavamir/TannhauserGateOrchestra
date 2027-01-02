---
title: "Host parameters and controllers"
type: entity
created: 2026-12-31
modified: 2027-01-02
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
  - "2027-01-01 19:43 hlavamir"
  - "2027-01-01 22:16 hlavamir"
  - "2027-01-01 22:39 hlavamir"
  - "2027-01-02 18:02 hlavamir"
  - "2027-01-02 18:28 hlavamir"
  - "2027-01-02 18:51 hlavamir"
---

# Host parameters and controllers

> The host sees 56 of the plugin's parameters, sorted so that controllers find them. Mapping is the host's job.

## The list

| Places | What |
|---|---|
| 1 to 8 | The eight macros of the user, see [modulation](modulation.md) |
| 9 to 16 | Level of players 1 to 8 |
| 17 to 24 | Alien, Motion, Attack, Distance, Room length, Space guard, Dry/Wet, Volume |
| 25 to 32 | Up/Down of players 1 to 8 |
| 33 to 40 | Width of players 1 to 8 |
| 41 to 48 | Solo of players 1 to 8 |
| 49 to 56 | Players 1 to 8 on or off |

Three more entries carry the sustain pedal, the pitch wheel and the modulation wheel, see [MIDI input](midi-input.md). They can't be automated.

**Why so few.** Ableton Live fills a plugin's panel by itself only up to 64 parameters. With more, the panel starts empty and every control has to be added by hand. The plugin has over 300, so it shows the ones that are played, and stays below that even if Live counts the three for pedal and wheels.

**Why this order.** Controllers go through the list in banks of eight. So every bank is one row that belongs together. The first two are the most important ones, because some controllers reach no more than 16: the macros, which do what the chosen [setup](setups.md) has made for them, then the levels of the players. The Launch Control XL 3 is one of them in its DAW mode: its two upper rows are the macros and the levels.

**The order is only a list.** Every parameter has an id of its own that never changes, and hosts save automation under it. So the list can be sorted anew without harm to saved songs.

**Names.** The macros carry the names the user gives them. When one changes, the plugin asks the host to read all names again (`kParamTitlesChanged`). Their values read from 0 to 100%, or from -100 to 100% while they are bipolar.

Everything else is changed in the window only. It is saved with the song, but can't be automated, and the host doesn't record its changes for undo.

## Automation and setups

A [setup](setups.md) gives almost every parameter a new value, and the user may have automated some of them. Three things keep that automation alive.

**What Live is told.** When a plugin reports new values (`kParamValuesChanged`), Live 12.2.6 switches off its automation, even for a parameter that has kept its value. When it reports new titles (`kParamTitlesChanged`), Live reads all values as well, passes the new ones on, and leaves the automation on. Single edits for each parameter keep it on, too, but then the track shows the lane of the last one. All this was tried in Live on 2027-01-02, one way after another. So the plugin reports only titles in Live, and values everywhere else, as the standard has it (`Plugin::readAgain`).

**What is left alone.** An automated parameter keeps its value when a setup arrives, or the sound would jump until the automation moves it again. A plugin can't ask its host what is automated, so this one remembers what the song has moved: changes while the song plays, or when it is put somewhere else while it stands still. What comes back from the plugin's own window doesn't count, and a hand in the window ends it. The list is part of the [saved state](parameters-and-saved-state.md).

**Live tells more.** Its automation arrives at any sample of a buffer, but a knob moved by hand at the first one. And when a song opens, the first buffer carries the automated parameters and no others. So in Live the plugin knows them before the song has played, and a knob that is turned while it plays isn't taken for automation. In other hosts it is, and then a setup leaves that parameter where it is. A controller behaves like a knob there: a macro turned with one goes back to rest with the next setup, tried on 2027-01-02.

## Up/Down

It moves a [player's](player.md) high-pass and low-pass together, so the player lets through a lower or a higher part of the sound: darker or brighter, but with the same notes. The player keeps its shape and moves through the picture. The value says where it stands between the lowest and the highest place it can reach. So it follows from the two filters: when one of them is changed in the window, the plugin works Up/Down out again and tells the host. It isn't saved for the same reason. A player that already fills the whole range can't move.

## In the window

When the host moves one player, the window selects that player. It stays with it while the movement goes on, so two that move at the same time don't make it jump, and it never does so while the mouse is in use. The window doesn't tell a hand on a controller from automation.

## In the code

`hosted`, `placeOf` and `moveTo` in [src/params.h](../../../src/params.h), `Plugin::setParamNormalized` and `Plugin::process` in [src/plugin.cpp](../../../src/plugin.cpp), `moved` in [ui/plugin.js](../../../ui/plugin.js).

## In Ableton Live

Tried in Live 12 on 2026-12-31: the panel fills by itself with all 48, a Launch Control XL 3 in its DAW mode moves the selected device with its two upper rows of encoders and shows the names, and Live notices when a setting outside the list has changed.

The eight macros were tried there on 2027-01-01 and work.

A MIDI mapping can't be delivered with a plugin, but an Instrument Rack can. The one in `racks/` has the main knobs and the level of each player on its 16 macros. It was saved before the plugin had macros of its own, so those are only reached by selecting the plugin in it. Live keeps a list of the parameters in the rack, in its own order. [tools/rack.py](../../../tools/rack.py) puts that list and the macros right, and refuses a rack that holds a folder path, because Live and the plugin's own state can carry some. Live opens a rack only if it is at least as new as the Live that saved it. This one was saved in 12.2.6, and 12.0 refuses it.

The rack is not in the download any more (since 2027-01-02): Live fills the panel by itself, and a controller reaches the first 16 controls without it, so it only added shortcuts.

Live saves MIDI mappings with the song only, not with a rack or a device. A template set or a controller that follows the selected device gets around that. For the Launch Control XL 3 there is also a [direct connection](launch-control.md).

## Open questions

- Live 12.2.6 on macOS shows new macro names after choosing a setup, Live 12.0 on Windows went on showing the old ones. Is it the version or the system?
- Does a song saved before 1.9.6 keep the old order of the panel in Live?
- Does Live count the three entries for pedal and wheels towards its 64? It matters if more than five are added.

## History

- 2027-01-01: the eight macros were added at the end, and moved to the beginning a few hours later. Before that the main knobs were 1 to 8 and the levels 9 to 16.
- 2027-01-02: the levels are 9 to 16 again, and the main knobs 17 to 24. The day before they had changed places, which took the levels away from controllers that reach 16. Live keeps the old order inside sets that are already saved.
- 2026-12-31: the list took over the layout of the direct connection to a [Launch Control XL 3](launch-control.md), which is now off by default.
- 2026-12-27 → 2026-12-31: the host saw all parameters.
