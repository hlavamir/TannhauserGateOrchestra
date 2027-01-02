# Developer notes

## Build

You need a Mac with CMake, Ninja, Node, Apple's command line tools and the VST 3 SDK next to this folder:

```sh
git clone -b v3.8.1_build_84 https://github.com/steinbergmedia/vst3sdk.git ../vst3sdk
git -C ../vst3sdk submodule update --init base cmake pluginterfaces public.sdk
cmake -S . -B build/mac -G Ninja && ninja -C build/mac plugin
```

The plugin is then in `build/mac/Tannhauser Gate Orchestra.vst3`. Inside the window its name is written with "ä", everywhere else with "a".

### On Windows

You need Node, Git, the VST 3 SDK next to this folder as above, Microsoft's [WebView2 SDK](https://www.nuget.org/packages/Microsoft.Web.WebView2) (1.0.4443.33, a zip file, unpacked to `../webview2sdk`), and Visual Studio or its Build Tools (2019 is enough) with "Desktop development with C++" and "C++ Clang tools for Windows". Clang, because the engine uses a vector type that Microsoft's compiler doesn't know. CMake and Ninja come with them. In Git Bash:

```sh
tests/win.sh build
```

The plugin is then in `build/win/Tannhauser Gate Orchestra.vst3`.

## Commands

| Command | Does |
|---|---|
| `tools/install.sh` | Builds, checks and copies the plugin to `~/Library/Audio/Plug-Ins/VST3` |
| `tests/run.sh` | Steinberg's validator plus sound, state and listening checks, about 40 seconds |
| `tests/window.sh` | Opens test windows for a good two minutes: drives the interface, resizes it while watching the screen, checks the latch and the Sound source tab, measures the window's processor use |
| `tests/compare.sh` | Checks that the C++ engine gives the same samples as `ui/dsp.js` |
| `tests/clicks.sh` | Searches every setup for clicks (part of `run.sh`) |
| `tests/fluid.sh` | Checks in every setup that chord changes, short gaps and returning notes stay fluid (part of `run.sh`) |
| `tests/win.sh` | Everything there is for Windows, about eleven minutes: builds, validator, the shared tests of `plainhost`, clicks, LFO shapes, reading recordings, several plugins and threads, the comparison with `ui/dsp.js`, chord changes, speed, and the window. For the window alone, which opens test windows for three minutes: `tests/win.sh window`. Leave the mouse alone meanwhile. For pictures of it, in `build/window`: `tests/win.sh picture` |
| `tools/pack_win.sh` | On Windows: runs `tests/win.sh`, makes the zip for the download in `build/release` and checks the plugin inside it. Publishes nothing |
| `tests/speed.sh` | Shows what needs the processor: engine, page and drawing (the engine part is in `run.sh`) |
| `ninja -C <build folder> plainhost` | Builds the tests that need no window as plain C++, for macOS and Windows. Then `plainhost <test> <plugin>` with `automation`, `wander`, `source`, `mod`, `bend`, or `render` and a number from 1 to 5 |
| `build/mac/host presets <plugin> <setups>` | Measures every setup and each of its macros (part of `run.sh`). The setups come from `node tests/setups.js <file>` |
| `build/mac/host bend <plugin>` | Measures pitch bend and glide in the sound (part of `run.sh`) |
| `build/mac/host old <plugin> <older plugin>` | Do songs saved with an older version open and sound the same |
| `build/mac/host pictures <plugin> <prefix>` | Takes the pictures for the README |
| `node tools/build_ui.js web build/web.html` | A version for the browser with the same interface and players, without the synth and sampler |

## Versions

The version is in `VERSION` and nowhere else. Every fix raises the last number, every feature the middle one. Commit the change, then:

```sh
tools/release.sh fix "What is fixed"
tools/release.sh feature "What is new"
```

This raises the version, notes the change in `CHANGELOG.md`, runs the checks, builds the zip for macOS, and pushes the commit. Nothing is published yet, because every version comes out for macOS and Windows at once:

1. On Windows, check out the commit it names and run `tools/pack_win.sh`. It makes a zip and a small text file with the commit and the checksum.
2. Bring both files into `build/release` on the Mac and run `tools/release.sh publish`. It makes sure that both zips were built from the same commit and are complete, sets the tag, and makes the release on GitHub.

If something has to be corrected in between, commit it and run `tools/release.sh current`, then build on Windows again.

## How it is made

The [wiki](index.md) explains every part and why it is built that way. A good start is [the plugin as a whole](wiki/entities/tannhauser-gate-orchestra.md).

| Files | What | Wiki page |
|---|---|---|
| `src/engine.h`, `ui/dsp.js` | The sound engine, once in C++ and once in JavaScript | [Sound engine](wiki/entities/sound-engine.md) |
| `src/source.h`, `src/sample_mac.mm`, `src/sample_win.cpp`, `ui/source.js` | Synth and sampler | [Sound source](wiki/entities/sound-source.md) |
| `src/params.h`, `ui/presets.js` | Every parameter, and the setups | [Parameters](wiki/entities/parameters-and-saved-state.md), [host parameters](wiki/entities/host-parameters.md), [setups](wiki/entities/setups.md) |
| `src/plugin.cpp` | The VST3 side: notes, latch, state | [Latch and notes](wiki/concepts/latch-and-note-following.md) |
| `src/detect.h` | Hears chords when no MIDI arrives | [Chord listener](wiki/entities/chord-listener.md) |
| `src/view_mac.mm`, `src/bridge.h`, `src/json.h`, `ui/plugin.js` | The window, and what it and the plugin tell each other | [Plugin window](wiki/entities/plugin-window.md) |
| `ui/ui.js`, `ui/film.js`, `ui/chord.js` | Interface, picture, chord names | [Visualizer](wiki/entities/visualizer.md), [chord display](wiki/entities/chord-display.md) |
| `src/platform.h`, files ending in `_mac` and `_win` | What differs between macOS and Windows | [The plugin as a whole](wiki/entities/tannhauser-gate-orchestra.md) |
| `ui/tonnetz.js` | The map of the chord | [Tonnetz](wiki/entities/tonnetz.md) |
| `racks/`, `tools/rack.py` | An Instrument Rack for Live, no longer in the download, and its check | [Host parameters](wiki/entities/host-parameters.md) |
| `ui/web.js`, `ui/detect.js` | Only for the browser version | [One engine in two languages](wiki/concepts/one-engine-two-languages.md) |

When you change something:

- Change `src/engine.h` and `ui/dsp.js` together; `tests/compare.sh` tells you if they drift apart.
- Only add at the end of the lists in `src/params.h`: saved songs depend on their order.
- Update the wiki page of the part you changed, in the same commit. The rules are in [AGENTS.md](AGENTS.md).

What is planned is in the [task list](tasks/tasks-opened.md). Work that isn't released yet happens on the branch `dev`; built from there, the window shows "dev" after the version.
