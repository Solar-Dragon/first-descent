"""B: a round mothership of wine and pink segments around an iris, and an eye."""
import math

import numpy as np

from lib import *

NAME, KIND = "MATRIARCH", "round mothership"
W_, H_ = 96, 72
MX, MY = 48, 37


def polar(r, deg, cx=MX, cy=MY):
    """0 degrees points down, towards the player; positive to the left."""
    t = math.radians(deg)
    return (cx - 0.5 - r * math.sin(t), cy - 0.5 + r * math.cos(t))


def sector(a, r0, r1, a0, a1):
    n = 8
    pts = [polar(r1, a0 + (a1 - a0) * i / n) for i in range(n + 1)]
    pts += [polar(r0, a1 - (a1 - a0) * i / n) for i in range(n + 1)]
    return a.poly(pts, mirror=False)


def hull():
    a = Art(W_, H_)
    # rear engines
    for x0, y0 in ((24, 3), (62, 3), (43, 1)):
        a.tube(x0, y0, x0 + 9, y0 + 12, GUN, base=2.2, gain=2.0)
        a.part(a.box(x0, y0 + 3, x0 + 9, y0 + 4, mirror=False), STEEL, base=2.0, bevel=1)
        a.fix[y0:y0 + 2, x0 + 2:x0 + 8] = OR
        a.fix[y0, x0 + 3:x0 + 7] = YE
    # struts to the side pods
    a.part(a.box(6, 30, 20, 34), STEEL, base=2.0, bevel=2)
    a.part(a.box(6, 41, 20, 44), GUN, base=2.4, bevel=2)
    # horns reaching down, and short ones at the rear
    a.part(a.poly([(15, 47), (24, 53), (27, 62), (31, 71), (21, 66), (16, 58)]), STEEL,
           base=2.2, bevel=3)
    a.part(a.poly([(18, 52), (22, 55), (25, 63), (20, 59)]), IVORY, base=2.0, bevel=2)
    a.part(a.poly([(14, 22), (13, 8), (17, 13), (24, 14)]), STEEL, base=2.0, bevel=2)
    # outer ring
    a.dome(MX, MY, 35, 33.5, WINE, base=2.0, depth=0.42, gain=2.4, grad=1.4)
    # raised armour segments of the ring, with gaps between
    for centre in (-135, -90, -45, 0, 45, 90, 135, 180):
        hi = centre in (0, -90, 90, 180)
        seg = sector(a, 24, 34.5 if hi else 33, centre - 18, centre + 18)
        a.part(seg, WINE, base=2.5 if hi else 2.0, bevel=3, grad=1.6, shadow=1)
        for d in (-11, 11):
            x, y = polar(30, centre + d)
            a.rivet(int(x + 0.5), int(y + 0.5), mirror=False)
        if centre in (-45, 45):
            for r in (27, 29.5, 32):
                a.seam([polar(r, centre - 8), polar(r, centre + 8)], mirror=False, depth=2.2)
        if centre in (-90, 90, 180):
            a.part(sector(a, 26.5, 30, centre - 7, centre + 7), STEEL, base=2.2, bevel=2,
                   shadow=1)
    # the snout between the horns
    a.part(a.poly([(40, 64), (47, 66), (47, 71), (43, 70)]), STEEL, base=2.2, bevel=2)
    a.lamp(42, 64, OR)
    # side pods with their guns
    for x0 in (1, 81):
        for bx in (x0 + 3, x0 + 8):
            a.tube(bx, 46, bx + 2, 57, STEEL, base=2.0)
            a.fix[57, bx:bx + 3] = BK
        a.dome(x0 + 7, 37, 7, 12, WINE, base=2.4, depth=0.8)
        a.part(a.box(x0 + 1, 35, x0 + 12, 38, mirror=False), STEEL, base=2.0, bevel=2)
        a.lamp(x0 + 6, 30 if x0 < 40 else 30, DS, mirror=False)
    # collar of the iris
    a.dome(MX, MY, 24, 23, STEEL, base=2.0, depth=0.35, gain=2.6, grad=1.2)
    a.paint(a.ell(MX, MY, 20, 19.5), BK)
    for ang in range(22, 360, 45):
        x, y = polar(22, ang)
        a.fix[int(y), int(x):int(x) + 2] = DS
    return a


def hatch(a, mode):
    """The drone bays in the rear diagonal segments."""
    for ang in (135, -135):
        x, y = polar(28.5, ang)
        cx, cy = round(x + 0.5), round(y + 0.5)
        a.dome(cx, cy, 7, 7, STEEL, base=2.0, depth=0.4)
        if mode == "closed":
            a.dome(cx, cy, 5, 5, GUN, base=2.6, depth=0.8, shadow=0)
            a.seam([(cx - 5, cy), (cx + 4, cy)], mirror=False, depth=3)
            a.fix[cy - 1:cy + 1, cx - 1:cx + 1] = OR
        else:
            a.paint(a.ell(cx, cy, 5.2, 5.2), BK)
            a.dome(cx, cy, 3.6, 3.8, SAGE, base=2.4, shadow=0)
            a.fix[cy + 1, cx - 2:cx + 2] = YE


def eye(a, mode):
    if mode == "hit":
        a.dome(MX, MY, 15, 14.5, [IV, IV, W, W, W], base=3.0, shadow=0)
        return
    if mode == "warn":
        a.dome(MX, MY, 17, 16.5, FIRE, base=3.0, gain=1.0, depth=0.5, shadow=0, ink=False)
        a.paint(a.ell(MX, MY, 10, 10), YE)
        a.paint(a.ell(MX - 0.5, MY - 0.5, 7, 7), W)
        a.paint(a.ell(MX, MY, 2.2, 8), RD)
        a.paint(a.ell(MX, MY, 1.2, 6), DW)
        return
    a.dome(MX, MY, 16, 15.5, EYE, base=2.0, gain=2.8, depth=0.7, shadow=0, grad=0.2)
    a.paint(a.ell(MX, MY, 11.5, 11.5), CY)
    a.paint(a.ell(MX, MY, 8.5, 8.5), IV)
    a.paint(a.ell(MX, MY, 6, 6), CY)
    a.paint(a.ell(MX, MY, 3.4, 9), DS)
    a.paint(a.ell(MX, MY, 2, 7.5), BK)
    a.fix[MY - 8:MY - 5, MX - 7:MX - 4] = W
    a.fix[MY - 9, MX - 6:MX - 3] = W
    a.fix[MY + 6, MX + 5] = W


def iris(a, open_):
    """Six blades turning around the eye; open_ 0 closed .. 1 gone into the collar."""
    y, x = np.mgrid[0:H_, 0:W_]
    inside = a.ell(MX, MY, 20, 19.5)
    r0 = open_ * 15.5
    for i in range(6):
        base = i * 60 + 30 + open_ * 35
        # a blade: from the collar to a point beyond the centre, curved
        pts = [polar(23, base - 32), polar(23, base + 4), polar(23, base + 32)]
        if open_ < 0.9:
            pts += [polar(max(r0, 1), base + 45 - open_ * 10),
                    polar(max(r0, 0.5), base - 12)]
        else:
            pts += [polar(15.5, base + 14), polar(14.5, base - 6)]
        blade = a.poly(pts, mirror=False) & inside
        a.part(blade, WINE if i % 2 == 0 else [BK, DW, DW, WI, PK], base=2.7, bevel=3,
               gain=3.0, grad=2.0, shadow=1)
        if open_ < 0.9:
            p, q = polar(17, base + 12), polar(max(r0 + 4, 6), base + 26)
            line = a.line_mask([p, q], mirror=False) & blade
            a.paint(line, PK)
            x_, y_ = polar(16, base - 10)
            a.rivet(int(x_ + 0.5), int(y_ + 0.5), mirror=False)
    if open_ == 0:
        a.dome(MX, MY, 6, 6, STEEL, base=2.2)
        a.dome(MX, MY, 3, 3, GUN, base=2.6, shadow=1)
        a.fix[MY - 1:MY + 1, MX - 1:MX + 1] = OR
        a.fix[MY - 1, MX - 1] = YE


def damage(a):
    def crater(cx, cy, r):
        for dx, dy in ((-r - 3, -3), (r + 1, -r - 1), (r + 3, 2), (-3, r + 2), (-r - 1, r)):
            a.paint(a.line_mask([(cx, cy), (int(cx + dx), int(cy + dy))], mirror=False), BK)
        a.shade(a.ell(cx, cy, r + 2, r + 1.5), -1.3)
        a.part(a.ell(cx, cy, r, r * 0.8), [BK, BK, DS, DW, ST], base=1.0, bevel=2, shadow=0)
        a.fix[cy, cx] = OR
        a.fix[cy + 1, cx - 1] = RD
        a.fix[cy - 1, cx + 1] = YE

    crater(33, 64, 3)
    crater(64, 62, 3)


def frame(mode):
    a = hull()
    hatch(a, "open" if mode == "hatch" else "closed")
    if mode in ("open", "warn", "hit"):
        eye(a, mode)
        iris(a, 1.0)
    elif mode == "half":
        eye(a, "open")
        iris(a, 0.55)
    else:
        iris(a, 0)
    if mode == "warn":
        for ang in range(22, 360, 45):
            x, y = polar(22, ang)
            a.fix[int(y) - 1:int(y) + 2, int(x) - 1:int(x) + 2] = YE
            a.fix[int(y), int(x)] = W
        for x0 in (1, 81):
            a.fix[30:32, x0 + 6:x0 + 8] = W
            for bx in (x0 + 3, x0 + 8):
                a.fix[55:58, bx:bx + 3] = YE
                a.fix[56, bx + 1] = W
    if mode == "damaged":
        damage(a)
    return a.render()


def engines(a_frame, phase):
    f = a_frame.copy()
    for x0, y0 in ((24, 3), (62, 3), (43, 1)):
        f[y0, x0 + 2:x0 + 8] = YE
        f[y0, x0 + 4:x0 + 6] = W
        f[y0 + 1, x0 + 2:x0 + 8] = YE
        f[y0 + 2, x0 + 3:x0 + 7] = OR
    return f


PIECES = {
    "iris closed": ("covered", 16, 14, 64, 44),
    "iris half": ("half", 16, 14, 64, 44),
    "eye open": ("open", 16, 14, 64, 44),
    "eye warning": ("warn", 16, 14, 64, 44),
    "eye hit": ("hit", 32, 22, 32, 30),
    "hatch L open": ("hatch", 16, 10, 32, 14),
    "hatch R open": ("hatch", 48, 10, 32, 14),
    "gun L warning": ("warn", 0, 29, 16, 30),
    "gun R warning": ("warn", 80, 29, 16, 30),
    "engines b": ("engine", 16, 0, 64, 6),
    "damage L": ("damaged", 16, 58, 32, 14),
    "damage R": ("damaged", 48, 56, 32, 14),
}

RECIPES = {
    "half": ["iris half"],
    "open": ["eye open"],
    "warn": ["eye warning", "gun L warning", "gun R warning"],
    "hit": ["eye open", "eye hit"],
    "hatch": ["hatch L open", "hatch R open"],
    "engine": ["engines b"],
    "damaged": ["damage L", "damage R"],
}

def frames():
    f = {m: frame(m) for m in ("covered", "half", "open", "warn", "hit", "damaged", "hatch")}
    f["engine"] = engines(f["covered"], 1)
    return f


MOUTH = (48, 65)
GUNS = ((6, 59), (90, 59))
SHOT = "orb"
