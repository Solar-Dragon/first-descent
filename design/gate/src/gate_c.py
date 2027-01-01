"""C  MAW: a living Voidborn growth, two jaws of fangs with an egg eye."""
from common import *

NAME, KIND = "BROOD MAW", "living growth: interlocking fangs and an eye"

INKS = {"K": INK, "W": PALE, "Y": YELLOW, "A": AMBER, "V": ICE, "H": HI, "M": MID_,
        "L": LOW, "D": DARK}


TOOTH = [
    "KKKKKKKKK",
    "KWWVVVHMK",
    "KWWVVHHMK",
    "KWWVVHHMK",
    ".KWVVHMK.",
    ".KWVVHMK.",
    ".KWVHHMK.",
    "..KWVHK..",
    "..KWVHK..",
    "..KWHMK..",
    "...KWK...",
    "...KWK...",
    "....K....",
]


def gum(a, y0, flip):
    """A band of flesh with a knotted outer edge and a vein, period 16."""
    w = a.shape[1]
    bump = [2, 1, 0, 0, 0, 0, 1, 2, 2, 1, 1, 1, 1, 1, 1, 2]
    for x in range(w):
        col = [FREE] * bump[x % 16] + [INK, HI, MID_, LOW, DARK, DARK, INK, INK]
        col = col[:8]
        col[-1] = INK
        if x % 16 in (7, 8):
            col[2:5] = [INK, DARK, DARK]
        vein = 4 + (1 if 3 <= x % 16 < 11 else 0)
        col[vein] = AMBER
        for d, c in enumerate(col):
            a[y0 + (7 - d if flip else d), x] = c


def jaws(a, state, n):
    gum(a, 0, False)
    gum(a, 24, True)
    w = a.shape[1]
    for x in range(0, w, 16):
        upper = blank(9)[:13]
        upper = np.full((13, 9), KEEP, np.uint8)
        stamp(upper, 0, 0, TOOTH, INKS)
        for x0, y0, art in ((x - 1, 7, upper), (x + 7, 12, upper[::-1])):
            for dy in range(art.shape[0]):
                for dx in range(art.shape[1]):
                    if art[dy, dx] != KEEP:
                        put(a, x0 + dx, y0 + dy, art[dy, dx])


def mid(state, n):
    a = blank(16)
    jaws(a, state, n)
    if state == "damaged":
        if n == 0:                                  # a fang and the gum torn out
            rect(a, 0, 12, 7, 31, FREE)
            line(a, [(0, 12), (2, 11), (3, 13), (5, 10), (7, 12)], AMBER)
            line(a, [(1, 24), (0, 27)], MID_)
            line(a, [(6, 26), (7, 29), (6, 31)], AMBER)
            crack(a, [(10, 1), (12, 4), (10, 7)])
            put(a, 3, 17, YELLOW)
            put(a, 3, 18, AMBER)
        else:
            rect(a, 7, 0, 15, 17, FREE)
            line(a, [(7, 17), (9, 19), (11, 16), (13, 20), (15, 18)], AMBER)
            line(a, [(8, 3), (9, 6), (8, 9)], MID_)
            crack(a, [(3, 7), (5, 12), (2, 17)])
            crack(a, [(12, 25), (10, 30)])
    return a


def anchor(state, right):
    body = blank(16)
    jaws(body, state, 0)
    a = np.full((H, 16), KEEP, np.uint8)
    # the hinge of the jaws, rooted in the rock
    for pts in ([(6, 10), (2, 4), (0, 2)], [(6, 16), (0, 15)], [(6, 22), (2, 27), (0, 30)]):
        for dy, c in ((-2, INK), (2, INK), (-1, HI), (0, MID_), (1, LOW)):
            line(a, [(x, y + dy) for x, y in pts], c)
    stamp(a, 1, 9, ["..KKKKK..", ".KHHHMMK.", "KHHMMMLLK", "KHMKKKLLK", "KMKYWAKLK",
                    "KMKYYAKLK", "KMKYAAKDK", "KMKAAAKDK", "KMLKKKDDK", "KLLLDDDDK",
                    "KLLDDDDDK", ".KDDDDDK.", "..KKKKK.."], INKS)
    if state == "damaged":
        crack(a, [(8, 8), (4, 12), (7, 17), (3, 22), (6, 27)])
    return mounted(body, a, right)


def lock(w, state):
    a = blank(w)
    seg = blank(16)
    jaws(seg, "closed", 0)
    for x in (0, w - 16):
        a[:, x:x + 16] = seg
    dx, dy = stadium(w)
    q = np.hypot(dx / 14.5, dy / 16.0)
    lit = -(dx + 1.2 * dy)
    a[q < 1.04] = INK
    shell = np.where(lit > 13, ICE, np.where(lit > 2, HI, np.where(lit > -11, MID_, LOW)))
    a[q < 0.95] = shell[q < 0.95]
    # the eye: an almond opening between two lids
    half = 9.0 * np.clip(1 - (dx / 13.0) ** 2, 0, 1) ** 0.7
    eye = np.abs(dy) < half
    a[(np.abs(dy) < half + 2) & (np.abs(dx) < 13.5)] = INK
    e = np.hypot(dx, dy)
    a[eye] = AMBER
    a[eye & (e < 7)] = YELLOW
    a[eye & (e < 4.5)] = PALE
    a[eye & (np.abs(dx) < 1.5) & (np.abs(dy) < 6)] = INK
    a[eye & (np.abs(dy) < half - 6) & (np.abs(dx) < 2.5)] = INK
    # ribs of the shell
    for x, y in ((5, 4), (w - 6, 4), (5, 27), (w - 6, 27)):
        sx = 1 if x < w / 2 else -1
        sy = 1 if y < 16 else -1
        line(a, [(x, y), (x + 3 * sx, y + 2 * sy), (x + 4 * sx, y + 4 * sy)], INK)
    for x in ((16,) if w == 32 else (16, 32)):
        stamp(a, x - 3, 0, ["KWWVHK", ".KVHK.", "..KK.."], INKS)
        stamp(a, x - 3, 29, ["..KK..", ".KVHK.", "KWWVHK"], INKS)
    if w == 48:
        even = lock(32, "closed")
        a[:, :16] = even[:, :16]
        a[:, 32:] = even[:, 16:]
        # the wide pupil of the long eye glows inside
        rect(a, 18, 14, 29, 17, AMBER)
        rect(a, 19, 15, 28, 16, YELLOW)
        rect(a, 22, 15, 25, 16, PALE)
        for x in (16, 31):                          # the shell's sutures
            rect(a, x, 3, x, 6, INK)
            rect(a, x, 25, x, 28, INK)
    if state == "damaged":
        crack(a, [(8, 2), (11, 6), (8, 9), (6, 14)], AMBER, YELLOW)
        crack(a, [(w - 7, 29), (w - 11, 25), (w - 8, 21), (w - 12, 18)], AMBER, YELLOW)
        crack(a, [(8, 9), (3, 10)])
        crack(a, [(w - 5, 9), (w - 9, 13)], INK, AMBER)     # the eye is hurt
        for x, y in ((11, 23), (12, 24), (12, 25), (12, 26), (12, 27), (11, 28)):
            a[y, x] = AMBER if y < 27 else YELLOW
        stamp(a, w - 13, 0, ["000000000", "000000000", ".0000000.", "..000...."], {"0": FREE})
        if w == 48:
            crack(a, [(21, 3), (24, 7), (22, 9)])
    return a
