# Closed tasks

Done. See also: [ideas](ideas.md), [opened](tasks-opened.md), [in progress](tasks-in-progress.md).

### 15. [Fix] Levels within reach of controllers again

**Closed:** 2027-01-02. Released with 1.9.9.
The host lists the macros, then the levels, then the main knobs. Since 1.9.6 the levels came third, out of reach for controllers that stop at 16. See [host parameters](../wiki/entities/host-parameters.md).

### 14. [Fix] Setups switch off automation in Live

**Closed:** 2027-01-02. Released with 1.9.8.
Live switches off a plugin's automation when it hears that values have changed. Now it hears of titles only and reads the values by itself. What the song automates keeps its value. See [host parameters](../wiki/entities/host-parameters.md).

### 13. [Feature] Absolute octave

**Closed:** 2027-01-02. Released with 1.9.7.
The octave of a player is a shift or a place where it always stays. Replaces the choice Bass of 1.9.6; songs are converted. See [player](../wiki/entities/player.md).

### 12. [Feature] Deep bass in every setup, macros first

**Closed:** 2027-01-01. Released with 1.9.6.
A new choice under Follows, Bass, which always lands between 41 and 78 Hz. Every setup has a drone on it. The host lists the eight macros before everything else. See [setups](../wiki/entities/setups.md) and [host parameters](../wiki/entities/host-parameters.md).

### 11. [Feature] Sixteen setups

**Closed:** 2027-01-01. Released with 1.9.4.
Eight classical and eight experimental setups, each with eight macros of its own, in a menu with two halves. Five of them existed before. See [setups](../wiki/entities/setups.md).

### 10. [Feature] Eight macros

**Closed:** 2027-01-01. Released with 1.9.3.
Eight knobs with names and polarity that move others, for the host, too. See [modulation](../wiki/entities/modulation.md).

### 9. [Feature] Modulation: four LFOs and the wheel

**Closed:** 2026-12-31. Released with 1.9.1.
Four LFOs and the modulation wheel can be dragged onto almost every knob, two per knob, with rings that show range and value. See [modulation](../wiki/entities/modulation.md).

### 8. [Feature] Half the delay

**Closed:** 2026-12-31. Released with 1.8.3.
[Blocks](../wiki/entities/sound-engine.md) and the limiter's look-ahead are half as long: 2 instead of 4 ms. All smoothing keeps its time.

### 7. [Feature] Arp for every player, prismatic colours, ADSR envelope

**Closed:** 2026-12-31, tried in Ableton Live by hlavamir. Released with 1.8.1.
An [arp](../wiki/concepts/wandering-and-patterns.md) for the players that don't wander, new [colours](../wiki/entities/visualizer.md), an [envelope](../wiki/entities/player.md) with an amp LFO in the Timing tab, and an outline that follows the knobs when nothing sounds.

### 6. [Feature] Direct connection to the Launch Control XL 3, as a choice

**Closed:** 2026-12-31, tried in Ableton Live by hlavamir. Released with 1.8.1.
The [connection](../wiki/entities/launch-control.md) is back, off by default, with a choice of the channel.

### 5. [Feature] Tonnetz and a wide window

**Closed:** 2026-12-31, tried in Ableton Live by hlavamir. Released with 1.8.1.
A [Tonnetz](../wiki/entities/tonnetz.md) whose camera follows the chord and that can be played with the mouse, and a [layout](../wiki/entities/plugin-window.md) in 16:10 with the tabs as a plain list.

### 2. [Feature] Instrument Rack for Live

**Closed:** 2026-12-31, tried in Ableton Live by hlavamir. Released with 1.8.1.
A rack with the main knobs and the level of each player on its 16 macros, in `racks/`. `tools/release.sh` puts it into the download after `tools/rack.py` has checked it for folder paths. Taken out of the download again on 2027-01-02.

### 1. [Feature] Map controllers in the host

**Closed:** 2026-12-31, tried in Ableton Live by hlavamir. Released with 1.8.1.
A sorted list of 48 [host parameters](../wiki/entities/host-parameters.md) replaces the direct connection to a keyboard, and the one to a controller as the usual way (it came back as a choice, #6). Automation of anything else stops working.

What was released before this list began is in the change log (`CHANGELOG.md`).
