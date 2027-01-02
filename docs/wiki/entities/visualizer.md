---
title: "Visualizer"
type: entity
created: 2026-12-28
modified: 2027-01-02
schema_version: "1.4.0"
history:
  - "2026-12-28 20:46 hlavamir"
  - "2026-12-29 21:08 hlavamir"
  - "2026-12-31 11:37 hlavamir"
  - "2026-12-31 14:11 hlavamir"
  - "2027-01-02 18:03 hlavamir"
---

# Visualizer

> Shows where every player sits, from left to right and from low to high, as lights on film.

## Reading the picture

- **Across:** the place in the stereo picture. **Up:** frequency, with lines at the A of every octave (27.5, 55, 110, 220, 440 Hz and so on), which says more to a musician than 100, 1k and 10k.
- Each [player](player.md) is a light in its own two colours. Together the eight are white light taken apart by a lens: from infrared over red, orange and yellow to white in the middle, and on over cyan and blue to ultraviolet. Green is missing, because in such a picture it stays inside the white. Where warm and cold players overlap, their light adds up to white again. Its box reaches from its high-pass to its low-pass and is as wide as the player.
- **Brightness** is loudness, band by band. **Out of focus** means far away. **Streaks and sparks** are scattered or thin grains. The **afterglow** is as long as the room.
- Hatched marks show where the [Space guard](space-guard.md) is turning a player down.

It shows what is really sounding, including LFOs, not where the knobs stand. A player that is off, or an engine that rests, has nothing to show, so then the outline follows the knobs. Players can be dragged: that moves their position and both filters.

## The film look

The picture is drawn with a few shader passes in WebGL 2, at two thirds of the resolution, then finished at full resolution:

1. The lights, over what is left of the last picture.
2. Colour fringes, as from a lens: the picture in twelve slightly different sizes, larger ones for red, smaller ones for blue.
3. Glow in four widths. The widest is soft and large, one of them reddish like light scattering in film.
4. The colours of a print: dyes that leak into each other a little, an S-shaped curve for each, cool shadows and warm lights.
5. Grain that is strongest in the mid-tones and changes 18 times a second, a little dust, now and then a fine scratch.

The format is 2.39:1, like a cinema screen. The strength is fixed. If the system asks for reduced motion, grain and drift stand still.

## Cost

The picture is the most expensive part of the plugin, and the cost is per picture drawn. So it is drawn about 30 times a second, 60 while something is dragged, and 12 in silence. With the window closed it costs nothing. Numbers are in [real-time safety and speed](../concepts/real-time-safety-and-speed.md).

### Calm mode

A window is often left open while the work goes on elsewhere. So when nobody has touched the plugin for 30 seconds, the picture slows down over the next 10 seconds to 10 pictures a second. It does so gradually, so the change doesn't catch the eye. The mouse, the keyboard, a movement of its [host parameters](host-parameters.md) or uncovering the window bring it back at once.

- Notes don't count as use, or a playing song would never get calm. Movements from the host do, because the plugin can't tell a controller from automation.
- Only the picture slows down. Knobs, lit keys and the chord are still updated 30 times a second, because that costs little.
- Afterglow and grain follow the clock, not the number of pictures, so the light moves at the same speed, only less smoothly.
- There is no setting for it, and no quality levels. Smaller or simpler pictures were measured and save less than fewer pictures.

The two lines of text at the bottom have a soft dark ground of their own, because a deep player can glow right behind them.

## In the code

[ui/film.js](../../../ui/film.js) for the light, `next` and the drawing of the grid in [ui/ui.js](../../../ui/ui.js).
