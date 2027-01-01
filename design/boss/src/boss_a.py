"""A: an armoured carrier. White plates, amber stripes, a clamshell jaw."""
import math

import numpy as np

from lib import *

NAME, KIND = "BULWARK", "armoured carrier"
W_, H_ = 128, 72
CX, CY = 64, 43


def hull():
    a = Art(W_, H_)
    # engine pods at the rear
    for x0 in (34, 82):
        a.tube(x0, 2, x0 + 11, 22, GUN, base=2.2, gain=2.0)
        a.part(a.box(x0 - 1, 6, x0 + 12, 9, mirror=False), STEEL, base=2.0, bevel=2)
        a.part(a.box(x0 + 1, 1, x0 + 10, 4, mirror=False), GUN, base=1.4, bevel=1)
        a.fix[1:3, x0 + 3:x0 + 9] = OR
        a.fix[1, x0 + 4:x0 + 8] = YE
        for y in (13, 16, 19):
            a.seam([(x0 + 1, y), (x0 + 10, y)], mirror=False, depth=2)
    # rear spine
    a.part(a.poly([(51, 4), (58, 1), (63, 1), (63, 34), (50, 30)]), GUN, base=2.4, bevel=4)
    a.vent(55, 5, 7, 5, step=3)
    # wings
    wing = a.part(a.poly([(46, 13), (32, 13), (22, 18), (6, 31), (2, 40), (5, 47),
                          (18, 52), (33, 47), (47, 43)]), IVORY, base=1.75, bevel=4, grad=1.6)
    # leading edge armour strip in gunmetal under the plates
    a.part(a.poly([(16, 45), (31, 43), (45, 39), (46, 45), (33, 50), (19, 55)]), GUN,
           base=2.3, bevel=2)
    for x in (22, 27, 32, 37):
        a.seam([(x, 47), (x - 1, 52)], depth=2)
    # amber bands, part of the wing plate
    band = wing & (a.poly([(7, 30), (13, 25), (22, 52), (13, 52)]))
    a.stripes(band & (a.mat > 0), AMBER, period=1, width=1, base=2.1)
    a.seam([(7, 30), (13, 25), (22, 51)], depth=1.2)
    a.seam([(33, 14), (36, 23), (46, 24)])
    a.seam([(15, 24), (19, 31), (19, 41), (26, 46)])
    a.seam([(36, 23), (39, 30), (39, 44)])
    a.shade(a.poly([(24, 17), (31, 15), (34, 21), (24, 22)]), -0.8)
    for x, y in ((24, 19), (28, 19), (43, 16), (43, 20), (17, 36), (17, 40), (38, 40), (6, 40)):
        a.rivet(x, y)
    a.vent(40, 27, 5, 4)
    # inset plates: a dark intake and a raised steel cover on each wing
    a.part(a.poly([(37, 15), (44, 15), (45, 23), (39, 22)]), GUN, base=2.0, bevel=2, shadow=1)
    a.vent(39, 17, 5, 3)
    a.part(a.poly([(17, 26), (20, 23), (20, 41), (17, 40)]), STEEL, base=2.0, bevel=2, shadow=1)
    a.part(a.poly([(37, 27), (40, 30), (40, 43), (37, 44)]), STEEL, base=1.8, bevel=2, shadow=1)
    # wing tip gun turrets
    for x0 in (2, 114):
        for bx in (x0 + 2, x0 + 7):
            a.tube(bx, 54, bx + 2, 68, STEEL, base=2.0, gain=2.0)
            a.fix[68, bx:bx + 3] = DS
            a.fix[60:62, bx:bx + 3] = BK
            a.fix[64:66, bx:bx + 3] = ST
            a.fix[64, bx] = W
        a.tube(x0, 36, x0 + 11, 57, GUN, base=2.4, gain=2.2)
        a.part(a.box(x0 - 1, 41, x0 + 12, 45, mirror=False), AMBER, base=2.0, bevel=2)
        a.part(a.box(x0, 55, x0 + 11, 58, mirror=False), STEEL, base=2.2, bevel=2)
        a.dome(x0 + 6, 37, 5.5, 4.5, IVORY, base=2.4)
    a.lamp(7, 50, DS)
    # central hull
    a.part(a.poly([(48, 14), (56, 11), (63, 12), (63, 64), (52, 62), (43, 52), (41, 34),
                   (43, 22)]), IVORY, base=1.8, bevel=5, grad=1.4)
    a.seam([(48, 17), (52, 23), (63, 23)])
    a.seam([(52, 23), (52, 27)])
    a.part(a.poly([(55, 14), (63, 13), (63, 21), (57, 20)]), AMBER, base=2.3, bevel=2)
    a.part(a.poly([(60, 9), (63, 8), (63, 26), (60, 24)]), STEEL, base=2.4, bevel=2)
    for x, y in ((47, 25), (47, 29), (50, 19), (45, 50)):
        a.rivet(x, y)
    a.part(a.poly([(43, 25), (48, 20), (50, 27), (46, 34), (47, 52), (43, 49)]), STEEL,
           base=1.8, bevel=2, shadow=1)
    for y in (37, 41, 45):
        a.seam([(43, y), (46, y)], depth=2)
    # forward prows
    a.part(a.poly([(38, 41), (46, 43), (50, 52), (53, 66), (50, 70), (44, 65), (38, 54),
                   (35, 45)]), IVORY, base=1.8, bevel=4)
    a.part(a.poly([(42, 57), (51, 59), (53, 67), (50, 71), (45, 65)]), AMBER, base=2.2,
           bevel=3)
    a.seam([(39, 45), (45, 48), (48, 55)])
    a.part(a.poly([(38, 47), (41, 48), (45, 58), (42, 57)]), GUN, base=2.2, bevel=2, shadow=1)
    a.lamp(45, 61, DS)
    # socket ring around the core
    a.dome(CX, CY, 17, 16.5, GUN, base=2.6, depth=0.5)
    return a


def hatch(a, mode):
    """The drone hangars on the wings; mode: closed, open."""
    for x0 in (21, 92):
        a.part(a.box(x0, 24, x0 + 14, 39, mirror=False), STEEL, base=2.0, bevel=2)
        inner = a.box(x0 + 2, 26, x0 + 12, 37, mirror=False)
        if mode == "closed":
            a.part(inner, GUN, base=2.6, bevel=2, shadow=0)
            a.seam([(x0 + 7, 26), (x0 + 7, 37)], mirror=False, depth=3)
            for y in (29, 34):
                a.seam([(x0 + 3, y), (x0 + 11, y)], mirror=False)
            a.fix[31:33, x0 + 5] = OR
            a.fix[31:33, x0 + 9] = OR
        else:
            a.part(inner, [BK, BK, BK, DG, G], base=1.0, bevel=4, shadow=0)
            # doors slid aside, a drone's lamps inside
            for dx in (2, 11):
                a.part(a.box(x0 + dx, 26, x0 + dx + 1, 37, mirror=False), STEEL, base=2.4,
                       bevel=1, shadow=1)
            a.dome(x0 + 7.5, 32, 3.6, 4.4, SAGE, base=2.4, shadow=0)
            a.fix[33, x0 + 5:x0 + 10] = YE
            a.fix[34, x0 + 6:x0 + 9] = OR


def core(a, mode):
    """The open core; mode: open, warn, hit."""
    a.dome(CX, CY, 14, 13.5, GUN, base=1.2, depth=0.3, shadow=0)
    # claws holding the core
    for ang in (30, 150, 210, 330):
        x = CX + 12.5 * math.cos(math.radians(ang))
        y = CY + 12 * math.sin(math.radians(ang))
        a.dome(x, y, 2.6, 2.6, STEEL, base=2.4, shadow=1)
    if mode == "hit":
        a.dome(CX, CY, 11, 11, [IV, IV, W, W, W], base=3.0)
        return
    a.paint(a.ell(CX, CY, 12.5, 12.5), DW)
    hot = mode == "warn"
    a.paint(a.ell(CX, CY, 11.5, 11.5), OR if hot else RD)
    a.paint(a.ell(CX, CY, 10, 10), YE if hot else OR)
    a.paint(a.ell(CX - 0.5, CY - 0.5, 7, 7), W if hot else YE)
    a.paint(a.ell(CX - 1, CY - 1, 3.5, 3.5), W)
    # the glow spills onto the socket ring
    for ang in range(0, 360, 30):
        x = int(CX + 14.3 * math.cos(math.radians(ang + 15)))
        y = int(CY + 14.3 * math.sin(math.radians(ang + 15)))
        a.fix[y, x] = YE
        a.fix[y, x - 1 if x < CX else x + 1] = OR
    if not hot:
        # inner iris: a cage over the reactor
        for dx, dy in ((0, 1), (1, 0)):
            for r in range(7, 11):
                for s in (-1, 1):
                    x = int(CX - 0.5 + s * r * dx + (0.5 if s > 0 else 0) * dx)
                    y = int(CY - 0.5 + s * r * dy + (0.5 if s > 0 else 0) * dy)
                    a.fix[y, x] = DW
                    a.fix[y + dx, x + dy] = DW
    else:
        for ang in range(0, 360, 45):
            for r in range(9, 16):
                x = int(CX + r * math.cos(math.radians(ang)))
                y = int(CY + r * math.sin(math.radians(ang)))
                a.fix[y, x] = W if r < 13 else YE
                if not a.mat[y, x]:
                    a.mat[y, x] = 1


def jaw(a, gap):
    """The clamshell, each half moved gap pixels outwards."""
    y, x = np.mgrid[0:H_, 0:W_]
    teeth = np.array([-3, -2, -1, 0, 1, 2, 3, 3, 2, 1, 0, -1, -2, -3])
    for side in (-1, 1):
        cx = CX + side * gap
        disc = a.ell(cx, CY, 14.5, 14.5)
        clip = a.ell(CX, CY, 15, 15)
        edge = cx + teeth[np.clip(y - (CY - 7), 0, 13)]
        half = disc & clip & ((x < edge) if side < 0 else (x >= edge))
        if not half.any():
            continue
        dist = np.hypot(x + 0.5 - cx, y + 0.5 - CY)
        hgt = np.sqrt(np.clip(1 - (dist / 15.5) ** 2, 0, 1)) * 11
        a.part(half, IVORY, height=hgt, base=1.9, gain=3.0, grad=1.4)
        band = half & (y >= CY + 4) & (y <= CY + 9)
        a.paint(band, OR)
        a.paint(band & (y == CY + 4), YE)
        a.paint(band & (((x + side * y) % 6) < 3), BK)
        a.shade(half & (np.abs(y - CY + 5) < 0.5) & (np.abs(x + 0.5 - cx) > 5), -1.8)
        # the teeth: a black bite line with a lit lip
        a.paint(half & (x == edge + (-1 if side < 0 else 0)), BK)
        a.shade(half & (x == edge + (-2 if side < 0 else 1)), -0.9)
        # hinge bolt
        ex = int(cx + side * 9)
        if gap == 0:
            a.fix[CY - 2:CY + 1, ex - 2:ex + 1] = BK
            a.fix[CY - 2:CY, ex - 2:ex] = OR
            a.fix[CY - 2, ex - 2] = YE


def damage(a):
    def crater(cx, cy, r):
        a.shade(a.ell(cx, cy, r + 2, r + 1.5), -1.3)
        a.part(a.ell(cx, cy, r, r * 0.8), [BK, BK, DS, DW, ST], base=1.0, bevel=2, shadow=0)
        a.fix[cy, cx] = OR
        a.fix[cy + 1, cx - 1] = RD
        a.fix[cy - 1, cx + 1] = YE

    def crack(pts):
        a.paint(a.line_mask(pts, mirror=False), BK)

    crater(29, 16, 4)
    crack([(29, 16), (35, 20), (41, 19)])
    crack([(29, 16), (22, 19), (18, 22)])
    crack([(29, 16), (31, 10)])
    crater(101, 49, 4)
    crack([(101, 49), (95, 47), (91, 51), (85, 50)])
    crack([(101, 49), (106, 44), (110, 45)])
    crack([(101, 49), (99, 55)])


def frame(mode):
    """covered, half, open, warn, hit; hatch_open and damaged are variants."""
    a = hull()
    hatch(a, "open" if mode == "hatch" else "closed")
    if mode in ("open", "warn", "hit", "half"):
        core(a, "open" if mode == "half" else mode)
    if mode in ("covered", "hatch", "damaged"):
        jaw(a, 0)
    elif mode == "half":
        jaw(a, 6)
    else:
        jaw(a, 11)
    if mode == "warn":
        for x0 in (2, 114):
            a.fix[36:39, x0 + 4:x0 + 8] = W
            for bx in (x0 + 2, x0 + 7):
                a.fix[66:69, bx:bx + 3] = YE
                a.fix[67, bx + 1] = W
        for x in (44, W_ - 47):
            a.fix[61:63, x:x + 3] = W
    if mode == "damaged":
        damage(a)
    return a.render()


def engines(a_frame, phase):
    """The nozzle glow, the second picture of the engine pieces."""
    f = a_frame.copy()
    for x0 in (34, 82):
        f[0, x0 + 3:x0 + 9] = OR
        f[0, x0 + 5:x0 + 7] = YE
        f[1, x0 + 3:x0 + 9] = YE
        f[1, x0 + 4:x0 + 8] = W
        f[2, x0 + 4:x0 + 8] = YE
    return f


# name of a piece: (state it comes from, state it lies on, x, y, w, h)
# name of a piece: (state it comes from, x, y, w, h)
PIECES = {
    "jaw closed": ("covered", 48, 27, 32, 32),
    "jaw half": ("half", 48, 27, 32, 32),
    "core open": ("open", 48, 27, 32, 32),
    "core warning": ("warn", 48, 27, 32, 32),
    "core hit": ("hit", 48, 27, 32, 32),
    "hatch L open": ("hatch", 16, 23, 32, 18),
    "hatch R open": ("hatch", 80, 23, 32, 18),
    "gun L warning": ("warn", 0, 36, 16, 33),
    "gun R warning": ("warn", 112, 36, 16, 33),
    "prow L warning": ("warn", 32, 60, 16, 5),
    "prow R warning": ("warn", 80, 60, 16, 5),
    "engine L b": ("engine", 32, 0, 16, 3),
    "engine R b": ("engine", 80, 0, 16, 3),
    "damage L": ("damaged", 16, 8, 32, 15),
    "damage R": ("damaged", 80, 42, 32, 16),
}

# state: the pieces which make it out of the covered body
_WARN = ["gun L warning", "gun R warning", "prow L warning", "prow R warning"]
RECIPES = {
    "half": ["jaw half"],
    "open": ["core open"],
    "warn": ["core warning"] + _WARN,
    "hit": ["core hit"],
    "hatch": ["hatch L open", "hatch R open"],
    "engine": ["engine L b", "engine R b"],
    "damaged": ["damage L", "damage R"],
}

def frames():
    f = {m: frame(m) for m in ("covered", "half", "open", "warn", "hit", "damaged", "hatch")}
    f["engine"] = engines(f["covered"], 1)
    return f


# Attack geometry for the mock-up, relative to the body
MOUTH = (64, 58)
GUNS = ((8, 70), (120, 70))
SHOT = "fire"
