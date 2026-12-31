---
title: "Plugin window"
type: entity
created: 2026-12-28
modified: 2026-12-31
schema_version: "1.4.0"
history:
  - "2026-12-28 20:46 hlavamir"
  - "2026-12-29 16:18 hlavamir"
  - "2026-12-29 21:08 hlavamir"
  - "2026-12-31 11:37 hlavamir"
  - "2026-12-31 12:26 hlavamir"
  - "2026-12-31 13:00 hlavamir"
  - "2026-12-31 13:10 hlavamir"
  - "2026-12-31 16:56 hlavamir"
  - "2026-12-31 18:42 hlavamir"
---

# Plugin window

> The window is a web page inside the plugin: HTML, CSS and JavaScript in one file, shown by the system's own web view.

## Why a web page

The first prototype ran in a browser, and the interface was good enough to keep. The same files now build both versions, see [design decisions](../concepts/design-decisions.md). The page is built into the plugin, loads nothing from the network, and may not navigate anywhere. The only two links, in the **Support** menu, open in the user's own browser.

## Talking to the plugin

| Direction | What |
|---|---|
| Page to plugin | Changed parameters, start and end of a gesture, clicked keys, Store, Restore, Release, resizing |
| Plugin to page, 30 times a second | Changed parameters, the level, place and band energies of each player, the notes in use, messages for the status line |

Nothing is sent while the window is covered or hidden. Moving more than 60 parameters at once counts as loading a setup: the host is told once instead of a hundred times.

## Layout

One fixed layout of 1360 x 850 points is scaled as a whole, from 952 to 3400 points wide, always in the same shape: 16:10. From top to bottom: name, setups, Store/Restore, the original sound and Support; picture, main knobs and [Tonnetz](tonnetz.md); the tabs in a plain list on the left, with their settings beside them; keys; and the footer row: everything about MIDI and then messages on the left, the sources of [modulation](modulation.md) in the middle, and on the right the [chord](chord-display.md) and the version.

Up to 1.7 the layout was 1040 x 860. A song from then opens with its contents at the same size, so the window is wider, unless it was already wider than the new layout.

The interface steps back behind the picture on purpose: quiet lines on near-black, colour almost only as light. Yellow means "active". The tabs have no frame and no background: the chosen one is nearly white and has a small arrow towards its settings, the others are dim. A version with frames and surfaces was tried and looked overloaded.

## Resizing without tearing

The page draws in another process, some frames behind the window. If it were laid out anew at every step, window and content would drift apart. So while the size changes, the finished picture is stretched. Once the size has rested, a still image covers the page, the page is laid out for the new size, and the cover goes away.

The mouse position comes from the system, not from the page, because positions in the page are measured from the very window that is changing.

## Living inside a host

- Only arrows, page up and down, tab, return, escape and delete stay in the window. Delete removes [modulation](modulation.md); in the host it would delete the plugin. All other keys go on to the host, so the space bar still starts the song.
- Class names are unusually long. Objective-C classes share one name space in the host, and two plugins with the same class name would get in each other's way.
- If the system ends the page's process, the page is loaded again.

## In the code

[src/view_mac.mm](../../../src/view_mac.mm) is the window, [ui/plugin.js](../../../ui/plugin.js) the bridge on the page's side, [ui/ui.js](../../../ui/ui.js) the interface, [tools/build_ui.js](../../../tools/build_ui.js) puts it into one file.
