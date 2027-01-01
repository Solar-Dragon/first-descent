#!/usr/bin/env python3
"""
Builds design/gate/: a.png, b.png, c.png (indexed tile sheets in the tunnel's
palette), the mock-up screens with 3x versions, the widths pictures and
sheet.png. Original art drawn by these scripts. Needs Pillow and numpy.

Usage: python3 -B build.py
"""
import importlib

import numpy as np
from PIL import Image

from common import *

SCREENS = (("closed", 9), ("damaged", 14), ("open", 7))


def main():
    big = Image.new("RGB", (3 * 640 + 4 * 16, 3 * 512 + 4 * 16 + 24), (40, 40, 40))
    for i, letter in enumerate("abc"):
        mod = importlib.import_module("gate_" + letter)
        gate = Gate(letter, mod.NAME, mod)
        indexed(gate.sheet()).save(OUT / (letter + ".png"))
        count = gate.unique_tiles()
        total = sum(count.values())
        # 4 planes of 16x16 = 128 bytes a tile; all tiles are opaque, no mask
        print(letter.upper(), mod.NAME, "-", mod.KIND)
        print("  unique tiles", total, count, "=", total * 128, "bytes")
        print("  colours", sorted(int(c) for c in np.unique(gate.sheet())))
        for state, width in SCREENS:
            name = "destroyed" if state == "open" else state
            m = screen(gate, width, state)
            m.save(OUT / ("%s_%s.png" % (letter, name)))
            m.resize((960, 768), Image.NEAREST).save(OUT / ("%s_%s_3x.png" % (letter, name)))
        w = widths(gate)
        w.save(OUT / (letter + "_widths.png"))
        w.resize((960, 768), Image.NEAREST).save(OUT / (letter + "_widths_3x.png"))
        x = 16 + i * 656
        label = Image.new("RGB", (160, 9), (40, 40, 40))
        text(label, 1, 1, "%s  %s" % (letter.upper(), mod.NAME), (255, 255, 255))
        big.paste(label.resize((320, 18), Image.NEAREST), (x, 6))
        for j, name in enumerate(("closed", "damaged", "destroyed")):
            im = Image.open(OUT / ("%s_%s.png" % (letter, name)))
            big.paste(im.resize((640, 512), Image.NEAREST), (x, 28 + j * 528))
    big.save(OUT / "sheet.png")


if __name__ == "__main__":
    main()
