"""B  FIELD: two emitters on the walls, energy beams and a crystal generator."""
from common import *

NAME, KIND = "SHOCK FIELD", "energy fence fed by a floating generator"

INKS = {"K": INK, "H": HI, "M": MID_, "L": LOW, "D": DARK, "V": ICE, "A": AMBER,
        "Y": YELLOW, "W": PALE}
BEAMS = (8, 23)


def beams(a, state, n):
    """Two bars of energy of the pulsing colours and arcs between them, period 16."""
    w = a.shape[1]
    wob = [0, 0, 0, -1, -1, -1, 0, 0, 0, 0, 1, 1, 1, 0, 0, 0]
    for x in range(w):
        for i, y0 in enumerate(BEAMS):
            y = y0 + wob[(x + 8 * i) % 16]
            for d, c in ((-3, G1), (-2, G3), (-1, G4), (0, G5), (1, G5), (2, G4), (3, G3), (4, G1)):
                a[y + d, x] = c
            a[y, x] = PALE if (x + 4 * i) % 8 < 3 else G5
    zig = [(0, 12), (3, 15), (5, 13), (8, 18), (11, 16), (13, 19), (15, 20)]
    line(a, zig, G3)
    line(a, [(x, y - 1) for x, y in zig], G5)
    line(a, [(0, 19), (2, 17), (4, 20), (7, 14), (10, 12), (12, 14), (15, 11)], G2)
    if state == "damaged":
        # the beams break up
        cut = ((3, 8), (10, 14)) if n == 0 else ((0, 4), (7, 13))
        rect(a, cut[0][0], 4, cut[0][1], 13, FREE)
        rect(a, cut[1][0], 18, cut[1][1], 28, FREE)
        rect(a, 0, 13, 15, 18, FREE)
        for k, ((x0, x1), y) in enumerate(zip(cut, (8, 23))):
            line(a, [(x0, y), (x0 + 2, y + (5 if k == 0 else -5)), (x0 + 3, y + (3 if k == 0 else -3))], G3)
            for x, yy_ in ((x0 - 1, y), (x1 + 1, y)):
                if 0 <= x < w:
                    rect(a, x, yy_ - 1, x, yy_ + 1, PALE)
            put(a, x0 + 2, y + 2 - 4 * k, YELLOW)
            put(a, x1 - 1, y - 2 + 4 * k, AMBER)


def mid(state, n):
    a = blank(16)
    beams(a, state, n)
    return a


def anchor(state, right):
    body = blank(16)
    beams(body, "closed", 0)
    a = np.full((H, 16), KEEP, np.uint8)
    # the mount on the rock
    rect(a, 0, 1, 7, 30, INK)
    rect(a, 0, 2, 6, 29, LOW)
    rect(a, 0, 2, 1, 29, HI)
    rect(a, 0, 2, 6, 3, MID_)
    rect(a, 5, 3, 6, 29, DARK)
    for y in BEAMS:                              # nozzles
        stamp(a, 3, y - 6, ["KKKKK....", "KVHHMKK..", "KHMMMMMKK", "KMKKKMMHK",
                            "KMKYAKLHK", "KMKAAKLMK", "KLKKKLLMK", "KLLLLLDDK", "KDDDDDKK.",
                            "KKKKKKK.."], INKS)
        stamp(a, 12, y - 2, ["WW", "WW", "WW", "WW"], INKS)
    stamp(a, 1, 13, ["KKKK", "KYYK", "KYAK", "KAAK", "KAAK", "KKKK"], INKS)
    if state == "damaged":
        crack(a, [(7, 2), (3, 9), (5, 15), (2, 22), (6, 29)])
        a[14:18, 2:4] = np.where(a[14:18, 2:4] == YELLOW, AMBER, INK)
        rect(a, 12, 21, 15, 25, FREE)
        rect(a, 14, 19, 15, 28, FREE)
        line(a, [(12, 24), (14, 26), (15, 29)], G3)
    return mounted(body, a, right)


def lock(w, state):
    a = blank(w)
    beams_ = blank(16)
    beams(beams_, "closed", 0)
    for x in (0, w - 16):
        a[:, x:x + 16] = beams_
    dx, dy = stadium(w)
    d = np.maximum(np.abs(dx) * 0.95 + np.abs(dy) * 0.95, np.abs(dy) * 1.02)
    lit = (-dx - dy) > 0
    a[d < 16.6] = INK
    a[d < 15.4] = np.where(lit, HI, LOW)[d < 15.4]
    a[d < 14] = np.where(lit, MID_, DARK)[d < 14]
    a[d < 11.5] = INK
    a[d < 10.5] = DARK
    # the crystal: four facets
    core = d < 9
    a[core] = np.where(dx < 0, np.where(dy < 0, PALE, YELLOW),
                       np.where(dy < 0, YELLOW, AMBER))[core]
    a[(d < 9) & (d >= 8)] = AMBER
    a[d < 2.5] = PALE
    # edge of the facets
    a[core & (np.abs(dy) < 0.6) & (d > 3)] = AMBER
    # horns of the frame, above, below and at the sides
    for x in ((16,) if w == 32 else (16, 32)):
        stamp(a, x - 3, 0, ["KVHHMK", ".KHMK."], INKS)
        stamp(a, x - 3, 30, [".KMLK.", "KMLLDK"], INKS)
    for x in (1, w - 4):
        stamp(a, x, 13, ["KKK", "KWK", "KYK", "KAK", "KYK", "KKK"], INKS)
    if w == 48:                                      # bands which hold the long crystal
        for x in (15, 31):
            rect(a, x, 4, x + 1, 27, INK)
            rect(a, x, 5, x, 26, MID_)
    # the inner columns 15/16 and 31/32 must stay the same as in the narrow lock
    if w == 48:
        even = lock(32, "closed")
        a[:, :16] = even[:, :16]
        a[:, 32:] = even[:, 16:]
    if state == "damaged":
        crack(a, [(9, 3), (7, 9), (11, 13), (9, 19), (12, 23), (11, 29)], INK, PALE)
        crack(a, [(w - 8, 6), (w - 12, 12), (w - 8, 18), (w - 13, 27)], INK, PALE)
        crack(a, [(7, 9), (2, 11)], AMBER)
        dead = (d < 9) & (xx[:, :w] >= w - 16) & (yy[:, :w] > 15)
        a[dead & (a == AMBER)] = LOW
        a[dead & (a == YELLOW)] = AMBER
        if w == 48:
            crack(a, [(20, 8), (24, 15), (21, 23)], INK, PALE)
        for x, y in ((0, 0), (1, 0), (0, 1), (w - 1, 31), (w - 2, 31), (w - 1, 30)):
            a[y, x] = FREE
        rect(a, 0, 4, 2, 12, FREE)
        rect(a, w - 3, 19, w - 1, 28, FREE)
    return a
