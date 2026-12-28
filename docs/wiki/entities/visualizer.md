---
title: "Visualizer"
type: entity
created: 2026-12-28
modified: 2026-12-28
schema_version: "1.4.0"
history:
  - "2026-12-28 20:46 hlavamir"
---

# Visualizer

> Shows where every player sits, from left to right and from low to high, as lights on film.

## Reading the picture

- **Across:** the place in the stereo picture. **Up:** frequency, with lines at the A of every octave (27.5, 55, 110, 220, 440 Hz and so on), which says more to a musician than 100, 1k and 10k.
- Each [player](player.md) is a light in its own two colours. Its box reaches from its high-pass to its low-pass and is as wide as the player.
- **Brightness** is loudness, band by band. **Out of focus** means far away. **Streaks and sparks** are scattered or thin grains. The **afterglow** is as long as the room.
- Hatched marks show where the [Space guard](space-guard.md) is turning a player down.

It shows what is really sounding, including LFOs, not where the knobs stand. Players can be dragged: that moves their position and both filters.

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

## In the code

[ui/film.js](../../../ui/film.js) for the light, `next` and the drawing of the grid in [ui/ui.js](../../../ui/ui.js).
