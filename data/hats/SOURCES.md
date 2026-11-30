# Hats

The hats OBSPETS comes with.

| Hat | Source | License |
|---|---|---|
| `christmas.png` | Drawn from code by `tools/draw-hats.py` (`python tools/draw-hats.py` redraws it). | The plugin's, GPLv2 or later |

To add a hat, draw it in `tools/draw-hats.py`, or put a PNG here (transparent background, brim at the bottom, facing right) and add a row above. Where it sits on a head is found from the picture. If that's off, a `<hat>.json` next to it (`{"x": 70, "y": 113, "brim": 120}`: the point that sits on the head, and the brim's width, in the hat's pixels) sets it, the way the editor saves one. Only add art under a license that lets OBSPETS ship it and lets streamers show it.
