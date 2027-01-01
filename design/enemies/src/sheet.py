#!/usr/bin/env python3
"""Writes ../sheet.png: today's drones, proposal A and B side by side in a mock
of the game, at 1x (top) and 4x (bottom). Run build.py first."""
import pathlib

from PIL import Image, ImageDraw

OUT = pathlib.Path(__file__).resolve().parent.parent
ROOT = OUT.parents[1]
W, H = 32, 28
PANEL_W, PANEL_H = 240, 320
KEY = (255, 0, 255)


def keyed(path):
    img = Image.open(path).convert("RGB")
    result = img.convert("RGBA")
    result.putdata([(0, 0, 0, 0) if p == KEY else p + (255,) for p in img.getdata()])
    return result


def background():
    tiles = Image.open(ROOT / "res" / "tiles.png").convert("RGB")
    panel = Image.new("RGBA", (PANEL_W, PANEL_H))
    for ty in range(PANEL_H // 16):
        for tx in range(PANEL_W // 16):
            last = PANEL_W // 16 - 1
            if tx == 0:
                n = 6 + ty % 3
            elif tx == last:
                n = 6 + (ty + 1) % 3
            elif tx == 1:
                n = 9 + 2 - 1     # rock open to the right
            elif tx == last - 1:
                n = 9 + 8 - 1     # rock open to the left
            else:
                n = (tx * 7 + ty * 3) % 11
                n = n if n < 4 else 0
            panel.paste(tiles.crop((0, n * 16, 16, n * 16 + 16)), (tx * 16, ty * 16))
    return panel


def panel(sheet):
    frames = [sheet.crop((0, n * H, W, n * H + H)) for n in range(13)]
    mech = keyed(ROOT / "res" / "module.png").crop((0, 0, 32, 32))
    img = background()

    def put(n, x, y):
        img.alpha_composite(frames[n], (x, y))

    # The Dark Drone: idle, the two charge frames, hit
    for x, n in ((36, 3), (80, 4), (124, 5), (172, 6)):
        put(n, x, 8)
    # A wedge of five, the leader lowest
    for side, along, frame in ((0, 0, 0), (-1, 28, 1), (1, 28, 0), (-2, 56, 1), (2, 56, 0)):
        put(frame, 88 + side * 30, 104 - along)
    # A column of five
    for i in range(5):
        put(i % 2, 176, 188 - i * 36)
    # Lower part: hit, second frame, explosion, capsule, number, one Dark Drone
    put(2, 36, 140)
    for i, n in enumerate((7, 8, 9)):
        put(n, 68 + i * 34, 140)
    put(3, 44, 178)
    put(10, 108, 182)
    put(12, 108, 214)
    put(1, 140, 196)
    img.alpha_composite(mech, (100, 268))
    draw = ImageDraw.Draw(img)
    draw.rectangle((104, 236, 107, 245), fill=(119, 238, 238))   # player shots
    draw.rectangle((125, 236, 128, 245), fill=(119, 238, 238))
    for ty in (5, 8):   # energy cells, as in the tiles
        cell = Image.open(ROOT / "res" / "tiles.png").convert("RGB").crop((0, 64, 16, 80))
        img.paste(cell, (48 + ty * 2, 224 + ty * 8))
    return img


def main():
    panels = [("TODAY", panel(keyed(ROOT / "res" / "drones.png"))),
              ("A  (Cyber Siege models)", panel(keyed(OUT / "a.png"))),
              ("B  (our own)", panel(keyed(OUT / "b.png")))]
    gap, title = 16, 14
    width = 3 * PANEL_W * 4 + 4 * gap
    sheet = Image.new("RGB", (width, 2 * title + PANEL_H + PANEL_H * 4 + 3 * gap), (40, 40, 40))
    draw = ImageDraw.Draw(sheet)
    for i, (name, img) in enumerate(panels):
        x = gap + i * (PANEL_W * 4 + gap)
        draw.text((x, 2), name + "  1x", fill=(255, 255, 255))
        sheet.paste(img, (x, title))
        draw.text((x, title + PANEL_H + gap), name + "  4x", fill=(255, 255, 255))
        sheet.paste(img.resize((PANEL_W * 4, PANEL_H * 4), Image.NEAREST),
                    (x, 2 * title + PANEL_H + gap))
    sheet.save(OUT / "sheet.png")


if __name__ == "__main__":
    main()
