"""
Shared by the three looks of the Voidborn gate (issue #6): the tunnel's palette,
small drawing helpers, the assembly of a gate from its parts and the tunnel
around it (the picture rules of src/tunnel.c, ported). Needs Pillow and numpy.

A gate of W tiles, 2 tiles high:  AL, MID.., LL, [LM], LR, MID.., AR
AL/AR anchors on the walls, MID repeats, LL/LR is the lock; an odd width puts LM
between them, so the lock is always exactly in the middle.
"""
import ast
import pathlib

import numpy as np
from PIL import Image

ROOT = pathlib.Path(__file__).resolve().parents[3]
OUT = ROOT / "design" / "gate"


def load_palette():
    cols = []
    for line in (ROOT / "res" / "tiles.gpl").read_text().splitlines():
        f = line.split()
        if len(f) >= 3 and f[0].isdigit():
            cols.append(tuple(int(v) for v in f[:3]))
    assert len(cols) == 16
    return cols


PAL = load_palette()
# Indices of res/tiles.gpl. 0 is free space; 3-7 are pulsed by the game.
FREE, DIM, ICE, G1, G2, G3, G4, G5 = range(8)
HI, MID_, LOW, DARK, INK = 8, 9, 10, 11, 12
AMBER, YELLOW, PALE = 13, 14, 15

H = 32  # two tiles

yy, xx = np.mgrid[0:H, 0:48]


def blank(w):
    return np.zeros((H, w), np.uint8)


def rect(a, x0, y0, x1, y1, c):
    """Inclusive, clipped."""
    a[max(y0, 0):y1 + 1, max(x0, 0):max(x1 + 1, 0)] = c


def put(a, x, y, c):
    if 0 <= y < a.shape[0] and 0 <= x < a.shape[1]:
        a[y, x] = c


def line(a, pts, c):
    for (x0, y0), (x1, y1) in zip(pts, pts[1:]):
        n = max(abs(x1 - x0), abs(y1 - y0), 1)
        for i in range(n + 1):
            put(a, round(x0 + (x1 - x0) * i / n), round(y0 + (y1 - y0) * i / n), c)


def stamp(a, x, y, art, ink):
    """A small drawing given as strings; '.' is left alone."""
    for dy, row in enumerate(art):
        for dx, ch in enumerate(row):
            if ch != ".":
                put(a, x + dx, y + dy, ink[ch])


def crack(a, pts, glow=AMBER, hot=YELLOW):
    """A wide black split with a few embers along its right side."""
    m = np.zeros(a.shape, bool)
    line(m, pts, True)
    core = m.copy()
    core[:, 1:] |= m[:, :-1]
    solid = a > 0
    a[core & solid] = INK
    ys, xs = np.nonzero(m)
    for y, x in zip(ys, xs):
        if y % 5 < 2 and x + 2 < a.shape[1] and a[y, x + 2]:
            a[y, x + 2] = hot if y % 5 == 0 else glow


# Recolouring of the lock while it is hit: everything two steps brighter
LIT = np.array([0, ICE, PALE, G3, G4, G5, PALE, PALE, ICE, ICE, HI, MID_, INK,
                YELLOW, PALE, PALE], np.uint8)


def stadium(width):
    """
    For a lock of 32 or 48 px: offsets from a horizontal segment in its middle
    (a point for 32 px). Shapes made from these give the same left and right
    16 px for both widths.
    """
    stretch = (width - 32) / 2
    x = xx[:, :width] + 0.5 - width / 2
    dx = np.sign(x) * np.maximum(np.abs(x) - stretch, 0)
    dy = yy[:, :width] + 0.5 - H / 2
    return dx, dy


KEEP = 255  # pixel of a mount which leaves the body below as it is


def mounted(body, mount, right):
    """The anchor: the body as in every tile, with the mount (mirrored) over it."""
    if right:
        mount = mount[:, ::-1]
    return np.where(mount == KEEP, body, mount).astype(np.uint8)


# What is left of an anchor after the blast: the width kept in every row. At most
# 8 px, so that even the narrowest passage stays 48 px free; not solid.
TORN = [3, 5, 7, 6, 8, 5, 7, 8, 6, 7, 4, 5, 2, 0, 0, 0, 0, 0, 0, 2, 4, 3, 6, 8, 7, 5, 8, 6,
        7, 4, 5, 2]


def stump(anchor, right):
    a = anchor[:, ::-1].copy() if right else anchor.copy()
    for y, w in enumerate(TORN):
        a[y, w:] = FREE
        if w and a[y, w - 1]:
            a[y, w - 1] = YELLOW if y in (4, 23) else AMBER if y % 3 == 1 else INK
    return a[:, ::-1] if right else a


class Gate:
    """parts: state -> {"AL","MID","LL","LM","LR","AR"} and maybe "MID2"."""

    def __init__(self, key, name, module):
        self.key, self.name = key, name
        self.parts = {}
        closed = self.split(module.anchor, module.mid, module.lock, "closed")
        self.parts["closed"] = closed
        self.parts["hit"] = {k: LIT[closed[k]] for k in ("LL", "LM", "LR")}
        self.parts["damaged"] = self.split(module.anchor, module.mid, module.lock, "damaged")
        self.parts["damaged"]["MID2"] = module.mid("damaged", 1)
        self.parts["open"] = {"AL": stump(closed["AL"], False), "AR": stump(closed["AR"], True)}

    def split(self, anchor, mid, lock, state):
        even, odd = lock(32, state), lock(48, state)
        for a, b in ((even[:, :16], odd[:, :16]), (even[:, 16:], odd[:, 32:])):
            assert (a == b).all(), "lock halves differ between even and odd widths"
        return {"AL": anchor(state, False), "AR": anchor(state, True), "MID": mid(state, 0),
                "LL": odd[:, :16], "LM": odd[:, 16:32], "LR": odd[:, 32:]}

    def assemble(self, width, state):
        """The gate as pixels, 32 x width*16."""
        assert 4 <= width <= 14
        out = blank(width * 16)
        if state == "open":
            out[:, :16] = self.parts["open"]["AL"]
            out[:, -16:] = self.parts["open"]["AR"]
            return out
        base = self.parts["damaged" if state == "damaged" else "closed"]
        lock = dict(base)
        if state == "hit":
            lock.update(self.parts["hit"])
        mids = (width - 4) // 2
        names = ["AL"] + ["MID"] * mids + ["LL"] + ["LM"] * (width % 2) + ["LR"] \
            + ["MID"] * mids + ["AR"]
        assert len(names) == width
        for i, n in enumerate(names):
            if n == "MID" and state == "damaged" and i % 2:
                n = "MID2"
            out[:, i * 16:i * 16 + 16] = lock[n]
        return out

    def sheet(self):
        """Rows: closed, hit, damaged, open. Columns: AL MID LL LM LR AR (MID2)."""
        cols = ["AL", "MID", "LL", "LM", "LR", "AR", "MID2"]
        a = blank(len(cols) * 16)
        rows = []
        for state in ("closed", "hit", "damaged", "open"):
            r = a.copy()
            for i, n in enumerate(cols):
                if n in self.parts[state]:
                    r[:, i * 16:i * 16 + 16] = self.parts[state][n]
            rows.append(r)
        return np.concatenate(rows)

    def unique_tiles(self):
        """Different tiles besides the empty one, per state (new ones only)."""
        seen = {bytes(256)}
        count = {}
        for state in ("closed", "hit", "damaged", "open"):
            n = 0
            for p in self.parts[state].values():
                for y in (0, 16):
                    t = p[y:y + 16].tobytes()
                    n += t not in seen
                    seen.add(t)
            count[state] = n
        return count


def indexed(a):
    im = Image.fromarray(np.asarray(a, np.uint8), "P")
    im.putpalette([v for c in PAL for v in c])
    return im


def rgb(a):
    return indexed(a).convert("RGB")


# ------------------------------------------------------------------ the tunnel
SHEET = None
ROCK, DECOR, EDGE, RARE, SLANT = 6, 26, 46, 166, 175
UP, RIGHT, DOWN, LEFT = 1, 2, 4, 8
# open side mask -> place of the shape in res/tiles.png
COMMON = {2: EDGE, 8: EDGE + 20, "UR": EDGE + 40, "RD": EDGE + 60, "DL": EDGE + 80,
          "LU": EDGE + 100, 3: SLANT, 6: SLANT + 20, 12: SLANT + 40, 9: SLANT + 60}
RARE_MASKS = [1, 4, 5, 7, 10, 11, 13, 14, 15]


def picture(n):
    global SHEET
    if SHEET is None:
        im = Image.open(ROOT / "res" / "tiles.png").convert("RGB")
        look = {c: i for i, c in enumerate(PAL)}
        SHEET = np.array([look[p] for p in im.get_flattened_data()], np.uint8).reshape(-1, 16)
    return SHEET[n * 16:n * 16 + 16]


def tunnel(spans, first_row=0):
    """
    spans: 15 pairs (first, last open column) from the top of the screen down,
    one more is repeated at both ends. Returns the 240x320 play area.
    """
    rows = [spans[0]] + list(spans) + [spans[-1]]
    masks = [[not (a <= c <= b) for c in range(20)] for a, b in rows]
    out = np.zeros((240, 320), np.uint8)
    for r in range(15):
        above, cur, below = masks[r], masks[r + 1], masks[r + 2]

        def rock(m, c):
            return c < 0 or c > 19 or m[c]

        u = first_row + 14 - r
        shift = ((u + 1) >> 1) * 4 % 10
        for c in range(20):
            phase = u % 2 * 10 + (c + shift) % 10
            h = (u * 37 + c * 91 + u * c * 13) % 256
            if not cur[c]:
                n = h >> 4 if h >> 4 < 4 else 0
            else:
                mask = ((0 if rock(above, c) else UP) | (0 if rock(cur, c + 1) else RIGHT)
                        | (0 if rock(below, c) else DOWN) | (0 if rock(cur, c - 1) else LEFT))
                key = mask
                if not mask:
                    key = ("UR" if not rock(above, c + 1) else "RD" if not rock(below, c + 1)
                           else "DL" if not rock(below, c - 1)
                           else "LU" if not rock(above, c - 1) else None)
                if key is None:
                    n = (DECOR if not u & 3 and 86 <= h < 171 else ROCK) + phase
                elif key in COMMON:
                    n = COMMON[key] + phase
                else:
                    n = RARE + RARE_MASKS.index(key)
            out[r * 16:r * 16 + 16, c * 16:c * 16 + 16] = picture(n)
    return out


# --------------------------------------------------------------------- screens
def font():
    tree = ast.parse((ROOT / "tools" / "gen_art.py").read_text())
    for node in tree.body:
        if isinstance(node, ast.Assign) and getattr(node.targets[0], "id", "") == "FONT":
            f = ast.literal_eval(node.value)
    extra = {
        "B": "11110 10001 10001 11110 10001 10001 11110",
        "K": "10001 10010 10100 11000 10100 10010 10001",
        "M": "10001 11011 10101 10101 10001 10001 10001",
        "V": "10001 10001 10001 10001 01010 01010 00100",
    }
    f.update(extra)
    return f


FONT = font()


def text(img, x, y, s, colour):
    for ch in s.upper():
        for dy, row in enumerate(FONT[ch].split()):
            for dx, bit in enumerate(row):
                if bit == "1":
                    img.putpixel((x + dx, y + dy), colour)
        x += 7 if ch != " " else 5


def keyed(name, frame, height):
    im = Image.open(ROOT / "res" / name).convert("RGB")
    c = im.crop((0, frame * height, 32, (frame + 1) * height)).convert("RGBA")
    c.putdata([(0, 0, 0, 0) if p[:3] == (255, 0, 255) else p for p in c.get_flattened_data()])
    return c


def hud(img):
    base = Image.open(ROOT / "res" / "hud.png").convert("RGB")
    img.paste(base.crop((0, 0, 320, 16)), (0, 0))
    img.paste((68, 204, 238), (54, 5, 118, 11))
    img.paste((51, 51, 68), (118, 5, 150, 11))
    for i, x in enumerate((156, 168, 180)):
        sx = 80 if i < 2 else 96
        img.paste(base.crop((sx, 16, sx + 9, 26)), (x, 3))
    for i, x in enumerate((198, 207, 216)):
        sx = 112 if i < 2 else 128
        img.paste(base.crop((sx, 16, sx + 7, 26)), (x, 3))
    for i, d in enumerate("006250"):
        img.paste(base.crop((int(d) * 8, 16, int(d) * 8 + 8, 24)), (264 + i * 8, 4))


def shot(img, x, y, floor_from=0):
    """A pair of the mech's shots, x = the mech's left side."""
    for sx in (x + 2, x + 26):
        for dy in range(10):
            if y + dy < floor_from:
                continue
            for dx in range(4):
                if dx in (1, 2):
                    c = (255, 255, 255) if 2 <= dy < 9 else (119, 238, 238)
                elif 2 <= dy < 8:
                    c = (119, 238, 238)
                else:
                    continue
                img.putpixel((sx + dx, y + dy), c)


def impact(img, x, y):
    for d in range(1, 6):
        for ox, oy in ((-d, d), (d, d), (-d, 0), (d, 0), (0, d)):
            if d < 5 or not oy:
                img.putpixel((x + ox, y + oy), (255, 255, 255) if d < 3 else (255, 221, 51))
    for ox in range(-1, 2):
        for oy in range(-1, 2):
            img.putpixel((x + ox, y + oy), (255, 255, 255))


def left_of(width):
    return (20 - width) // 2


def spans(width, gate_row):
    """A passage which is straight around the gate and changes away from it."""
    a = left_of(width)
    b = a + width - 1
    out = []
    for r in range(15):
        d = r - (gate_row + 3)
        la, lb = a, b
        if d >= 0:                              # below: opens up in steps
            step = min(2, d // 2 + 1)
            la, lb = a - min(step, 1 + (d > 3)), b + min(2, (d + 1) // 3)
        if r < gate_row - 2:                    # above: drifts to one side
            k = min(2, gate_row - 2 - r)
            la, lb = a + k // 2, b + k
        out.append((max(1, la), min(18, lb)))
    return out


def screen(gate, width, state, gate_row=3, scene=True):
    play = tunnel(spans(width, gate_row), 8)
    x0, y0 = left_of(width) * 16, gate_row * 16
    g = gate.assemble(width, "damaged" if state == "damaged" else state)
    play[y0:y0 + H, x0:x0 + g.shape[1]] = g
    img = Image.new("RGB", (320, 256))
    img.paste(rgb(play), (0, 16))
    img = img.convert("RGBA")
    if scene:
        mx = 144
        under = 16 + y0 + H
        if state == "open":
            my = 16 + y0 + 26
            for f, x, y in ((8, x0 + 14, y0 + 2), (9, x0 + width * 16 - 46, y0 + 6),
                            (7, x0 + width * 8 - 32, y0 - 10), (9, x0 + width * 8 + 2, y0 - 14)):
                img.alpha_composite(keyed("drones.png", f, 28), (x, y + 8))
            img.alpha_composite(keyed("module.png", 1, 32), (mx, my + 40))
            shot(img, mx, my - 30)
            shot(img, mx, my - 70)
        else:
            my = 214
            img.alpha_composite(keyed("module.png", 0 if state == "closed" else 1, 32), (mx, my))
            for y in (my - 34, my - 66):
                shot(img, mx, y, under)
            for sx in (mx + 4, mx + 28):
                impact(img, sx, under - 3)
            if state == "damaged":
                img.alpha_composite(keyed("drones.png", 7, 28), (x0 + width * 16 - 58, 16 + y0 + 4))
        # minions at the sides of the widened part below the gate
        a, b = spans(width, gate_row)[12]
        img.alpha_composite(keyed("drones.png", 0, 28), (a * 16 + 2, 168))
        img.alpha_composite(keyed("drones.png", 1, 28), ((b + 1) * 16 - 34, 148))
    hud(img)
    return img.convert("RGB")


def widths(gate):
    """Closed at 4, 9 and 14 tiles and the lit lock at 5, in straight passages."""
    out = Image.new("RGB", (320, 256))
    for i, (w, state) in enumerate(((4, "closed"), (9, "closed"), (14, "closed"), (5, "hit"))):
        a = left_of(w)
        play = tunnel([(a, a + w - 1)] * 15, i * 4)
        play[16:48, a * 16:(a + w) * 16] = gate.assemble(w, state)
        out.paste(rgb(play[0:64]), (0, i * 64))
    return out
