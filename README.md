# Tannhäuser Gate Orchestra

A free VST3 instrument for macOS and Windows that turns one sound into an orchestra from the future. You play a chord, and eight virtual players each take a part of it, shift it, scatter it into grains, make it ring like glass or metal, and place it somewhere in a wide, slowly moving space.

![The plugin window with the built-in synth](docs/assets/source.jpg)

**[Download the latest version](https://github.com/hlavamir/TannhauserGateOrchestra/releases/latest)** for macOS 11 or later (Apple silicon and Intel), or 64-bit Windows 10 or 11 (Intel and AMD)

## Install

Download the zip for your system from the link above.

**On a Mac**

1. Open the zip and move `Tannhauser Gate Orchestra.vst3` into `~/Library/Audio/Plug-Ins/VST3`. In Finder, choose Go > Go to Folder and paste that path. Create the VST3 folder if it is missing.
2. The plugin is not signed with a paid Apple developer account, so macOS blocks it after a download. To allow it, paste this line into Terminal:

   ```sh
   xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/"Tannhauser Gate Orchestra.vst3"
   ```

3. Restart your music software and put the plugin on a MIDI track.

**On Windows**

1. Before you unpack the zip, click it with the right mouse button and choose Properties. If there is a box "Unblock" at the bottom, tick it and click OK. Then unpack the zip with Extract All.
2. Close your music software and move the folder `Tannhauser Gate Orchestra.vst3` as it is into `C:\Program Files\Common Files\VST3`. Windows asks for administrator permission.
3. Start your music software, let it scan for VST3 plugins, and put the plugin on a MIDI track.

The plugin is not signed with a paid certificate here either. If Smart App Control is on, Windows blocks it. `Install.txt` in the zip has more help.

In Ableton Live 12.2.6 or newer you can also use the Instrument Rack from the zip for macOS, `Tannhauser Gate Orchestra.adg`. Older versions of Live can't open it. It has the main knobs and the level of each player on its 16 macros.

It was made for and tried in Ableton Live 12. Other VST3 hosts should work, but nobody has tested them yet.

## Play

Choose a setup at the top, play a chord and hold it. The players enter one after another. Then open the **Macros** tab and turn its eight knobs: every setup brings its own.

The first tab, **Sound source**, decides what the players work with:

- **Synth** is a small built-in synth with two waves, a sub and a filter. It is on from the start. With **Glide**, the notes of a new chord slide there from the nearest notes of the one before.
- **Sampler** plays a recording of your own, up to two minutes long. Drop a file onto the window; its pitch is found for you.
- **External** takes the sound of another track, for example a hardware synth. Choose that track as the sidechain input of the plugin. Your MIDI track still brings the notes. **Notes from** on the same page can make the plugin listen for the chord instead.

The **pitch wheel** bends the sound and all players with it. **Pitch bend**, at the right of the same tab, sets how far. With External, set the same range as on your instrument, so that the players stay in tune with it.

Under the keys you see the name of the chord the players follow and its Camelot code, for example Cm 5A. The code stands for the key that has this chord as its home. Chords that are neither major nor minor, such as sus4, have none.

The map on the right is a **Tonnetz**. On it, chords are triangles, and the one you play lights up. Triangles that share a side share two notes, so the names around your chord are good candidates for the next one. The view follows you as you play.

The Tonnetz is also a second keyboard: click a note, a line or a triangle to play it, Shift-click to add or remove something, and click the same place again to stop.

**Latch**, in the same row as the chord name, keeps the last chord until you play the next one, press Release or stop the song. It is on from the start, so switch it off if you want notes to end when you let go.

## Shape the players

The picture shows where every player sits, from left to right and from low to high. Drag a player to move it: sideways changes its place in the stereo picture, up or down shifts its high-pass and low-pass together. That makes it brighter or darker, but the notes it plays stay the same. Click its number or name in the list to switch it on or off. Double-click a knob to reset it, and hold Shift while you drag one in the list to move all players.

![The Notes tab](docs/assets/notes.jpg)

The tabs on the left set each player's notes, timing, character, grains, filter and space. A player can follow the whole chord, only its highest, lowest or middle note, or wander through the chord by itself.

**Octave** works in two ways. Normally it shifts what you play, up to two octaves up or down. Click the text between **−** and **+** and it turns gold: now the player always stays in the octave it shows, for example E0–D♯1, no matter where on the keyboard you play. The buttons move it by octaves, dragging the text by semitones. That is how every setup gets its deep drone. A player with all notes moves the chord as one, with its lowest note in that octave. Note names are like in Ableton Live, where middle C is C3.

A wandering player works like an arpeggiator. **Pattern** sets the order: Random, Up, Down, Up Down, Down Up, Converge (from the outer notes inwards), Diverge (from the middle outwards) or Played (as you pressed the keys). Switch **Sync** on to move exactly on the beat, and set **Chance** to 100% to take every step.

The other players can switch on an **Arp** too. They have no pattern: they repeat their note, or the whole chord if they follow all notes.

When you change chords, the old notes fade out under the new ones. Each player has its own envelope for that in the Timing tab: attack, decay, sustain and release. A player whose note stays the same plays on, and a note that comes back while it is still fading rises again from there.

![The Character tab with the setup Glass choir](docs/assets/character.jpg)

The knobs beside the picture change all players together:

| Knob | Does |
|---|---|
| Alien | Takes the sound further away from the original |
| Motion | How much everything moves |
| Attack | How slowly the players fade in |
| Distance | How far away they are |
| Room length | How long the room rings |
| Space guard | Eases players that crowd the same range |
| Dry/Wet, Volume | The balance with the original sound, and the level |

## Setups

Sixteen complete orchestras to start from, each with eight [macros](#modulation) made for it. Under every one lies a slow, deep drone, usually player 1:

| Classical | |
|---|---|
| Full orchestra | A bowed drone and growling brass below, choir, glass and high strings on top. What a new plugin starts with |
| String section | Basses to violins, seated as on a stage |
| String quartet | Four players close to you over a low drone, with more of them behind the macros |
| Slow brass | Dark swells that open slowly |
| Woodwinds | Reeds and flutes, one of them wandering |
| Cathedral choir | Voices in a very long room, and an organ on request |
| Pizzicato | Short plucks in time with your song |
| Harp and celesta | Running arpeggios over soft strings and a deep drone |

| Experimental | |
|---|---|
| Glass choir | Vowels below, glass above |
| Bowed metal | Long, wide and metallic |
| Broken tape | Short and backward pieces, echoes, dropouts |
| Event horizon | Deep drones that fall into a huge room |
| Solar wind | Gusts of resonant noise that cross the picture |
| Lost satellite | Blips, radio voices and static over a low hum |
| Pulsar | Deep pulses in several rhythms at once |
| Tears in rain | Glass and metal drops over a dark pad |

A setup leaves the sound source, Volume and Dry/Wet as they are, so you can go through them with your own sound.

**Surprise me** makes up a new orchestra, with macros that suit any of them. **Store** remembers everything as it is now, so you can try things and come back with **Restore**. What you stored is saved with your song.

## Modulation

Almost every knob can move by itself. Under the keys are four LFOs, **L1** to **L4**, eight macros, **M1** to **M8**, and **MW**, the modulation wheel. Drag one onto a knob, then drag its label up or down with the right mouse button (or hold Control) to set how far it goes. A ring around the knob shows the range and where it is right now. Each knob takes two. Drag a label with the left button to move it to another knob, or drop it anywhere else to remove it. You can also click it and press Delete.

The **LFOs** tab sets their shape and speed, whether they follow the tempo of your song, and whether they move a knob both ways or only one.

![The LFOs tab, with some knobs modulated](docs/assets/lfos.jpg)

A **macro** is a knob of your own that can move many others at once, each by its own amount. The **Macros** tab shows all eight and what they move. Click a name to change it; your music software shows that name too. A unipolar macro moves knobs one way from where they stand, a bipolar one both ways, and in its middle it does nothing.

![The Macros tab with the setup Tears in rain](docs/assets/macros.jpg)

## Controllers and automation

Your music software sees 56 controls, in this order:

| Controls | Does |
|---|---|
| 1-8 | Your macros, under the names you gave them |
| 9-16 | Level of players 1-8 |
| 17-24 | Alien, Motion, Attack, Distance, Room length, Space guard, Dry/Wet, Volume |
| 25-32 | Up/Down of players 1-8: shifts the high-pass and low-pass together, so the player sounds darker or brighter |
| 33-40 | Stereo width of players 1-8 |
| 41-48 | Solo players 1-8 |
| 49-56 | Players 1-8 on or off |

Automate them, or map any controller to them in your music software. In Ableton Live they appear in the device by themselves, and controllers that follow the selected device reach them without any mapping. All other settings are changed in the plugin window and saved with your song.

What your song automates stays with your song: a setup, Surprise me and Restore change everything else, and the automation goes on.

## Launch Control XL 3

On a Mac, a Novation Launch Control XL 3 can also control everything at once, with no mapping. This is off by default. Choose a channel next to **LCXL3** at the bottom of the plugin window: the one your custom mode sends on. With the factory layout, custom mode 4 uses channel 4.

| Control | CC | Does |
|---|---|---|
| Top encoders | 13-20 | Your macros, M1 to M8 |
| Middle encoders | 21-28 | Up/Down of players 1-8: shifts the high-pass and low-pass together, so the player sounds darker or brighter |
| Bottom encoders | 29-36 | Stereo width of players 1-8 |
| Faders | 5-12 | Level of players 1-8 |
| Upper buttons | 37-44 | Solo players 1-8 |
| Lower buttons | 45-52 | Players 1-8 on or off |

Hold a button longer than 0.6 seconds and it only works while you hold it. The channel is saved with your song. With several orchestras in one song, give each its own channel and custom mode. The main knobs (Alien, Motion and so on) are not on the unit in this mode; you can reach them through your music software, or put a macro on them.

## Good to know

- Your settings are saved with your song. Recordings are not: the song remembers where the file is, so leave it there.
- Close the plugin window when you don't need it to save some CPU. The sound goes on.
- If you leave the window open and don't touch it for half a minute, the picture slows down to save power. It is back at full speed as soon as you use the plugin.
- The plugin delays the sound by 2 ms. In playback your music software makes up for that. When you play live, it adds to the delay of your audio buffer.
- There is no Audio Unit version.

What changed from version to version is in the [change log](CHANGELOG.md). How it works inside is explained in the [wiki](docs/index.md). To build it yourself, see the [developer notes](docs/DEVELOPMENT.md).

## Licence

[MIT](LICENSE). The plugin contains parts of Steinberg's VST 3 SDK, see [third-party software](THIRD-PARTY.md). VST is a registered trademark of Steinberg Media Technologies GmbH. This project is not connected with Steinberg, Ableton or Novation.

## Support

This plugin is developed mostly with Claude, but it still takes time and resources to maintain, test and improve it. If you enjoy it, please consider supporting the project financially.

I am currently looking for donations to fund the subscriptions needed to release it digitally signed. Any donation is welcome.

**[Buy me a beer?](https://ko-fi.com/zeys_hlvmr)** 🍺
