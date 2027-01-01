"""A  BULKHEAD: the Voidborns' armoured clamp door with a slit eye."""
from common import *

NAME, KIND = "BULKHEAD", "armoured clamp door with a visor eye"

BOLT = ["KKK.", "KVHK", "KHMK", ".KK."]
INKS = {"K": INK, "V": ICE, "H": HI, "M": MID_}


def beam(a):
    """The door itself, rows 3-28, the same in every part."""
    w = a.shape[1]
    for y, c in ((3, INK), (4, ICE), (5, HI), (6, HI), (7, MID_), (8, MID_), (9, LOW), (10, INK),
                 (21, INK), (22, HI), (23, MID_), (24, MID_), (25, LOW), (26, DARK), (27, INK)):
        rect(a, 0, y, w - 1, y, c)
    for y in range(11, 21):                         # hazard stripes
        for x in range(w):
            a[y, x] = AMBER if (x + y) % 8 < 4 else INK
            if y == 11 and a[y, x] == AMBER:
                a[y, x] = YELLOW


def mid(state, n):
    a = blank(16)
    beam(a)
    rect(a, 0, 4, 0, 9, INK)                        # seam between the plates
    rect(a, 1, 5, 1, 8, ICE)
    rect(a, 15, 5, 15, 9, LOW)
    rect(a, 0, 22, 0, 26, INK)
    rect(a, 8, 22, 8, 26, INK)
    stamp(a, 6, 5, BOLT, INKS)
    # pipe on top and two teeth below
    rect(a, 0, 0, 15, 2, INK)
    rect(a, 0, 1, 15, 1, MID_)
    rect(a, 5, 0, 10, 2, INK)
    rect(a, 6, 0, 9, 0, HI)
    rect(a, 6, 1, 9, 2, LOW)
    for x in (1, 9):
        stamp(a, x, 28, ["KHHMMK", ".KHMK.", "..KK.."], INKS)
    if state == "damaged":
        if n == 0:                                  # a bite out of the door
            crack(a, [(5, 4), (8, 10), (5, 15), (8, 21)])
            stamp(a, 4, 18, [".....0...", "..0000...", ".000000..", "000000000", "0000000..",
                             ".00000000", "00000000.", ".0000000.", "000000000", "000000000",
                             "000000000", "000000000", "000000000", "000000000"], {"0": FREE})
            line(a, [(4, 22), (7, 19), (9, 18), (12, 21)], AMBER)
        else:
            crack(a, [(11, 9), (8, 14), (12, 19), (9, 25)])
            stamp(a, 1, 0, ["0000000000", "0000000000", "0000000000", "0000000000", ".00000000.",
                            ".00.00000.", "....000...", ".....0...."], {"0": FREE})
            line(a, [(1, 4), (3, 4), (4, 6), (6, 6), (7, 8), (9, 6), (10, 4)], AMBER)
    return a


def anchor(state, right):
    """A claw which grips the wall; drawn for the left wall, mirrored by hand."""
    body = blank(16)
    beam(body)
    rect(body, 0, 0, 15, 2, INK)
    rect(body, 0, 1, 15, 1, MID_)
    a = np.full((H, 16), KEEP, np.uint8)
    # the clamp: a thick jaw over the whole height
    rect(a, 0, 1, 10, 30, INK)
    rect(a, 1, 2, 9, 29, LOW)
    rect(a, 1, 2, 9, 3, HI)
    rect(a, 1, 2, 2, 29, MID_)
    rect(a, 8, 4, 9, 29, DARK)
    rect(a, 2, 2, 8, 2, ICE)
    # bite into the jaw: pincers towards the rock
    stamp(a, 0, 8, ["KK....", "HHKK..", "MMHHKK", "LLMMK.", "KKKK..", "......",
                    "......", "......", "......", "......", "KKKK..", "HHMMK.",
                    "MMLLKK", "LLKK..", "KK...."],
          {"K": INK, "H": HI, "M": MID_, "L": LOW})
    rect(a, 0, 13, 1, 17, FREE)
    # lamp
    stamp(a, 3, 12, [".KKKK.", "KAYYAK", "KYWYAK", "KYYAAK", "KAAAAK", ".KKKK."],
          {"K": INK, "A": AMBER, "Y": YELLOW, "W": PALE})
    stamp(a, 4, 5, BOLT, INKS)
    stamp(a, 4, 23, BOLT, INKS)
    stamp(a, 11, 28, ["KHMK.", ".KK.."], INKS)
    if state == "damaged":
        crack(a, [(9, 2), (6, 8), (10, 12), (8, 19), (13, 25)])
        a[12:18, 4:8] = np.where(a[12:18, 4:8] == YELLOW, AMBER, a[12:18, 4:8])
        stamp(a, 5, 27, ["00..", "0000", "0000", "0000", "0000"], {"0": FREE})
    a = mounted(body, a, right)
    if right:
        if state == "damaged":
            crack(a, [(3, 6), (6, 10), (2, 24)])
    return a


def lock(w, state):
    a = blank(w)
    beam(a)
    rect(a, 0, 0, w - 1, 2, INK)
    rect(a, 0, 1, w - 1, 1, MID_)
    dx, dy = stadium(w)
    r = np.hypot(dx, dy)
    lit = -(dx + 1.3 * dy) / np.maximum(r, 0.1)        # towards the upper left
    ring = np.where(lit > 0.9, ICE, np.where(lit > 0.2, HI, np.where(lit > -0.7, MID_, LOW)))
    a[r < 16] = INK
    a[r < 15] = ring[r < 15]
    a[r < 11.5] = INK
    a[r < 10.5] = DARK
    a[(r < 10.5) & (lit < -0.2)] = LOW
    a[r < 9] = INK
    a[r < 8] = AMBER
    a[(r < 6) | ((r < 7) & (lit > 0.3))] = YELLOW
    a[r < 3.8] = PALE
    a[(np.abs(dy) < 1) & (np.abs(dx) < 3.6)] = INK    # slit pupil
    a[(np.abs(dy) < 2) & (np.abs(dx) < 1.2)] = INK
    # four studs on the ring
    for x in (6, w - 7):
        for y in (6, 25):
            stamp(a, x - 1, y - 1, ["KKK", "KWK", "KKK"], {"K": INK, "W": PALE})
    for x in (0, w - 1):                              # plate seam outside the ring
        rect(a, x, 22, x, 26, INK)
    if state == "damaged":
        crack(a, [(3, 8), (8, 11), (9, 15), (13, 17)], AMBER, PALE)
        crack(a, [(10, 2), (13, 10), (10, 15), (13, 20), (11, 29)])
        stamp(a, w - 12, 0, ["00000000", "00000000", "00000000", "00000000", "00000000", ".000000.",
                             "..00.00.", "...0...."], {"0": FREE})
        crack(a, [(8, 11), (13, 6), (12, 3)])
        crack(a, [(w - 4, 24), (w - 9, 20), (w - 8, 17), (w - 14, 14)], AMBER, PALE)
        crack(a, [(w - 9, 20), (w - 12, 27)])
        stamp(a, 2, 28, ["000000", ".0000.", "..00.."], {"0": FREE})
        if w == 48:
            crack(a, [(19, 4), (23, 9), (21, 13)])
            crack(a, [(28, 27), (25, 22)])
    return a
