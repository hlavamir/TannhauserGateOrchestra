# Developer notes

## Build

You need a Mac with CMake, Ninja, Node, Apple's command line tools and the VST 3 SDK next to this folder:

```sh
git clone -b v3.8.1_build_84 https://github.com/steinbergmedia/vst3sdk.git ../vst3sdk
git -C ../vst3sdk submodule update --init base cmake pluginterfaces public.sdk
cmake -S . -B build/mac -G Ninja && ninja -C build/mac plugin
```

The plugin is then in `build/mac/Tannhauser Gate Orchestra.vst3`. Inside the window its name is written with "ä", everywhere else with "a".

## Commands

| Command | Does |
|---|---|
| `tools/install.sh` | Builds, checks and copies the plugin to `~/Library/Audio/Plug-Ins/VST3` |
| `tests/run.sh` | Steinberg's validator plus sound, state and listening checks, about 30 seconds |
| `tests/window.sh` | Opens test windows for about a minute and a half: drives the interface, resizes it while watching the screen, checks the latch and the Sound source tab |
| `tests/compare.sh` | Checks that the C++ engine gives the same samples as `ui/dsp.js` |
| `tests/clicks.sh` | Searches every setup for clicks (part of `run.sh`) |
| `build/mac/host old <plugin> <older plugin>` | Do songs saved with an older version open and sound the same |
| `build/mac/host pictures <plugin> <prefix>` | Takes the pictures for the README |
| `node tools/build_ui.js web build/web.html` | A version for the browser with the same interface and players, without the synth and sampler |

## Versions

The version is in `VERSION` and nowhere else. Every fix raises the last number, every feature the middle one. Commit the change, then:

```sh
tools/release.sh fix "What is fixed"
tools/release.sh feature "What is new"
```

This raises the version, notes the change in `CHANGELOG.md`, runs the checks, builds the zip, and publishes it on GitHub with a tag. If a check fails, nothing is published.

## How it is made

- `src/engine.h` is the sound engine, a port of `ui/dsp.js`. Change both together; `tests/compare.sh` tells you if they drift apart.
- `src/params.h` lists every parameter once. Saved projects depend on its order, so only add at the end of a list.
- `src/source.h` is the synth and the sampler, `src/sample_mac.mm` reads audio files, `ui/source.js` is their tab. They write into the players' input buffer, exactly where sound from outside arrives. Notes start on their exact sample.
- Recordings are saved as a path, not as sound: a set needs the file to stay where it is. Two minutes at most. On loading by hand the root note is detected (YIN); when a set opens nothing is changed.
- The plugin does not connect to a keyboard directly unless asked to (Keyboard: Off), because its track already brings the notes. If a key arrives both ways within 60 ms it plays once.
- `src/detect.h` hears chords when no MIDI arrives. `src/plugin.cpp` is the VST3 side, `src/view_mac.mm` the window.
- `src/midi_mac.mm` connects a keyboard and a Launch Control XL 3 (custom mode 4) directly, without routing in the host.
- Store and Restore keep one complete state inside the plugin (`Plugin::store`), recording included, but not Latch, Notes from, the pedal and Hear original only. It is the last part of the saved state; sets from before 1.1 end before it.
- The window is one fixed layout of 1040 x 860 that is scaled as a whole. While its size changes the finished picture is stretched; the page is laid out again once the size rests (`settle` in `src/view_mac.mm`).
- Wandering players (`Orchestra::roam`): free timing varies between half and one and a half times the set time; synced timing follows the host's song position, tempo and time signature, and keeps counting at the last tempo while the song stands still. `host wander` measures it in the sound.
- Latch (on by default) keeps the last chord until the next one is played. A note let go while other keys stay down leaves after 0.2 seconds (`Plugin::follow`). The synth and sampler keep sounding with it (`Plugin::sounding`) until the next chord, "Release", latch off, or the song being stopped.
- Page snapshots are no proof of what is on the screen: they paint a background even where the window shows through. `host resize` reads the real screen.
- The film look is `ui/film.js`: the players are lights, drawn by a few shader passes.
- `ui/` is the interface: `ui.js` is shared, `web.js` and `plugin.js` connect it to the browser or the plugin.

Tests use a pretend keyboard and controller (`FO_MIDI_TEST`), never real MIDI ports.
