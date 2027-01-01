"""
The Voidborn wall turret (issue #4), in the style of the tunnel (design/tunnel A)
and of the Bulkhead gate (design/gate A), whose palette and drawing helpers it
uses. Drawn for the left wall, 32x32: columns 0-15 the base on the rock,
16-31 the head over the floor; the right wall's one is its mirror image. The
shot leaves between the prongs, see TURRET_MUZZLE_X and _Y in src/config.h.
"""
import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[2] / "gate" / "src"))
from common import (AMBER, DARK, FREE, HI, ICE, INK, KEEP, LIT, LOW, MID_, PALE,  # noqa: E402
                    YELLOW, crack, line, put, rect, stamp)
sys.path.pop(0)
# The boss's design has a module of the same name
del sys.modules["common"]

SIZE = 32
# Pictures of the tile set, see src/tunnel.h: floor, and a straight wall with
# the passage on the right and on the left of it
FLOOR, WALL_LEFT, WALL_RIGHT = 0, 46, 66
STATES = ("idle", "charge1", "charge2", "hit", "wreck")  # as tTurretPicture
CX, CY = 17, 16  # middle of the head

yy, xx = np.mgrid[0:SIZE, 0:SIZE]
BOLT = ["KKK.", "KVHK", "KHMK", ".KK."]
INKS = {"K": INK, "V": ICE, "H": HI, "M": MID_, "L": LOW}


def plate(a, x0, y0, x1, y1):
    """An armour plate with the light from the upper left."""
    rect(a, x0, y0, x1, y1, INK)
    rect(a, x0 + 1, y0 + 1, x1 - 1, y1 - 1, LOW)
    rect(a, x0 + 1, y0 + 1, x1 - 1, y0 + 1, HI)
    rect(a, x0 + 1, y0 + 1, x0 + 1, y1 - 1, MID_)
    rect(a, x0 + 2, y1 - 1, x1 - 1, y1 - 1, DARK)


def base(a):
    """The clamp which bites into the rock, the same while the turret stands."""
    plate(a, 2, 2, 14, 29)
    rect(a, 3, 3, 11, 3, ICE)
    # claws into the rock, above and below
    for y in (0, 27):
        stamp(a, 0, y, ["KKKK.", "KHHMK", "KMLK.", "KLK..", ".K..."], INKS)
    stamp(a, 4, 5, BOLT, INKS)
    stamp(a, 4, 23, BOLT, INKS)
    # ribs towards the head
    for y in (11, 16, 21):
        rect(a, 3, y - 1, 9, y - 1, HI)
        rect(a, 3, y, 9, y, INK)
    # the yoke which holds the head
    plate(a, 9, 6, 17, 25)


def prongs(a, tip):
    """Two jaws towards the passage, the shot forms between them."""
    for y0, y1, edge in ((8, 13, HI), (19, 24, MID_)):
        rect(a, 19, y0, 29, y1, INK)
        rect(a, 19, y0 + 1, 28, y1 - 1, LOW)
        rect(a, 19, y0 + 1, 28, y0 + 1, edge)
        rect(a, 27, y0 + 1, 28, y1 - 1, MID_)
    # the hooked tips
    for y in (13, 19):
        rect(a, 27, y, 29, y, tip)
        put(a, 30, y, INK)
    rect(a, 21, 14, 26, 18, INK)


def head(a, state):
    r = np.hypot(xx + 0.5 - CX, yy + 0.5 - CY)
    lit = -((xx + 0.5 - CX) + 1.3 * (yy + 0.5 - CY)) / np.maximum(r, 0.1)
    ring = np.where(lit > 0.9, ICE, np.where(lit > 0.2, HI, np.where(lit > -0.7, MID_, LOW)))
    a[r < 9.5] = INK
    a[r < 8.5] = ring[r < 8.5]
    a[r < 6.5] = INK
    a[r < 5.5] = DARK
    if state in ("idle", "hit"):
        a[(r < 5) & (np.abs(yy + 0.5 - CY) < 2)] = AMBER
        rect(a, CX - 1, CY - 2, CX, CY + 1, INK)    # slit pupil
    elif state == "charge1":
        a[r < 5.2] = AMBER
        a[r < 4] = YELLOW
        rect(a, CX - 1, CY - 1, CX, CY, PALE)
    else:
        a[r < 8.5] = np.where(lit > -0.3, PALE, YELLOW)[r < 8.5]
        a[r < 6.5] = INK
        a[r < 5.5] = YELLOW
        a[r < 4] = PALE


def turret(state):
    """The overlay of one state for the left wall, KEEP where the tunnel stays."""
    a = np.full((SIZE, SIZE), KEEP, np.uint8)
    if state == "wreck":
        return wreck(a)
    base(a)
    prongs(a, {"idle": HI, "charge1": YELLOW}.get(state, PALE))
    head(a, state)
    # a lamp on the clamp, which warns too
    lamp = {"idle": AMBER, "charge1": YELLOW}.get(state, PALE)
    stamp(a, 3, 13, [".KKK.", "KAAAK", "KAAAK", "KAAAK", ".KKK."], {"K": INK, "A": lamp})
    if state == "charge1":
        rect(a, 25, 15, 26, 17, AMBER)
        put(a, 26, 16, YELLOW)
    elif state == "charge2":
        # the ball of the shot, with sparks
        d = np.hypot(xx + 0.5 - 27, yy + 0.5 - 16.5)
        a[d < 5] = AMBER
        a[d < 4] = YELLOW
        a[d < 2.6] = PALE
        for x0, y0, x1, y1 in ((27, 10, 27, 6), (31, 12, 31, 10), (31, 21, 31, 23),
                               (27, 23, 27, 27), (23, 6, 21, 3), (23, 26, 21, 29)):
            line(a, [(x0, y0), (x1, y1)], YELLOW)
            put(a, x1, y1, PALE)
    elif state == "hit":
        solid = a != KEEP
        a[solid] = LIT[a[solid]]
    return a


def wreck(a):
    """What is left: a burnt clamp, nothing further than 8 px from the wall."""
    plate(a, 2, 2, 14, 29)
    stamp(a, 0, 0, ["KKKK.", "KMMLK", "KLDK.", "KDK..", ".K..."], {**INKS, "D": DARK})
    stamp(a, 0, 27, ["KKKK.", "KMMLK", "KLDK.", "KDK..", ".K..."], {**INKS, "D": DARK})
    stamp(a, 4, 4, BOLT, INKS)
    stamp(a, 4, 24, BOLT, INKS)
    a[a == ICE] = HI
    # the crater where the head was, a broken rest of its ring around it
    r = np.hypot(xx + 0.5 - 15, yy + 0.5 - CY)
    rest = (r >= 7) & (r < 10) & (xx < 22) & ~((yy > 10) & (yy < 18) & (xx > 16))
    a[(r < 11) & (xx >= 15) & (xx < 23)] = KEEP
    a[r < 7.5] = INK
    a[rest] = INK
    a[rest & (r >= 7.5) & (r < 9) & (yy < 22)] = HI
    a[rest & (r >= 8) & (r < 9) & (yy < 10)] = ICE
    a[r < 5] = DARK
    a[r < 3] = INK
    # the torn edge of the crater still glows
    a[(r >= 5) & (r < 6.5) & ((xx + 2 * yy) % 5 < 3)] = AMBER
    a[(r >= 5) & (r < 6.5) & ((xx + 2 * yy) % 7 == 0)] = YELLOW
    for x, y in ((12, 13), (15, 18), (13, 19), (19, 9), (20, 25)):
        rect(a, x, y, x + 1, y + 1, AMBER)
        put(a, x, y, PALE)
    # one jaw bent down, the other torn off
    for dx, c in ((0, INK), (1, HI), (2, MID_), (3, INK)):
        line(a, [(16 + dx, 17), (20 + dx, 22), (19 + dx, 28)], c)
    rect(a, 15, 7, 19, 9, INK)
    rect(a, 15, 8, 18, 8, HI)
    crack(a, [(3, 7), (7, 11), (5, 15), (8, 21), (6, 27)])
    crack(a, [(12, 3), (10, 7), (12, 9)])
    # shards on the floor close to the wall
    for x, y in ((21, 3), (18, 29), (22, 13)):
        stamp(a, x, y, ["KM", ".K"], INKS)
    a[:, 24:] = KEEP
    a[a == FREE] = INK
    return a


def tiles(sheet):
    """
    The rows of the turrets' tiles, 16 wide, from those of the tile set made so
    far: left wall first, then right, the states of STATES, each with the upper
    base and head and the lower ones.
    """
    def picture(n):
        return np.array(sheet[n * 16:n * 16 + 16], np.uint8)

    floor = picture(FLOOR)
    rows = []
    for right in (False, True):
        rock = picture(WALL_RIGHT if right else WALL_LEFT)
        parts = [floor, rock] if right else [rock, floor]
        behind = np.concatenate([np.concatenate(parts, 1)] * 2)
        for state in STATES:
            over = turret(state)
            if right:
                over = over[:, ::-1]
            full = np.where(over == KEEP, behind, over)
            for y in (0, 16):
                # base first, then head
                for x in ((16, 0) if right else (0, 16)):
                    rows += [[int(c) for c in r] for r in full[y:y + 16, x:x + 16]]
    return rows
