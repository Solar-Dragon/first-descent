"""Attacks, HP bar, mock-up screens and sheets, shared by the three looks."""
import ast
import math

import numpy as np
from PIL import Image

from lib import *

OUT = ROOT / "design" / "boss"


def font():
    """The HUD's font from tools/gen_art.py (read, not imported) plus three letters."""
    tree = ast.parse((ROOT / "tools" / "gen_art.py").read_text())
    for node in tree.body:
        if isinstance(node, ast.Assign) and getattr(node.targets[0], "id", "") == "FONT":
            f = ast.literal_eval(node.value)
    f["B"] = "11110 10001 10001 11110 10001 10001 11110"
    f["K"] = "10001 10010 10100 11000 10100 10010 10001"
    f["M"] = "10001 11011 10101 10101 10001 10001 10001"
    f["J"] = "00111 00010 00010 00010 00010 10010 01100"
    f["V"] = "10001 10001 10001 10001 01010 01010 00100"
    f["X"] = "10001 10001 01010 00100 01010 10001 10001"
    f["-"] = "00000 00000 00000 11111 00000 00000 00000"
    f["+"] = "00000 00100 00100 11111 00100 00100 00000"
    return f


FONT = font()


def text(a, x, y, s, c):
    for ch in s.upper():
        for dy, row in enumerate(FONT[ch].split()):
            for dx, bit in enumerate(row):
                if bit == "1" and 0 <= x + dx < a.shape[1]:
                    a[y + dy, x + dx] = c
        x += 7 if ch != " " else 5


def hpbar(name, value=0.7):
    """320x12: name and bar in the five colours the HUD may use (11-15)."""
    a = np.full((12, 320), BK, np.uint8)
    text(a, 8, 2, name, IV)
    x0 = 84
    a[1:11, x0:314] = DS
    a[2:10, x0 + 1:313] = BK
    total = 57
    for i in range(total):
        x = x0 + 2 + i * 4
        full = i < round(total * value)
        a[3:9, x:x + 3] = OR if full else DS
        if full:
            a[3, x:x + 3] = IV
    a[11, :] = DS
    return a


def flame():
    """Wide flame: a root under the mouth, two body pictures and a tip, 48x16."""
    def pic(kind, phase):
        a = np.zeros((16, 48), np.uint8)
        for y in range(16):
            for x in range(48):
                t = 2 * math.pi * y / 16
                half = 17 + 2.5 * math.sin(t + phase) + 1.5 * math.sin(2 * t - x / 5 + phase)
                if kind == "root":
                    half = 6 + 13 * min(1, y / 13) + 1.2 * math.sin(t * 2)
                if kind == "tip":
                    half *= max(0, 1 - (y / 15.5) ** 2)
                    half += 2.5 * math.sin(x * 1.3 + y * 0.6) * (y / 16)
                if half <= 0:
                    continue
                wob = 1.8 * math.sin(t + phase * 1.7)
                d = abs(x + 0.5 - 24 - wob * (kind != "root")) / half
                d += 0.13 * math.sin(x * 0.9 + 3 * t + phase) + 0.09 * math.sin(x * 0.45 - 2 * t)
                d += 0.12 * math.sin(2 * t + x * 0.25 + 2 * phase) * math.sin(t - x * 0.6)
                if kind == "tip":
                    d += 0.25 * y / 16
                for limit, col in ((0.28, W), (0.5, YE), (0.72, OR), (0.9, RD), (1.04, DW)):
                    if d < limit:
                        a[y, x] = col
                        break
        return a

    return {"flame root": pic("root", 0), "flame body a": pic("body", 0),
            "flame body b": pic("body", 2.6), "flame tip": pic("tip", 1.0)}


def shots(kind):
    """Two pictures of an aimed shot, 16x16."""
    out = {}
    for n in range(2):
        a = np.zeros((16, 16), np.uint8)
        y, x = np.mgrid[0:16, 0:16]
        dx, dy = x - 7.5, y - 7.5
        if kind == "fire":      # a bolt with a tail pointing back up
            r = np.hypot(dx, dy - 2.5)
            tail = (dy < 2.5) & (np.abs(dx) < (dy + 8.5) * 0.36 - n * np.abs((y % 3) - 1) * 0.7)
            a[tail] = RD
            a[tail & (np.abs(dx) < (dy + 6) * 0.2)] = OR
            a[r < 5] = OR
            a[r < 3.7] = YE
            a[r < 2.2] = W
        else:                   # an orb with four sparks turning around it
            r = np.hypot(dx, dy)
            outer, mid, core = (DG, LG, YE) if kind == "venom" else (WI, PK, IV)
            a[r < 4.4] = outer
            a[r < 3.6] = mid
            a[r < 2.5] = core
            a[r < 1.5] = W
            for k in range(4):
                t = k * math.pi / 2 + n * math.pi / 4
                for d, col in ((6.6, mid), (5.4, core)):
                    a[int(round(7.5 + d * math.sin(t))), int(round(7.5 + d * math.cos(t)))] = col
        a[grow(a > 0) & (a == 0)] = BK
        out["shot " + "ab"[n]] = a
    return out


def cavern():
    """A wide cave of the tunnel tiles with narrow wavy walls, 320x256 RGB."""
    sheet = Image.open(ROOT / "design" / "tunnel" / "a_tiles.png").convert("RGB")

    def tile(i):
        return sheet.crop((i % 16 * 16, i // 16 * 16, i % 16 * 16 + 16, i // 16 * 16 + 16))

    img = Image.new("RGB", (320, 256))
    rng = np.random.default_rng(3)
    # inner column of the wall in each row; a change of one needs a slanted tile
    left = [1, 1, 1, 2, 2, 2, 1, 1, 0, 0, 1, 1, 1, 2, 1, 1]
    right = [1, 2, 2, 2, 1, 1, 0, 0, 1, 1, 2, 2, 1, 1, 1, 1]
    for r in range(16):
        for c in range(20):
            phase = (c - 4 * (r // 2)) % 10 + r % 2 * 10
            dc = min(c, 19 - c)
            col = left if c < 10 else right
            edge, above = col[r], col[r - 1] if r else col[r]
            if edge > above:        # wider: rock below the slant
                edge_at, shape = edge, 20 if c < 10 else 80
            elif edge < above:      # narrower again: rock above the slant
                edge_at, shape = above, 40 if c < 10 else 100
            else:
                edge_at, shape = edge, 0 if c < 10 else 60
            if dc < edge_at:
                n = (26 if (c * 7 + r * 5) % 9 == 0 else 6) + phase
            elif dc == edge_at:
                n = 46 + shape + phase
            else:
                n = int(rng.choice(4, p=[0.6, 0.2, 0.1, 0.1]))
            img.paste(tile(n), (c * 16, r * 16))
    return img


def hud(img):
    base = Image.open(ROOT / "res" / "hud.png").convert("RGB")
    img.paste(base.crop((0, 0, 320, 16)), (0, 0))
    a = np.zeros((16, 320), np.uint8)
    a[5:11, 54:150] = DS
    a[5:11, 54:118] = CY
    img.alpha_composite(rgba(a), (0, 0))
    for i, x in enumerate((156, 168, 180)):
        sx = 80 if i < 2 else 96
        img.paste(base.crop((sx, 16, sx + 9, 26)), (x, 3))
    for i, x in enumerate((198, 207, 216)):
        sx = 112 if i < 1 else 128
        img.paste(base.crop((sx, 16, sx + 7, 26)), (x, 3))
    for i, d in enumerate("012850"):
        img.paste(base.crop((int(d) * 8, 16, int(d) * 8 + 8, 24)), (264 + i * 8, 4))


def mock(mod, frames, state):
    """state: covered or open."""
    img = cavern().convert("RGBA")
    drones = Image.open(ROOT / "res" / "drones.png").convert("RGB")
    module = Image.open(ROOT / "res" / "module.png").convert("RGB")

    def keyed(sheet, box):
        c = sheet.crop(box).convert("RGBA")
        c.putdata([(0, 0, 0, 0) if p[:3] == (255, 0, 255) else p for p in c.getdata()])
        return c

    def drone(n, x, y):
        img.alpha_composite(keyed(drones, (0, n * 28, 32, n * 28 + 28)), (x, y))

    def put(a, x, y):
        img.alpha_composite(rgba(a), (x, y))

    def player_shots(x, y):
        a = np.zeros((10, 4), np.uint8)
        a[0:10, 1:3] = CY
        a[2:8, 0:4] = CY
        a[2:9, 1:3] = W
        put(a, x + 2, y)
        put(a, x + 26, y)

    bx = (320 - mod.W_) // 2 + {"covered": -14, "open": 10, "warning": 0}[state]
    by = 34
    sh = shots(mod.SHOT)
    if state == "covered":
        f = frames["hatch"]
        mx, my = 128, 214
        put(f, bx, by)
        drone(0, bx - 16, by + mod.H_ + 14)
        drone(1, bx + mod.W_ - 14, by + mod.H_ + 34)
        for y in (150, 182):
            player_shots(mx, y)
        # shots glancing off the armour
        for sx, sy in ((mx + 2, by + mod.H_ - 3), (mx + 26, by + mod.H_ - 8)):
            a = np.zeros((11, 11), np.uint8)
            for d in range(1, 6):
                for ox, oy in ((-d, d), (d, d), (-d, 0), (d, 0)):
                    if d < 5 and 0 <= 5 + oy < 11 and (ox or oy):
                        a[5 + oy, 5 + ox] = W if d < 3 else YE
            a[4:7, 4:7] = W
            put(a, sx - 4, sy)
        img.alpha_composite(keyed(drones, (0, 280, 32, 308)), (60, 180))
    elif state == "warning":
        f = frames["warn"]
        mx, my = 140, 214
        put(f, bx, by)
        drone(0, 40, 130)
        drone(1, 250, 160)
        player_shots(mx, 176)
        player_shots(mx, 144)
    else:
        f = frames["open"]
        mx, my = 70, 214
        put(f, bx, by)
        fl = flame()
        fx, fy = bx + mod.MOUTH[0] - 24, by + mod.MOUTH[1]
        parts = ["flame root", "flame body a", "flame body b", "flame body a",
                 "flame body b", "flame body a", "flame tip"]
        layer = np.zeros((256, 320), np.uint8)
        for i, name in enumerate(parts):
            seg = fl[name]
            y = fy + i * 16
            h = min(16, 256 - y)
            if h > 0:
                region = layer[y:y + h, fx:fx + 48]
                region[seg[:h] > 0] = seg[:h][seg[:h] > 0]
        put(layer, 0, 0)
        for (gx, gy), sx in zip(mod.GUNS, (-1, 1)):
            for i, d in enumerate((10, 44)):
                put(sh["shot " + "ab"[i]], bx + gx - 8 + sx * d // 3, by + gy - 6 + d)
        drone(0, 30, 120)
        drone(1, 262, 150)
        player_shots(mx + 40, 168)
        player_shots(mx + 40, 136)
        img.alpha_composite(keyed(drones, (0, 280, 32, 308)), (250, 208))
    img.alpha_composite(keyed(module, (0, 0 if state == "covered" else 32, 32,
                                       32 if state == "covered" else 64)), (mx, my))
    hud(img)
    put(hpbar(mod.NAME, 1.0 if state == "covered" else 0.55 if state == "open" else 0.62), 0, 16)
    return img.convert("RGB")
