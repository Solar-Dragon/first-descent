#!/usr/bin/env python3
"""Builds the sheets and palettes of both enemy proposals and the comparison.

Usage: build.py (from anywhere; needs Pillow). Writes ../a.png, ../a.gpl,
../b.png, ../b.gpl and ../sheet.png, and checks the hard limits.

A sheet has the layout of res/drones.png: thirteen 32x28 frames one below
another (collector 2 + hit, dark idle + 2 charge + hit, explosion 3, capsule 2,
bonus number), so it could replace it without a change of code.
"""
import pathlib

from PIL import Image

import art_a
import art_b

HERE = pathlib.Path(__file__).resolve().parent
OUT = HERE.parent
ROOT = OUT.parents[1]
W, H = 32, 28
FRAMES = 13

# Index 0 is see-through. 11-15 are unchanged from res/drones.gpl: the HUD lies
# in the other playfield but is shown with these five.
COLOURS = [
    0xFF00FF,
    0x2A5646, 0x52926E, 0x9CD69C,   # g G H: sage green, the Collector
    0xFFFFFF,                       # W
    0x481C3C, 0x8A385C, 0xC86C7C,   # m M N: wine, the Dark Drone
    0x7C8AA8,                       # S: steel
    0xFF5533,                       # r: small lamps and explosion only
    0xFFDD44,                       # y
    0x000000, 0xDDEEEE, 0x333344, 0x55CCEE, 0xFF9922,  # K P s C o
]
PALETTE = dict(zip(".gGHWmMNSryKPsCo", range(16)))
KEY, WHITE = 0, PALETTE["W"]


def rgb(value):
    return tuple((value >> s) & 255 for s in (16, 8, 0))


def blank():
    return [[KEY] * W for _ in range(H)]


def grid(text):
    """A full frame from its left half, outlined."""
    rows = text.strip().split("\n")
    assert len(rows) == H and all(len(r) == 16 for r in rows), [len(r) for r in rows]
    frame = [[PALETTE[c] for c in row + row[::-1]] for row in rows]
    result = [row[:] for row in frame]
    for y in range(H):
        for x in range(W):
            near = ((x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1))
            if not frame[y][x] and any(
                    0 <= i < W and 0 <= j < H and frame[j][i] for i, j in near):
                result[y][x] = PALETTE["K"]
    return result


def paint(frame, points, letter):
    """Sets pixels of the left half and their mirror images."""
    result = [row[:] for row in frame]
    for x, y in points:
        result[y][x] = result[y][W - 1 - x] = PALETTE[letter]
    return result


def swap(frame, mapping):
    table = {PALETTE[a]: PALETTE[b] for a, b in mapping.items()}
    return [[table.get(p, p) for p in row] for row in frame]


def flash(frame):
    return [[WHITE if p else KEY for p in row] for row in frame]


def where(frame, letters, top=0, bottom=H):
    wanted = {PALETTE[c] for c in letters}
    return [(x, y) for y in range(top, bottom) for x in range(16) if frame[y][x] in wanted]


def enemies_a():
    collector = grid(art_a.COLLECTOR)
    # Second frame: the lamp dims and a scanning light runs in the visor
    other = paint(collector, [(15, 4), (14, 5), (15, 5), (15, 6)], "o")
    other = paint(other, where(collector, "oy", 13, 15), "o")
    other = paint(other, [(11, 13), (12, 13), (11, 14), (12, 14)], "y")
    other = paint(other, [(12, 14)], "P")
    dark = grid(art_a.DARK)
    dark = paint(dark, [(8, 7), (9, 7), (9, 8), (10, 8), (11, 8), (11, 9), (12, 9)], "K")
    # Charging: the eyes and the mouth heat up, then flare
    eyes = where(dark, "roy", 8, 13)
    mouth = where(dark, "ro", 15, 22)
    warm = paint(paint(dark, eyes, "y"), mouth, "o")
    warm = paint(warm, [(15, 19), (14, 19), (15, 20)], "y")
    hot = paint(paint(dark, eyes, "P"), mouth, "y")
    for letter, points in (
            ("o", [(9, 9), (10, 8), (11, 8), (9, 10), (12, 10), (10, 12), (11, 12),
                   (13, 16), (13, 17), (12, 18)]),
            ("y", [(13, 19), (13, 18), (14, 21), (15, 21)]),
            ("W", [(10, 10), (14, 19), (15, 19), (14, 20), (15, 20)])):
        hot = paint(hot, points, letter)
    return [collector, other, flash(collector), dark, warm, swap(hot, {"K": "o"}), flash(dark)]


def enemies_b():
    collector = grid(art_b.COLLECTOR)
    other = paint(collector, where(collector, "y", 18, 21), "o")
    other = paint(other, where(collector, "yP", 12, 14), "o")
    other = paint(other, [(11, 12), (12, 12), (11, 13)], "y")
    other = paint(other, [(12, 12)], "P")
    dark = grid(art_b.DARK)
    eye = where(dark, "royP", 10, 14)
    # Charging: the eyes heat up and light gathers between the jaws
    warm = paint(dark, eye, "y")
    warm = paint(warm, [(x, y) for x, y in eye if x < 11], "o")
    warm = paint(warm, [(15, 17), (15, 18), (15, 19), (15, 20), (15, 21)], "o")
    hot = paint(dark, eye, "y")
    hot = paint(hot, [(x, y) for x, y in eye if 11 <= x <= 12], "W")
    for letter, points in (
            ("o", [(14, 18), (14, 19), (14, 22), (15, 23), (13, 20)]),
            ("r", [(4, 3), (4, 4), (13, 19), (13, 21)]),
            ("y", [(15, 17), (15, 18), (15, 22), (14, 20), (14, 21)]),
            ("W", [(15, 19), (15, 20), (15, 21)])):
        hot = paint(hot, points, letter)
    return [collector, other, flash(collector), dark, warm, swap(hot, {"K": "o"}), flash(dark)]


def rest():
    """Today's explosion, capsule and number in the new palette."""
    old = Image.open(ROOT / "res" / "drones.png").convert("RGB")
    table = {
        0xFF00FF: ".", 0xFFFFFF: "W", 0x000000: "K", 0xDDEEEE: "P", 0x333344: "s",
        0x55CCEE: "C", 0xFF9922: "o", 0xFFDD44: "y", 0xFF7711: "o", 0xCC2211: "r",
        0xAA88DD: "S",  # debris of the explosion: steel instead of violet
    }
    table = {rgb(k): PALETTE[v] for k, v in table.items()}
    frames = []
    for n in range(7, FRAMES):
        frames.append([[table[old.getpixel((x, n * H + y))] for x in range(W)] for y in range(H)])
    return frames


def indexed(frames):
    img = Image.new("P", (W, H * len(frames)))
    img.putpalette([c for value in COLOURS for c in rgb(value)])
    img.putdata([p for frame in frames for row in frame for p in row])
    return img


def write_gpl(path, name):
    lines = ["GIMP Palette", "Name: " + name, "#"]
    lines += ["%3d %3d %3d\tc%d" % (*rgb(c), i) for i, c in enumerate(COLOURS)]
    path.write_text("\n".join(lines) + "\n")


def check(name, frames):
    """The hard limits; prints the numbers they are judged by."""
    assert len(COLOURS) == len(set(COLOURS)) == 16 and len(frames) == FRAMES
    old = [l.split()[:3] for l in (ROOT / "res" / "drones.gpl").read_text().split("\n")[3:19]]
    assert [rgb(c) for c in COLOURS[11:]] == [tuple(map(int, c)) for c in old[11:]], "HUD colours"
    used = {p for f in frames for row in f for p in row}
    assert max(used) < 16
    assert Image.open(OUT / f"{name}.png").mode == "P"
    print(f"{name}: {len(used - {0})} colours used of 15, {len(frames)} frames of {W}x{H}, "
          f"{len(frames) * H * 4 * 4 * 2} bytes with masks")
    for label, n in (("collector", 0), ("dark", 3)):
        solid = [(x, y) for y in range(H) for x in range(W) if frames[n][y][x]]
        xs, ys = [p[0] for p in solid], [p[1] for p in solid]
        box = (min(xs), min(ys), max(xs), max(ys))
        # src/enemy.c, in frame rows (the picture starts 2 px down the drone)
        crash = sum(5 <= x < 27 and 5 <= y < 23 for x, y in solid) / (22 * 18)
        outside = sum(not (2 <= x < 30 and 2 <= y < 26) for x, y in solid)
        lamps = sum(frames[n][y][x] == PALETTE["r"] for x, y in solid) / len(solid)
        print(f"  {label}: extent x {box[0]}..{box[2]}, y {box[1]}..{box[3]}; "
              f"crash box filled {crash:.0%}; {outside} px outside the shot box; red {lamps:.1%}")
        if not (crash > 0.55 and lamps < 0.08 and outside == 0):
            print("  FAIL", label)
        assert all(frames[n][y][x] == frames[n][y][W - 1 - x] for x, y in solid)
    # Hit frames have exactly the shape of their drone
    for base, hit in ((0, 2), (3, 6)):
        assert flash(frames[base]) == frames[hit]


def main():
    shared = rest()
    for name, enemies in (("a", enemies_a()), ("b", enemies_b())):
        frames = enemies + shared
        indexed(frames).save(OUT / f"{name}.png")
        write_gpl(OUT / f"{name}.gpl", "enemies " + name)
        check(name, frames)


if __name__ == "__main__":
    main()
