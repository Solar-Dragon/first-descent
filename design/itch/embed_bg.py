#!/usr/bin/env python3
"""Background of the game's frame on itch.io (Edit theme, Embed BG), under the
button Run game. itch.io neither scales nor centres it but tiles it, so it must
have exactly the frame's size, 960 x 720. The title picture is 320 x 256: three
times enlarged it is 48 lines too high, which are taken out above the name of
the firm, where PRESS FIRE blinks in the game. Writes embed-bg.png beside it."""
import pathlib

from PIL import Image

HERE = pathlib.Path(__file__).resolve().parent
CUT = 16      # lines of the picture to take out
AT = 217      # the first of them
BLEND = 8     # lines over which the two parts pass into each other

art = Image.open(HERE.parent / "title" / "final.png").convert("RGB")
width, height = art.size
out = Image.new("RGB", (width, height - CUT))
out.paste(art.crop((0, 0, width, AT)), (0, 0))
out.paste(art.crop((0, AT + CUT, width, height)), (0, AT))
for i in range(BLEND):
    y = AT - BLEND + i
    above = art.crop((0, y, width, y + 1))
    below = art.crop((0, y + CUT, width, y + CUT + 1))
    out.paste(Image.blend(above, below, (i + 1) / (BLEND + 1)), (0, y))
out.resize((960, 720), Image.NEAREST).save(HERE / "embed-bg.png", optimize=True)
