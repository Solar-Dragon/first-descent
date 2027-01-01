"""Small shaded pixel-art toolkit for the boss proposals (issue #13).

A boss frame is built from parts. Every part is a mask with a colour ramp taken
from the 15 shared colours of res/drones.gpl; its bevel or dome is lit from the
upper left and quantised into the ramp, it casts a shadow on the parts below,
and panel seams, rivets, vents and lamps are drawn on top. All original art.
"""
import math
import pathlib

import numpy as np
from PIL import Image, ImageDraw

ROOT = pathlib.Path(__file__).resolve().parents[3]


def load_palette():
    cols = []
    for line in (ROOT / "res" / "drones.gpl").read_text().splitlines():
        f = line.split()
        if len(f) >= 4 and f[0].isdigit():
            cols.append(tuple(int(v) for v in f[:3]))
    assert len(cols) == 16
    return cols


PAL = load_palette()
# Indices of res/drones.gpl
NONE, DG, G, LG, W, DW, WI, PK, ST, RD, YE, BK, IV, DS, CY, OR = range(16)

# Ramps, dark to light
STEEL = [BK, DS, ST, IV, W]
GUN = [BK, BK, DS, ST, IV]
IVORY = [DS, ST, IV, IV, W]
AMBER = [DW, RD, OR, YE, W]
WINE = [BK, DW, WI, PK, IV]
SAGE = [BK, DG, G, LG, IV]
TEAL = [BK, DS, DG, G, LG]
FIRE = [DW, RD, OR, YE, W]
EYE = [DS, DG, CY, IV, W]

LIGHT = np.array([-0.40, -0.72, 0.57])
LIGHT /= np.linalg.norm(LIGHT)
BAYER = np.array([[0.25, 0.75], [0.875, 0.375]])


def shift(a, dy, dx):
    out = np.zeros_like(a)
    h, w = a.shape
    out[max(dy, 0):h + min(dy, 0), max(dx, 0):w + min(dx, 0)] = \
        a[max(-dy, 0):h + min(-dy, 0), max(-dx, 0):w + min(-dx, 0)]
    return out


def grow(m, diag=False):
    r = m | shift(m, 1, 0) | shift(m, -1, 0) | shift(m, 0, 1) | shift(m, 0, -1)
    if diag:
        r |= shift(m, 1, 1) | shift(m, -1, -1) | shift(m, 1, -1) | shift(m, -1, 1)
    return r


def distance(mask, limit):
    d = np.zeros(mask.shape)
    cur = mask.copy()
    k = 0
    while cur.any() and k < limit:
        d[cur] += 1
        cur = cur & ~grow(~cur, diag=(k % 2 == 1))
        k += 1
    return d


class Art:
    def __init__(self, w, h):
        self.w, self.h = w, h
        self.ramps = [None]
        self.mat = np.zeros((h, w), int)          # ramp number, 0 = empty
        self.lev = np.zeros((h, w))               # position in the ramp
        self.fix = np.full((h, w), -1)            # explicit colour

    def copy(self):
        o = Art(self.w, self.h)
        o.ramps = list(self.ramps)
        o.mat, o.lev, o.fix = self.mat.copy(), self.lev.copy(), self.fix.copy()
        return o

    # ---- masks -----------------------------------------------------------
    def poly(self, pts, mirror=True):
        im = Image.new("1", (self.w, self.h), 0)
        ImageDraw.Draw(im).polygon([(x, y) for x, y in pts], fill=1, outline=1)
        m = np.array(im, bool)
        return m | m[:, ::-1] if mirror else m

    def ell(self, cx, cy, rx, ry=None, mirror=False):
        ry = rx if ry is None else ry
        y, x = np.mgrid[0:self.h, 0:self.w]
        m = ((x + 0.5 - cx) / rx) ** 2 + ((y + 0.5 - cy) / ry) ** 2 <= 1.0
        return m | m[:, ::-1] if mirror else m

    def box(self, x0, y0, x1, y1, mirror=True):
        m = np.zeros((self.h, self.w), bool)
        m[max(y0, 0):y1 + 1, max(x0, 0):x1 + 1] = True
        return m | m[:, ::-1] if mirror else m

    # ---- parts -----------------------------------------------------------
    def part(self, m, ramp, base=2.0, bevel=3, gain=2.6, grad=0.7, shadow=2,
             ink=True, height=None, steep=0.85):
        if not m.any():
            return m
        self.ramps.append(ramp)
        n = len(self.ramps) - 1
        solid = self.mat > 0
        if shadow:
            cast = m.copy()
            for i in range(1, shadow + 1):
                cast |= shift(m, i, i // 2)
            self.lev[cast & ~m & solid] -= 1.2
            self.fix[cast & ~m & solid & np.isin(self.fix, [W, IV])] = -1
        if ink:
            edge = grow(m) & ~m & solid
            self.lev[edge] = 0.0
            self.fix[edge] = -1
        if height is None:
            hgt = np.minimum(distance(m, bevel), bevel) * steep
        else:
            hgt = np.where(m, height, 0.0)
        hp = np.pad(hgt, 1, mode="edge")
        hgt_s = (hp[1:-1, 1:-1] * 2 + hp[:-2, 1:-1] + hp[2:, 1:-1]
                 + hp[1:-1, :-2] + hp[1:-1, 2:]) / 6
        gy, gx = np.gradient(hgt_s)
        nz = 1 / np.sqrt(gx * gx + gy * gy + 1)
        inten = (-gx * LIGHT[0] - gy * LIGHT[1] + LIGHT[2]) * nz
        ys = np.nonzero(m)[0]
        yy = np.mgrid[0:self.h, 0:self.w][0]
        t = (yy - ys.min()) / max(1, ys.max() - ys.min())
        lev = base + (inten - LIGHT[2]) * gain + grad * (0.5 - t)
        self.mat[m] = n
        self.lev[m] = lev[m]
        self.fix[m] = -1
        return m

    def dome(self, cx, cy, rx, ry, ramp, depth=1.0, **kw):
        y, x = np.mgrid[0:self.h, 0:self.w]
        q = ((x + 0.5 - cx) / rx) ** 2 + ((y + 0.5 - cy) / ry) ** 2
        m = q <= 1.0
        hgt = np.sqrt(np.clip(1 - q, 0, 1)) * min(rx, ry) * depth
        return self.part(m, ramp, height=hgt, **kw)

    def tube(self, x0, y0, x1, y1, ramp, **kw):
        """A vertical cylinder."""
        m = self.box(x0, y0, x1, y1, mirror=False)
        x = np.mgrid[0:self.h, 0:self.w][1]
        r = (x1 - x0 + 1) / 2
        q = ((x + 0.5 - (x0 + r)) / r) ** 2
        return self.part(m, ramp, height=np.sqrt(np.clip(1 - q, 0, 1)) * r, **kw)

    def both(self, fn, *a, **kw):
        """Calls fn(x) for the left side and its mirror image."""
        fn(False, *a, **kw)
        fn(True, *a, **kw)

    # ---- details ---------------------------------------------------------
    def _pts(self, pts, mirror):
        sets = [pts]
        if mirror:
            sets.append([(self.w - 1 - x, y) for x, y in pts])
        return sets

    def line_mask(self, pts, mirror=True):
        im = Image.new("1", (self.w, self.h), 0)
        d = ImageDraw.Draw(im)
        for s in self._pts(pts, mirror):
            d.line(s, fill=1)
        return np.array(im, bool)

    def seam(self, pts, mirror=True, depth=1.6):
        m = self.line_mask(pts, mirror) & (self.mat > 0)
        hi = shift(m, 1, 0) & ~m & (self.mat > 0)
        self.lev[hi] += 0.8
        self.lev[m] -= depth
        self.fix[m] = -1

    def shade(self, m, d):
        self.lev[m & (self.mat > 0)] += d

    def dot(self, x, y, c, mirror=True):
        for s in self._pts([(x, y)], mirror):
            px, py = s[0]
            self.fix[py, px] = c
            if not self.mat[py, px]:
                self.ramps.append([c] * 5)
                self.mat[py, px] = len(self.ramps) - 1

    def paint(self, m, c):
        self.fix[m & (self.mat > 0)] = c

    def rivet(self, x, y, mirror=True):
        for s in self._pts([(x, y)], mirror):
            px, py = s[0]
            if self.mat[py, px]:
                self.lev[py, px] += 1.6
                self.lev[py + 1, px] -= 1.6

    def vent(self, x, y, w, n, step=2, mirror=True):
        for i in range(n):
            yy = y + i * step
            self.seam([(x, yy), (x + w - 1, yy)], mirror, depth=2.4)

    def lamp(self, x, y, c, mirror=True):
        """A 2x2 lamp in a dark socket."""
        for s in self._pts([(x, y)], mirror):
            px, py = s[0]
            if px != x:
                px -= 1
            sock = self.box(px - 1, py - 1, px + 2, py + 2, mirror=False)
            self.fix[sock & (self.mat > 0)] = BK
            self.fix[py:py + 2, px:px + 2] = c
            self.fix[py, px] = W if c != DS else ST

    def stripes(self, m, ramp, period=6, width=3, base=2.0, slope=1):
        """Diagonal hazard stripes over an existing part."""
        y, x = np.mgrid[0:self.h, 0:self.w]
        xm = np.minimum(x, self.w - 1 - x)
        sel = m & (((xm * slope + y) % period) < width) & (self.mat > 0)
        self.ramps.append(ramp)
        n = len(self.ramps) - 1
        self.lev[sel] += base - 2.0
        self.mat[sel] = n

    # ---- output ----------------------------------------------------------
    def render(self, outline=True):
        dy, dx = np.mgrid[0:self.h, 0:self.w]
        lev = self.lev.copy()
        # A little ordered dithering only at the borders between two shades
        frac = lev - np.floor(lev)
        near = np.abs(frac - 0.5) < 0.14
        d = BAYER[dy % 2, dx % 2]
        idx = np.where(near, np.floor(lev + d * 0.999), np.floor(lev + 0.5))
        idx = np.clip(idx, 0, 4).astype(int)
        out = np.zeros((self.h, self.w), np.uint8)
        for n in range(1, len(self.ramps)):
            sel = self.mat == n
            out[sel] = np.array(self.ramps[n])[idx[sel]]
        out[self.fix >= 0] = self.fix[self.fix >= 0]
        if outline:
            solid = out > 0
            out[grow(solid) & ~solid] = BK
        return out


def to_image(a):
    """Indexed image with the shared palette, 0 magenta."""
    im = Image.fromarray(np.asarray(a, np.uint8), "P")
    flat = [v for c in PAL for v in c]
    im.putpalette(flat + [0] * (768 - len(flat)))
    return im


def rgba(a):
    a = np.asarray(a)
    lut = np.array([c + (255,) for c in PAL], np.uint8)
    lut[0] = (0, 0, 0, 0)
    return Image.fromarray(lut[a], "RGBA")


def bytes4(w, h):
    assert w % 16 == 0
    return w // 8 * h * 4
