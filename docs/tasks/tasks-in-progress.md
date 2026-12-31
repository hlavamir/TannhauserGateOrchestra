# Tasks in progress

Being worked on, or waiting for someone. See also: [ideas](ideas.md), [opened](tasks-opened.md), [closed](tasks-closed.md).

### 1. [Feature] Map controllers in the host

**Status:** opened 2026-12-31 (hlavamir), built on the branch `dev`. Waits for hlavamir: a test in Ableton Live.
**Problem:** the plugin only knew one controller, and showed the host so many parameters that Live's panel stayed empty.
**Fix:** a sorted list of 48 [host parameters](../wiki/entities/host-parameters.md); the direct connections to a controller and a keyboard are gone. Automation of anything else stops working, so this becomes version 2.0.0.
**Done when:** in Live the panel fills by itself, a controller moves the right things, pedal and pitch wheel still work, and older songs open. The release also needs new pictures for the README, because the row under the keys changed.

### 2. [Feature] Instrument Rack for Live

**Status:** opened 2026-12-31 (hlavamir). Waits for hlavamir: save the rack in Live, once #1 works there.
**Problem:** a MIDI mapping can't be delivered with a plugin. A rack with mapped macros can.
**Fix:** a rack with the eight main knobs on its macros, in the download. Before it is published: take out folder paths and anything else personal that Live wrote into it.
**Done when:** the rack from the zip opens on another computer and its macros work.
