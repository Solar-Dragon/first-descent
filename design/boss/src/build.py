#!/usr/bin/env python3
"""Builds design/boss/: a.png, b.png, c.png (every frame and piece, indexed),
the mock-ups and sheet.png, and checks the hard limits. Needs Pillow and numpy.

Usage: python3 -B build.py
"""
import importlib

import numpy as np
from PIL import Image, ImageDraw

from common import *


def apply(frames, mod, names):
    out = frames["covered"].copy()
    for n in names:
        state, x, y, w, h = mod.PIECES[n]
        out[y:y + h, x:x + w] = frames[state][y:y + h, x:x + w]
    return out


def check(mod, frames):
    ok = True
    assert mod.W_ % 16 == 0 and mod.W_ <= 128 and mod.H_ <= 72
    for name, f in frames.items():
        assert f.shape == (mod.H_, mod.W_) and f.max() < 16
    for state, names in mod.RECIPES.items():
        diff = apply(frames, mod, names) != frames[state]
        if diff.any():
            ys, xs = np.nonzero(diff)
            print("  MISMATCH", state, diff.sum(), "px in", xs.min(), ys.min(), xs.max(), ys.max())
            ok = False
    for n, (state, x, y, w, h) in mod.PIECES.items():
        assert x % 16 == 0 and w % 16 == 0 and x + w <= mod.W_ and y + h <= mod.H_, n
    return ok


def sheet(mod, frames, attacks):
    """Frames in two columns, then the pieces and the attacks, all indexed."""
    order = [("COVERED", "covered"), ("HALF OPEN", "half"), ("OPEN", "open"),
             ("WARNING", "warn"), ("HIT", "hit"), ("DAMAGED", "damaged"),
             ("RELEASING", "hatch"), ("ENGINES B", "engine")]
    width = 288
    rows = []
    cw, ch = mod.W_ + 16, mod.H_ + 14
    canvas = np.zeros((2000, width), np.uint8)
    for i, (label, key) in enumerate(order):
        x, y = 8 + i % 2 * 140, 4 + i // 2 * ch
        text(canvas, x, y, label, IV)
        canvas[y + 9:y + 9 + mod.H_, x:x + mod.W_] = frames[key]
    y = 4 + 4 * ch
    x, high = 8, 0
    items = [(n, frames[s][py:py + h, px:px + w]) for n, (s, px, py, w, h) in mod.PIECES.items()]
    items += list(attacks.items())
    for label, pic in items:
        h, w = pic.shape
        need = max(w, len(label) * 7)
        if x + need > width - 4:
            x, y, high = 8, y + high + 14, 0
        text(canvas, x, y, label, IV)
        canvas[y + 9:y + 9 + h, x:x + w] = pic
        x += need + 10
        high = max(high, h)
    y += high + 16
    bar = hpbar(mod.NAME, 0.7)
    bar = np.concatenate([bar[:, :222], bar[:, -66:]], axis=1)
    canvas[y:y + 12, :width] = bar
    return canvas[:y + 16]


def sizes(mod, attacks):
    body = bytes4(mod.W_, mod.H_)
    pieces = {n: bytes4(w, h) for n, (s, x, y, w, h) in mod.PIECES.items()}
    att = {n: bytes4(p.shape[1], p.shape[0]) for n, p in attacks.items()}
    name = bytes4(80, 12)
    total = body + sum(pieces.values()) + sum(att.values()) + name
    print("  body %dx%d = %d B; pieces %d B; attacks %d B; bar name %d B; total %d B (%.1f KB)"
          % (mod.W_, mod.H_, body, sum(pieces.values()), sum(att.values()), name, total,
             total / 1024))
    print("  " + ", ".join("%s %d" % kv for kv in pieces.items()))
    print("  attack masks, if interleaved: +%d B" % sum(att.values()))
    assert total + sum(att.values()) <= 60 * 1024


def main():
    mocks = {}
    for letter in "abc":
        mod = importlib.import_module("boss_" + letter)
        frames = mod.frames()
        attacks = dict(flame())
        attacks.update(shots(mod.SHOT))
        print(letter.upper(), mod.NAME, "-", mod.KIND)
        ok = check(mod, frames)
        sizes(mod, attacks)
        im = to_image(sheet(mod, frames, attacks))
        im.save(OUT / (letter + ".png"))
        used = set(np.unique(np.asarray(im)))
        print("  colours used:", sorted(int(c) for c in used), "pieces rebuild frames:", ok)
        for state in ("covered", "open", "warning"):
            m = mock(mod, frames, state)
            mocks[letter, state] = m
            m.save(OUT / ("%s_%s.png" % (letter, state)))
            m.resize((960, 768), Image.NEAREST).save(OUT / ("%s_%s_3x.png" % (letter, state)))
    big = Image.new("RGB", (3 * 640 + 4 * 16, 2 * 512 + 3 * 16 + 24), (40, 40, 40))
    draw = ImageDraw.Draw(big)
    for i, letter in enumerate("abc"):
        mod = importlib.import_module("boss_" + letter)
        x = 16 + i * 656
        label = np.zeros((9, 120), np.uint8)
        text(label, 1, 1, "%s  %s" % (letter.upper(), mod.NAME), W)
        li = rgba(label).resize((240, 18), Image.NEAREST)
        big.paste(li, (x, 6), li)
        for j, state in enumerate(("covered", "open")):
            big.paste(mocks[letter, state].resize((640, 512), Image.NEAREST), (x, 28 + j * 528))
    big.save(OUT / "sheet.png")


if __name__ == "__main__":
    main()
