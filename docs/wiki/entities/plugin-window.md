---
title: "Plugin window"
type: entity
created: 2026-12-28
modified: 2027-01-01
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
  - "2026-12-31 21:09 hlavamir"
  - "2027-01-01 19:43 hlavamir"
---

# Plugin window

> The window is a web page inside the plugin: HTML, CSS and JavaScript in one file, shown by the system's own web view: WebKit on macOS, WebView2 on Windows.

## Why a web page

The first prototype ran in a browser, and the interface was good enough to keep. The same files now build both versions, see [design decisions](../concepts/design-decisions.md). The page is built into the plugin, loads nothing from the network, and may not navigate anywhere. The only two links, in the **Support** menu, open in the user's own browser.

## Talking to the plugin

| Direction | What |
|---|---|
| Page to plugin | Changed parameters, start and end of a gesture, clicked keys, Store, Restore, Release, resizing |
| Plugin to page, 30 times a second | Changed parameters, the level, place and band energies of each player, the notes in use, messages for the status line |

Nothing is sent while the window is covered or hidden. Moving more than 60 parameters at once counts as loading a setup: the host is told once instead of a hundred times.

## Layout

One fixed layout of 1360 x 850 points is scaled as a whole, from 952 to 3400 points wide, always in the same shape: 16:10. From top to bottom: name, setups, Store/Restore, the original sound and Support; picture, main knobs and [Tonnetz](tonnetz.md); the tabs in a plain list on the left, with their settings beside them; keys; and the footer row: Latch and the controller on the left, then the sources of [modulation](modulation.md), then messages, and on the right the [chord](chord-display.md) and the version.

Up to 1.7 the layout was 1040 x 860. A song from then opens with its contents at the same size, so the window is wider, unless it was already wider than the new layout.

The interface steps back behind the picture on purpose: quiet lines on near-black, colour almost only as light. Yellow means "active". The tabs have no frame and no background: the chosen one is nearly white and has a small arrow towards its settings, the others are dim. A version with frames and surfaces was tried and looked overloaded.

## Resizing without tearing

The page draws in another process, some frames behind the window. If it were laid out anew at every step, window and content would drift apart. So while the size changes, the finished picture is stretched. Once the size has rested, a still image covers the page, the page is laid out for the new size, and the cover goes away.

The mouse position comes from the system, not from the page, because positions in the page are measured from the very window that is changing.

## Living inside a host

- Only arrows, page up and down, tab, return, escape and delete stay in the window. Delete removes [modulation](modulation.md); in the host it would delete the plugin. All other keys go on to the host, so the space bar still starts the song. The only exception is the name of a [macro](modulation.md): while it is being typed, the page tells the plugin, and all keys stay here.
- On a Mac, class names are unusually long. Objective-C classes share one name space in the host, and two plugins with the same class name would get in each other's way.
- If the system ends the page's process, the page is loaded again.

## On Windows

The web view is Microsoft's WebView2. It is part of Windows 11. If it is missing, the window says so and links to the download; the sound works without it.

- **It starts late.** The browser comes up step by step, more than a second in all, and the window may be closed at any point of it. Everything the browser may still call holds a small object that knows whether the window is still there. If one is left when the host unloads the plugin, the code stays in memory.
- **It stays ready.** An empty page that nobody sees keeps the browser running once a window was open, and for ten minutes after the last one was closed. The next window then can be seen after about 0.7 seconds. Meanwhile the browser takes some 200 MB. It leaves with the plugin.
- **One request slows it down on the first Windows 11** (build 22000). The browser asks Windows to favour its processes while the host is in front. That version refuses, but reads the whole program file of the host each time to find out. With the 117 MB of Live 12 that takes a third of a second or more, several times in a row, and nothing else gets through to the page: the window needed 5 seconds to open. There the plugin tells the browser to do without (`options` in [src/view_win.cpp](../../../src/view_win.cpp)). On all versions the page lies beside the window until it is ready, because hiding and showing it causes the same request. `tests/win.sh bighost` tries it with a test program as big as Live.
- **Pixels and points.** Windows hosts count in pixels. The page, the song and all limits count in points, so a song from a Mac opens at the same size. How many pixels a point has comes from the host, or from Windows if the host says nothing. If the size in the song doesn't fit on the screen, the window opens smaller, and the song keeps its size until somebody changes it.
- **Keys.** The browser reports shortcuts to the plugin by itself, but not letters and space. A short script, added in front of the page, catches those. Both go to the host's window as if it had the focus.
- **Covered windows.** The browser goes on drawing when another window covers it completely, for about 14% of a processor core. So the plugin looks for itself, four times a second, and lets the page's pictures wait.
- **Its folder.** The browser needs one, in the user's local application data. It runs in private mode, so nothing the user does stays there. Hosts can only share a browser if they treat high resolutions alike, so there is one folder for each kind of host.
- **The file dialog** runs on a thread of its own. The host goes on, and may even close the window or unload the plugin meanwhile.
- **Resizing** works like on the Mac, but inside the page. While the size changes, a script added in front of the page keeps the finished pictures and only stretches them. Once the size has rested for a quarter of a second, or the corner is let go, everything is drawn sharp again. Laid out anew at every step, the page followed about 22 times a second and felt slow in Live. Now it is about 50.
- **Dropped files** go to the page, which passes them on to the plugin. Windows only asks the window directly under the mouse, and that belongs to the browser. A drop area of our own below it was never asked.

## In the code

[src/view_mac.mm](../../../src/view_mac.mm) and [src/view_win.cpp](../../../src/view_win.cpp) are the window, [src/bridge.h](../../../src/bridge.h) what they share, [ui/plugin.js](../../../ui/plugin.js) the bridge on the page's side, [ui/ui.js](../../../ui/ui.js) the interface, [tools/build_ui.js](../../../tools/build_ui.js) puts it into one file.
