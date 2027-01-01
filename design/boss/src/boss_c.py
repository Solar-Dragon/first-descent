"""C: a predatory insect: claws like the drones', wing cases over a burning belly."""
import math

import numpy as np

from lib import *

NAME, KIND = "MANTIS", "insect hunter"
W_, H_ = 128, 72
CX, CY = 64, 26


def hull():
    a = Art(W_, H_)
    # rear stinger engines
    for x0 in (50, 72):
        a.tube(x0, 1, x0 + 5, 12, GUN, base=2.4)
        a.fix[1:3, x0 + 1:x0 + 5] = OR
        a.fix[1, x0 + 2:x0 + 4] = YE
    # hind legs
    for pts in ([(50, 14), (38, 8), (26, 9), (19, 18), (17, 25)],
                [(48, 24), (36, 21), (26, 24), (22, 32)]):
        for (x0, y0), (x1, y1) in zip(pts, pts[1:]):
            leg = a.poly([(x0, y0 - 2), (x1, y1 - 2), (x1 + 1, y1 + 1), (x0, y0 + 2)])
            a.part(leg, SAGE, base=1.8, bevel=2)
        for x, y in pts[1:-1]:
            a.part(a.ell(x + 0.5, y, 2.6, 2.6, mirror=True), STEEL, base=2.2, bevel=2)
    # scythe arms: shoulder, forearm, claw
    a.part(a.poly([(46, 30), (32, 31), (19, 37), (15, 45), (22, 49), (33, 42), (47, 41)]),
           SAGE, base=2.2, bevel=4)
    a.part(a.poly([(15, 40), (8, 46), (8, 56), (13, 63), (22, 63), (20, 53), (24, 45)]),
           SAGE, base=2.3, bevel=4)
    a.part(a.poly([(9, 56), (16, 58), (25, 62), (33, 68), (38, 71), (27, 70), (17, 67),
                   (11, 63)]), STEEL, base=2.3, bevel=3)
    a.part(a.poly([(20, 52), (26, 55), (31, 60), (33, 64), (27, 60), (20, 58)]), IVORY,
           base=2.0, bevel=2)
    for x, y in ((15, 66), (20, 69), (25, 70)):
        pass
    a.seam([(17, 46), (24, 40), (34, 36), (45, 36)])
    a.part(a.ell(20, 44, 5, 5, mirror=True), STEEL, base=2.0, bevel=3)
    a.lamp(19, 43, OR)
    a.part(a.poly([(10, 47), (14, 46), (16, 58), (12, 58)]), AMBER, base=2.0, bevel=2, shadow=1)
    # abdomen
    a.dome(CX, 25, 19, 23, SAGE, base=1.8, depth=0.7, grad=1.0)
    for y in (13, 20, 27, 34, 41):
        a.seam([(47, y - 2), (55, y), (63, y + 1)], depth=2.0)
    # thorax
    a.part(a.poly([(47, 40), (55, 38), (63, 42), (63, 56), (52, 55), (43, 48)]), SAGE,
           base=2.2, bevel=5)
    a.part(a.poly([(56, 42), (63, 45), (63, 52), (58, 51)]), GUN, base=2.6, bevel=2)
    a.seam([(48, 43), (55, 47), (56, 53)])
    # mandibles
    a.part(a.poly([(50, 56), (46, 62), (48, 68), (55, 71), (60, 70), (54, 67), (53, 62),
                   (56, 58)]), IVORY, base=1.8, bevel=3)
    # head
    a.part(a.poly([(53, 50), (63, 48), (63, 66), (58, 66), (50, 60), (48, 55)]), SAGE,
           base=2.4, bevel=5)
    a.dome(53, 57.5, 5, 5.5, AMBER, base=2.4, depth=1.0)
    a.dome(W_ - 53, 57.5, 5, 5.5, AMBER, base=2.4, depth=1.0)
    a.dot(51, 55, W, mirror=False)
    a.dot(W_ - 55, 55, W, mirror=False)
    a.part(a.poly([(60, 53), (63, 52), (63, 64), (61, 63)]), STEEL, base=2.0, bevel=2, shadow=1)
    a.lamp(62, 60, DS)
    return a


HINGE = (55, 9)


def turned(pts, deg, move):
    t = math.radians(deg)
    out = []
    for x, y in pts:
        dx, dy = x - HINGE[0], y - HINGE[1]
        out.append((round(HINGE[0] + dx * math.cos(t) - dy * math.sin(t) - move),
                    round(HINGE[1] + dx * math.sin(t) + dy * math.cos(t))))
    return out


def wings(a, deg, move):
    """The two wing cases, turned outwards by deg around their hinges."""
    def part(pts, ramp, **kw):
        return a.part(a.poly(turned(pts, deg, move)), ramp, **kw)

    part([(63, 8), (55, 3), (46, 7), (41, 17), (41, 31), (47, 42), (55, 49), (63, 44)],
         SAGE, base=2.4, bevel=6, gain=3.0, grad=1.5, shadow=2)
    part([(52, 10), (47, 14), (45, 22), (46, 31), (50, 37), (51, 24)], SAGE, base=3.0,
         bevel=2, shadow=1)
    part([(63, 30), (58, 35), (56, 45), (63, 42)], GUN, base=2.6, bevel=2, shadow=1)
    part([(43, 31), (48, 41), (55, 48), (55, 44), (50, 39), (46, 30)], AMBER, base=2.2,
         bevel=2, shadow=0)
    for line in ([(61, 10), (60, 28), (56, 34)], [(56, 10), (54, 22), (55, 33)]):
        a.seam(turned(line, deg, move))
    for x, y in turned([(58, 14), (58, 20), (58, 26), (45, 16), (49, 8)], deg, move):
        a.rivet(x, y)
    hx, hy = HINGE
    a.part(a.ell(hx - move * 0.3, hy, 4, 4, mirror=True), STEEL, base=2.2, bevel=3)


def belly(a, mode):
    """The burning egg sac which the wing cases hide."""
    ramp = {"open": FIRE, "warn": [OR, YE, YE, W, W], "hit": [IV, IV, W, W, W]}[mode]
    a.dome(CX, 26, 16, 20, GUN, base=1.4, depth=0.5)
    if mode == "hit":
        a.dome(CX, 26, 12.5, 17, ramp, base=3.0)
        ribs(a)
        return
    # a column of swollen pods, each rimmed dark so that it reads as a body
    # part and not as fire
    glow = mode == "warn"
    for x, y, r in ((57, 13, 5.2), (71, 13, 5.2), (64, 9, 4), (55, 37, 4.8), (73, 37, 4.8),
                    (64, 43, 4.2), (64, 26, 10)):
        a.part(a.ell(x, y, r + 1, r + 1), [BK, DW, DW, DW, WI], base=1.0, bevel=1, shadow=0)
        a.dome(x, y, r, r, ramp, base=3.0 if glow else 2.0, depth=1.0, gain=2.8,
               shadow=1, grad=0.2)
        a.fix[y - int(r / 2), x - int(r / 2) - 1:x - int(r / 2) + 1] = W
    a.paint(a.ell(CX, 26, 5.5, 5.5), W if glow else YE)
    a.paint(a.ell(CX, 26, 2.2, 7), DW)
    a.paint(a.ell(CX, 26, 1, 5.5), BK)
    ribs(a)


def ribs(a):
    """The clamps which hold the sac."""
    for y in (15, 24, 33):
        for x0, x1 in ((49, 53), (W_ - 54, W_ - 50)):
            a.part(a.box(x0, y, x1, y + 1, mirror=False), STEEL, base=2.4, bevel=1, shadow=1)


def damage(a):
    def crater(cx, cy, r):
        for dx, dy in ((-r - 3, -3), (r + 1, -r - 1), (r + 3, 2), (-3, r + 2), (-r - 1, r)):
            a.paint(a.line_mask([(cx, cy), (int(cx + dx), int(cy + dy))], mirror=False), BK)
        a.shade(a.ell(cx, cy, r + 2, r + 1.5), -1.3)
        a.part(a.ell(cx, cy, r, r * 0.8), [BK, BK, DS, DW, ST], base=1.0, bevel=2, shadow=0)
        a.fix[cy, cx] = OR
        a.fix[cy + 1, cx - 1] = RD
        a.fix[cy - 1, cx + 1] = YE

    crater(18, 63, 3)
    crater(110, 61, 3)


def frame(mode):
    a = hull()
    if mode in ("open", "warn", "hit"):
        belly(a, mode)
        wings(a, 48, 7)
    elif mode == "half":
        belly(a, "open")
        wings(a, 20, 4)
    else:
        wings(a, 0, 0)
    if mode == "hatch":
        # the drones leave through two vents of the thorax
        for x0 in (44, W_ - 54):
            a.part(a.box(x0, 41, x0 + 9, 50, mirror=False), STEEL, base=2.0, bevel=2)
            a.paint(a.box(x0 + 1, 42, x0 + 8, 49, mirror=False), BK)
            a.dome(x0 + 5, 46, 3.4, 3.6, SAGE, base=2.6, shadow=0)
            a.fix[47, x0 + 3:x0 + 7] = YE
    if mode == "warn":
        a.fix[59:63, 62:66] = W
        a.fix[58, 63:65] = YE
        for x, y in ((35, 69), (19, 43)):
            for px in (x, W_ - 2 - x):
                a.fix[y - 1:y + 2, px - 1:px + 3] = YE
                a.fix[y:y + 1, px:px + 2] = W
    if mode == "damaged":
        damage(a)
    return a.render()


def engines(a_frame, phase):
    f = a_frame.copy()
    for x0 in (50, 72):
        f[1, x0 + 1:x0 + 5] = YE
        f[1, x0 + 2:x0 + 4] = W
        f[2, x0 + 1:x0 + 5] = YE
        f[3, x0 + 2:x0 + 4] = OR
    return f


PIECES = {
    "wings closed": ("covered", 16, 0, 96, 52),
    "wings half": ("half", 16, 0, 96, 52),
    "wings open": ("open", 16, 0, 96, 52),
    "belly warning": ("warn", 48, 2, 32, 47),
    "belly hit": ("hit", 48, 2, 32, 47),
    "vent L open": ("hatch", 32, 39, 32, 14),
    "vent R open": ("hatch", 64, 39, 32, 14),
    "lamp L warning": ("warn", 16, 41, 16, 5),
    "lamp R warning": ("warn", 96, 41, 16, 5),
    "claw L warning": ("warn", 32, 66, 16, 6),
    "claw R warning": ("warn", 80, 66, 16, 6),
    "mouth warning": ("warn", 48, 57, 32, 7),
    "engines b": ("engine", 48, 0, 32, 5),
    "damage L": ("damaged", 0, 54, 32, 18),
    "damage R": ("damaged", 96, 52, 32, 18),
}

_WARN = ["belly warning", "lamp L warning", "lamp R warning", "claw L warning",
         "claw R warning", "mouth warning"]
RECIPES = {
    "half": ["wings half"],
    "open": ["wings open"],
    "warn": ["wings open"] + _WARN,
    "hit": ["wings open", "belly hit"],
    "hatch": ["vent L open", "vent R open"],
    "engine": ["engines b"],
    "damaged": ["damage L", "damage R"],
}

def frames():
    f = {m: frame(m) for m in ("covered", "half", "open", "warn", "hit", "damaged", "hatch")}
    f["engine"] = engines(f["covered"], 1)
    return f


MOUTH = (64, 67)
GUNS = ((36, 71), (92, 71))
SHOT = "venom"
