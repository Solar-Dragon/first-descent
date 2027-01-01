#!/usr/bin/env python3
"""
Three proposals for the tunnel of First Descent (issue #8): tile sets, mock-up
screens made from the game's own generator, long strips and checks. Original
procedural graphics, needs Pillow, numpy, scipy and gcc.

    python3 gen.py [build-dir]

Every tile is computed pixel by pixel from textures which are periodic on a
lattice of tile positions, so neighbouring tiles always fit.
"""
import math
import pathlib
import subprocess
import sys
import tempfile

import numpy as np
from PIL import Image, ImageDraw, ImageFont

SRC = pathlib.Path(__file__).resolve().parent
OUT = SRC.parent
ROOT = OUT.parent.parent
BUILD = pathlib.Path(sys.argv[1]) if len(sys.argv) > 1 else None

COLS = 20
# Tile numbers of src/tunnel.h
FLOOR, CELL, CELL_USED, ROCK, EDGE, CORNER = 0, 4, 5, 6, 8, 24
UP, RIGHT, DOWN, LEFT = 1, 2, 4, 8
# Shapes the generator really produces; the others get a single tile
COMMON = [EDGE + m for m in (2, 3, 6, 8, 9, 12)] + [CORNER + i for i in range(4)]
RARE = [EDGE + m for m in (1, 4, 5, 7, 10, 11, 13, 14, 15)]
LIGHT = np.array([-0.55, -0.65, 0.52])
LIGHT /= np.linalg.norm(LIGHT)

# Palette indices, the same layout as tools/gen_art.py
FLOOR_BASE, FLOOR_DIM, SPARK = 0, 1, 2
G1, G2, G3, G4, G5 = 3, 4, 5, 6, 7          # pulsing glow, faint to core
R4, R3, R2, R1, R0 = 8, 9, 10, 11, 12       # rock, light to darkest
AMBER, YELLOW, WHITE = 13, 14, 15           # energy cell, outline is R0
SHADES = np.array([R0, R1, R2, R3, R4])


def build_dumper():
    exe = (BUILD or pathlib.Path(tempfile.mkdtemp())) / "dump"
    subprocess.check_call(["gcc", "-O2", "-Wall", "-o", str(exe), str(SRC / "dump.c"),
                           str(ROOT / "src" / "tunnel.c")])
    return exe


DUMP = None
SOLID = None


def tunnel(seed, rows):
    out = subprocess.check_output([str(DUMP), "map", str(seed), str(rows)], text=True)
    return np.array([line.split() for line in out.splitlines()], dtype=int)


class Lattice:
    """
    Repetition of the textures: tile (c, r), r growing downwards, equals tile
    (c + a, r) and (c + b, r + d). So there are a*d different positions.
    """
    def __init__(self, a, b, d):
        self.a, self.b, self.d = a, b, d
        self.count = a * d
        self.basis = np.array([[a * 16, b * 16], [0, d * 16]], float)

    def phase(self, c, r):
        q, rest = divmod(r, self.d)
        return rest * self.a + (c - self.b * q) % self.a

    def origin(self, phase):
        """Pixel position of the tile which stands for this phase."""
        rest, c = divmod(phase, self.a)
        return c * 16, rest * 16

    def pixels(self, phase):
        ox, oy = self.origin(phase)
        y, x = np.mgrid[0:16, 0:16]
        return x + ox + 0.5, y + oy + 0.5

    def replicas(self, points, margin=48):
        """All copies of the points around the tiles standing for the phases."""
        width, height = self.a * 16, self.d * 16
        result, origin = [], []
        for i in range(-12, 13):
            for j in range(-12, 13):
                moved = points + self.basis @ np.array([i, j])
                keep = ((moved[:, 0] > -margin) & (moved[:, 0] < width + margin)
                        & (moved[:, 1] > -margin) & (moved[:, 1] < height + margin))
                result.append(moved[keep])
                origin.append(np.nonzero(keep)[0])
        return np.concatenate(result), np.concatenate(origin)

    def scatter(self, rng, spacing):
        """Well spread random points of one period."""
        area = self.a * self.d * 256
        want = int(area / spacing ** 2)
        points = []
        inverse = np.linalg.inv(self.basis)
        for _ in range(want * 60):
            p = self.basis @ rng.random(2)
            ok = True
            for q in points:
                f = inverse @ (p - q)
                f -= np.round(f)
                if np.linalg.norm(self.basis @ f) < spacing * 0.75:
                    ok = False
                    break
            if ok:
                points.append(p)
                if len(points) == want:
                    break
        return np.array(points)

    def noise(self, seed, wavelength, x, y, waves=14):
        """Smooth periodic noise, about -1..1."""
        rng = np.random.default_rng(seed)
        inverse = np.linalg.inv(self.basis).T
        target = 1 / wavelength
        candidates = [np.array([i, j]) for i in range(-30, 31) for j in range(0, 31)
                      if (j or i > 0)]
        freq = [inverse @ n for n in candidates]
        freq.sort(key=lambda f: abs(np.linalg.norm(f) - target))
        total = 0
        for f in freq[:waves]:
            total = total + np.cos(2 * np.pi * (f[0] * x + f[1] * y) + rng.random() * 6.283)
        return total / math.sqrt(waves) / 1.3


def rim_distance(shape):
    """
    Distance into the rock from the tunnel of every pixel, and the outward
    normal of the edge. Negative: free space.
    """
    y, x = np.mgrid[0:16, 0:16]
    if shape >= CORNER:
        cx, cy = ((15, 0), (15, 15), (0, 15), (0, 0))[shape - CORNER]
        dist = np.hypot(x - cx, y - cy) + 0.5
        nx = (cx - x) + (0.5 if cx else -0.5)
        ny = (cy - y) + (0.5 if cy else -0.5)
        length = np.hypot(nx, ny)
        return dist, nx / length, ny / length
    mask = shape - EDGE
    diagonals = {
        UP | RIGHT: (y - x, 0.707, -0.707),
        RIGHT | DOWN: (15 - x - y, 0.707, 0.707),
        DOWN | LEFT: (x - y, -0.707, 0.707),
        LEFT | UP: (x + y - 15, -0.707, -0.707),
    }
    if mask in diagonals:
        depth, nx, ny = diagonals[mask]
        dist = np.where(depth < 0, -1.0, (depth + 0.5) * 0.71)
        return dist, np.full((16, 16), nx), np.full((16, 16), ny)
    sides = [(UP, y, 0, -1), (RIGHT, 15 - x, 1, 0), (DOWN, 15 - y, 0, 1), (LEFT, x, -1, 0)]
    dist = np.full((16, 16), 99.0)
    nx, ny = np.zeros((16, 16)), np.zeros((16, 16))
    for bit, d, sx, sy in sides:
        if mask & bit:
            closer = d + 0.5 < dist
            dist = np.where(closer, d + 0.5, dist)
            nx, ny = np.where(closer, sx, nx), np.where(closer, sy, ny)
    return dist, nx, ny


def polygon(points):
    """Pixels of a tile inside a polygon."""
    img = Image.new("1", (16, 16), 0)
    ImageDraw.Draw(img).polygon([(round(x), round(y)) for x, y in points], fill=1)
    return np.array(img, bool)


def cell_shape(tile, style):
    """The energy cell over a floor tile: a standing yellow crystal or canister."""
    y, x = np.mgrid[0:16, 0:16]
    dx, dy = x - 7.5, y - 7.5
    if style == "B":
        body = (np.abs(dx) <= 4) & (np.abs(dy) <= 6) & ~((np.abs(dx) > 3) & (np.abs(dy) > 5))
    else:
        body = np.abs(dx) / 5.6 + np.maximum(np.abs(dy) - 2, 0) / 5.6 <= 1
    ring = body.copy()
    for sy, sx in ((0, 1), (1, 0), (0, -1), (-1, 0)):
        ring |= np.roll(body, (sy, sx), (0, 1))
    tile = tile.copy()
    tile[ring] = R0
    tile[body] = YELLOW
    tile[body & (dx > 1)] = AMBER
    tile[body & (dx < -1) & (dy < 2)] = WHITE
    if style == "B":
        tile[body & (np.abs(dy) > 4)] = AMBER
        tile[body & (np.abs(dy) == 3.5)] = R0
        tile[body & (np.abs(dy) < 2) & (np.abs(dx) < 1)] = WHITE
    else:
        tile[body & (np.abs(dx) < 1) & (dy < 3)] = WHITE
    for px, py in ((1, 3), (14, 12)):
        tile[py, px] = AMBER
    return tile


# --------------------------------------------------------------------------- A
class Crystal:
    """Faceted blue crystal cave with clusters of shards on the walls."""
    key = "A"
    title = "A  CRYSTAL CAVE"
    lattice = Lattice(10, 4, 2)
    glow = (0x1B4696, 0x3E9BE4, 0xDDF8FF)
    glow_bright = (0x2E6CC0, 0x6CC6FF, 0xF4FFFF)
    colors = {
        FLOOR_BASE: 0x030A22, FLOOR_DIM: 0x08163A, SPARK: 0x8FD8FF,
        R4: 0x3F6CB4, R3: 0x274889, R2: 0x182F63, R1: 0x102049, R0: 0x081030,
        AMBER: 0xEE9911, YELLOW: 0xFFDD33, WHITE: 0xFFFFCC,
    }

    def __init__(self):
        lat = self.lattice
        rng = np.random.default_rng(11)
        base = lat.scatter(rng, 14)
        height = rng.random(len(base)) * 13
        points, origin = lat.replicas(base, 96)
        # Triangulate in a squeezed space: the facets come out as long shards
        # Only here: the looks of issue #31 import this file without scipy
        from scipy.spatial import Delaunay
        u = np.array([0.55, 0.835])
        squeeze = np.eye(2) - 0.62 * np.outer(u, u)
        self.squeeze = squeeze
        self.tri = Delaunay(points @ squeeze)
        p3 = np.c_[points, height[origin]]
        a, b, c = (p3[self.tri.simplices[:, i]] for i in range(3))
        n = np.cross(b - a, c - a)
        n *= np.sign(n[:, 2:3])
        n /= np.linalg.norm(n, axis=1)[:, None]
        centre = (a + b + c) / 3
        # Big masses of light and shadow above the single facets
        value = n @ LIGHT + 0.55 * lat.noise(5, 58, centre[:, 0], centre[:, 1])
        limits = np.quantile(value, [0.27, 0.62, 0.85, 0.955])
        self.level = np.searchsorted(limits, value)

    def facets(self, x, y):
        t = self.tri.find_simplex(np.c_[x.ravel(), y.ravel()] @ self.squeeze).reshape(x.shape)
        return t, self.level[t]

    def base(self, phase):
        x, y = self.lattice.pixels(phase)
        t, level = self.facets(x, y)
        tile = SHADES[level]
        # A lit ridge where a facet meets a much darker one above or left of it
        up, left = self.facets(x, y - 1)[1], self.facets(x - 1, y)[1]
        ridge = (level >= 2) & ((level - up >= 2) | (level - left >= 2))
        tile = np.where(ridge, SHADES[np.minimum(level + 1, 4)], tile)
        # Deep cracks between two dark facets
        right = self.facets(x + 1, y)[0]
        tile = np.where((level <= 1) & (right != t) & (self.facets(x + 1, y)[1] <= 1), R0, tile)
        return tile, level

    def rock(self, phase):
        return self.base(phase)[0]

    def decor(self, phase):
        """A crystal buried in the rock, fully within its tile."""
        tile = self.rock(phase).copy()
        rng = np.random.default_rng(300 + phase)
        for i in range(int(rng.integers(1, 3))):
            cx, cy = rng.uniform(6, 10), rng.uniform(6, 10)
            angle = rng.uniform(-2.3, -0.8) + i * 0.9
            length, width = rng.uniform(5.0, 6.5) - i, 2.6 - 0.5 * i
            ux, uy = math.cos(angle), math.sin(angle)
            vx, vy = -uy, ux

            def at(u, v):
                return (min(14, max(1, cx + ux * u + vx * v)), min(14, max(1, cy + uy * u + vy * v)))
            left = polygon([at(length, 0), at(1, -width), at(-length, -width * 0.6), at(-length, 0)])
            right = polygon([at(length, 0), at(1, width), at(-length, width * 0.6), at(-length, 0)])
            tile[left] = R4
            tile[right] = R2
            tx, ty = at(length - 1, 0)
            tile[round(ty), round(tx)] = SPARK
        return tile

    def edge(self, shape, phase):
        x, y = self.lattice.pixels(phase)
        tile, level = self.base(phase)
        dist, nx, ny = rim_distance(shape)
        wide = 4.6 + 1.8 * self.lattice.noise(9, 17, x, y)
        # The rock catches the light of the edge: facets get brighter
        lit = (dist < wide + 3)
        tile = np.where(lit, SHADES[np.minimum(level + 1, 4)], tile)
        tile = np.where(dist < wide, np.where(level >= 2, G2, R3), tile)
        tile = np.where((dist < wide) & (level >= 4), G3, tile)
        tile = np.where(dist < 3.0, G3, tile)
        tile = np.where(dist < 2.0, G5, tile)
        if shape < CORNER:
            tile = self.cluster(tile, shape, phase, dist, nx, ny)
        return np.where(dist < 0, FLOOR_BASE, tile)

    # Clusters growing to the upper right: per prism its base, tip and half
    # width; the later ones stand in front
    CLUSTERS = [
        [((5, 14), (4, 2), 2.6), ((6, 15), (13, 8), 2.4), ((3, 16), (12, 3), 3.2)],
        [((3, 13), (13, 11), 2.3), ((3, 14), (10, 3), 3.4)],
    ]

    def cluster(self, tile, shape, phase, dist, nx, ny):
        """Fat crystals growing out of the rock behind the bright rim."""
        rng = np.random.default_rng(shape * 101 + phase)
        if rng.random() > 0.34:
            return tile
        prisms = self.CLUSTERS[int(rng.random() < 0.45)]
        ax, ay = float(nx[8, 8]), float(ny[8, 8])
        flip_x = ax < 0
        flip_y = ay > 0 or (ay == 0 and rng.random() < 0.5)
        move_x = (0.5 if ax > 0 else -0.5) if not ay else -ax * 2
        move_y = int(rng.integers(-1, 2)) if not ay else -ay * 1.5
        for base, tip, width in prisms:
            def place(p):
                x = (15 - p[0]) if flip_x else p[0]
                y = (15 - p[1]) if flip_y else p[1]
                return x + move_x, y + move_y
            (bx, by), (tx, ty) = place(base), place(tip)
            length = math.hypot(tx - bx, ty - by)
            ux, uy = (tx - bx) / length, (ty - by) / length
            y, x = np.mgrid[0:16, 0:16]
            u = (x - bx) * ux + (y - by) * uy
            v = (y - by) * ux - (x - bx) * uy
            half = np.minimum(width, (length - u) * 0.8 + 0.3)
            whole = (u >= -0.5) & (u <= length + 0.3) & (np.abs(v) <= half) & (dist >= 2)
            rim = whole.copy()
            for shift in ((0, 1), (1, 0), (0, -1), (-1, 0)):
                rim |= np.roll(whole, shift, (0, 1))
            lit = v * (ux * LIGHT[1] - uy * LIGHT[0]) > 0
            tile = np.where(rim & ~whole & (dist >= 2), R0, tile)
            tile = np.where(whole, np.where(lit, G3, R3), tile)
            tile = np.where(whole & lit & (u > length - width * 1.6), G4, tile)
            tile = np.where(whole & (np.abs(v) < 0.55), G4, tile)
            tile = np.where(whole & (u > length - 2.0) & (np.abs(v) < 1.2), G5, tile)
        return tile

    def floor(self, variant):
        tile = np.full((16, 16), FLOOR_BASE)
        rng = np.random.default_rng(40 + variant)
        for _ in range((0, 1, 2, 1)[variant]):
            x, y = rng.integers(2, 13, 2)
            tile[y, x] = FLOOR_DIM
            tile[y, x + 1] = FLOOR_DIM
            tile[y + 1, x] = FLOOR_DIM
        return tile


# --------------------------------------------------------------------------- B
class Conduit:
    """Ancient plating set into the cave, with conduits of pale light."""
    key = "B"
    title = "B  ANCIENT STRUCTURE"
    lattice = Lattice(5, 2, 4)      # 80 x 64 px, each course shifted by 32 px
    glow = (0x0F4F78, 0x22A0C0, 0xC8FFF4)
    glow_bright = (0x1A70A0, 0x40D0E8, 0xF0FFFF)
    colors = {
        FLOOR_BASE: 0x02091A, FLOOR_DIM: 0x0A1630, SPARK: 0x8CA8D8,
        R4: 0x4A5C8C, R3: 0x2E3C66, R2: 0x1F2A4C, R1: 0x151D38, R0: 0x090D1E,
        AMBER: 0xEE9911, YELLOW: 0xFFDD33, WHITE: 0xFFFFCC,
    }
    # Plates of one period: x, y, width, height, kind
    PLATES = [
        (0, 0, 30, 26, "plain"), (30, 0, 18, 12, "vent"), (30, 12, 18, 14, "plain"),
        (48, 0, 32, 26, "inset"),
        (0, 38, 16, 26, "plain"), (16, 38, 34, 26, "inset"), (50, 38, 30, 12, "plain"),
        (50, 50, 30, 14, "vent"),
    ]

    def __init__(self):
        height, width = 64, 80
        tex = np.full((height, width), R0)
        rng = np.random.default_rng(5)
        for px, py, w, h, kind in self.PLATES:
            face = R2
            for y in range(py + 1, py + h):
                for x in range(px + 1, px + w):
                    u, v = x - px - 1, y - py - 1
                    iw, ih = w - 1, h - 1
                    # Cut corners
                    cut = min(u, iw - 1 - u) + min(v, ih - 1 - v)
                    if cut < 2:
                        continue
                    colour = face
                    if v == 0 or u == 0 or cut == 2 and v < ih / 2:
                        colour = R3
                    if v == ih - 1 or u == iw - 1 or cut == 2 and v >= ih / 2:
                        colour = R1
                    if kind == "inset" and 3 <= u < iw - 3 and 3 <= v < ih - 3:
                        colour = R1
                        if u == 3 or v == 3:
                            colour = R0
                        if u == iw - 4 or v == ih - 4:
                            colour = R3
                    if kind == "vent" and 3 <= u < iw - 3 and 2 <= v < ih - 2:
                        if (v - 2) % 3 == 0:
                            colour = R0
                        elif (v - 2) % 3 == 1:
                            colour = R3
                    tex[y, x] = colour
            if kind == "plain" and h > 20:
                for bx, by in ((px + 4, py + 4), (px + w - 5, py + h - 5)):
                    tex[by, bx] = R4
                    tex[by + 1, bx + 1] = R0
        # Marks of an unknown script on the inset plates: bars and dots
        for gx, gy in ((56, 9), (25, 46)):
            for dx, dy, w, h in ((0, 0, 10, 1), (12, 0, 2, 2), (0, 3, 2, 2), (4, 4, 10, 1),
                                 (0, 8, 6, 1), (8, 7, 2, 2)):
                tex[gy + dy:gy + dy + h, gx + dx:gx + dx + w] = R3
        # Worn surface
        worn = rng.random(tex.shape)
        tex = np.where((worn < 0.035) & (tex == R2), R1, tex)
        tex = np.where((worn > 0.99) & (tex == R2), R3, tex)
        self.tex = tex
        # The conduit: a pipe along the channel between the two courses
        self.pipe(30, 34)

    def pipe(self, y0, y1):
        tex = self.tex
        tex[26:39, :] = R0
        for y, colour in zip(range(y0 - 1, y1 + 2), (R3, R4, G1, G3, G2, R1, R0)):
            tex[y, :] = colour
        for x in (8, 44):
            tex[y0 - 3:y1 + 3, x:x + 6] = R2
            tex[y0 - 3, x:x + 6] = R4
            tex[y0 - 3:y1 + 3, x] = R3
            tex[y0 - 3:y1 + 3, x + 5] = R0
            tex[y0 + 1:y0 + 4, x + 2:x + 4] = G4
        # Feed lines up and down through the courses
        for x, top, bottom in ((47, 0, 28), (15, 36, 64)):
            tex[top:bottom, x - 1] = R0
            tex[top:bottom, x] = R3
            tex[top:bottom, x + 1] = G2
            tex[top:bottom, x + 2] = R0

    def sample(self, x, y):
        x, y = np.floor(x).astype(int), np.floor(y).astype(int)
        course = np.floor_divide(y, 64)
        return self.tex[y % 64, (x - 32 * course) % 80]

    def rock(self, phase):
        return self.sample(*self.lattice.pixels(phase))

    def decor(self, phase):
        """A lamp, a row of lights, a broken plate or rock breaking through."""
        tile = self.rock(phase).copy()
        y, x = np.mgrid[0:16, 0:16]
        r = np.hypot(x - 7.5, y - 7.5)
        kind = phase % 4
        if kind == 0:
            tile[r < 6.2] = R0
            tile[(r < 5.2)] = R3
            tile[(r < 5.2) & (x + y > 15)] = R1
            tile[r < 3.6] = R0
            tile[r < 2.6] = G2
            tile[r < 1.3] = G4
        elif kind == 1:
            box = (x >= 2) & (x <= 13) & (y >= 4) & (y <= 11)
            tile[box] = R0
            for lx in (4, 7, 10):
                tile[6:10, lx:lx + 2] = G2
                tile[6, lx:lx + 2] = G3
            tile[3, 3:13] = R4
            tile[12, 3:13] = R1
        else:
            # The plating is broken: dark rock and rubble show through
            rng = np.random.default_rng(700 + phase)
            angle = np.arctan2(y - 7.5, x - 7.5)
            edge = 5.2 + 1.4 * np.sin(angle * 3 + phase) + np.sin(angle * 5 + 2 * phase)
            hole = r < edge
            tile[(r < edge + 1) & ~hole & (x + y > 14)] = R4
            tile[hole] = R0
            for i in range(4):
                cx, cy = rng.integers(5, 11, 2)
                tile[polygon([(cx - 3, cy), (cx, cy - 2), (cx + 2, cy + 1), (cx - 1, cy + 2)]) & hole] = R1
                tile[cy - 1, cx - 1:cx + 1] = R2
        return tile

    def edge(self, shape, phase):
        x, y = self.lattice.pixels(phase)
        tile = self.rock(phase).copy()
        dist, nx, ny = rim_distance(shape)
        ly, lx = np.mgrid[0:16, 0:16]
        # Position along the edge, repeating every tile
        along = np.where(np.abs(ny) < 0.3, ly, np.where(np.abs(nx) < 0.3, lx, (lx + (ly if nx[8, 8] * ny[8, 8] < 0 else -ly)) // 2))
        lit = (nx * LIGHT[0] + ny * LIGHT[1]) > 0
        # A machined lip: light line, dark gap, metal with lamps, seam
        tile = np.where(dist < 9.0, R0, tile)
        tile = np.where(dist < 8.0, np.where(lit, R3, R2), tile)
        tile = np.where((dist < 8.0) & (dist >= 7.0), np.where(lit, R2, R1), tile)
        tile = np.where((dist < 5.0) & (dist >= 4.0), np.where(lit, R4, R3), tile)
        notch = np.mod(along, 8)
        tile = np.where((dist < 8.0) & (dist >= 4.0) & (notch == 0), R0, tile)
        tile = np.where((dist >= 5.0) & (dist < 7.0) & (notch >= 3) & (notch <= 5), G3, tile)
        tile = np.where(dist < 4.0, R0, tile)
        tile = np.where(dist < 3.0, G3, tile)
        tile = np.where(dist < 2.0, G5, tile)
        return np.where(dist < 0, FLOOR_BASE, tile)

    def floor(self, variant):
        tile = np.full((16, 16), FLOOR_BASE)
        if variant == 1:
            tile[7, 7] = FLOOR_DIM
        if variant == 2:
            tile[3, 3:7] = FLOOR_DIM
            tile[4:6, 3] = FLOOR_DIM
        if variant == 3:
            tile[11:13, 10:12] = FLOOR_DIM
        return tile


# --------------------------------------------------------------------------- C
class Stone:
    """Natural dark stone in relief, glowing veins, a far wall under the floor."""
    key = "C"
    title = "C  DARK STONE AND VEINS"
    lattice = Lattice(17, 4, 1)
    glow = (0x174A80, 0x3288C8, 0xC0ECFF)
    glow_bright = (0x2468A8, 0x58B8F0, 0xF0FCFF)
    colors = {
        FLOOR_BASE: 0x02081A, FLOOR_DIM: 0x07132C, SPARK: 0x9AB4D4,
        R4: 0x55688C, R3: 0x36476A, R2: 0x243250, R1: 0x18223A, R0: 0x0A0F22,
        AMBER: 0xEE9911, YELLOW: 0xFFDD33, WHITE: 0xFFFFCC,
    }
    floor_phases = True

    def __init__(self):
        lat = self.lattice
        rng = np.random.default_rng(23)
        self.stones = lat.replicas(lat.scatter(rng, 25))
        self.radius = rng.uniform(0.8, 1.2, self.stones[1].max() + 1)
        self.far = lat.replicas(lat.scatter(rng, 34))

    def cells(self, points, x, y, weights=None):
        lat = self.lattice
        # Bent coordinates give irregular outlines
        wx = x + 3.0 * lat.noise(1, 19, x, y) + 1.2 * lat.noise(2, 8, x, y)
        wy = y + 3.0 * lat.noise(3, 19, x, y) + 1.2 * lat.noise(4, 8, x, y)
        pts, origin = points
        d = np.hypot(wx[..., None] - pts[:, 0], wy[..., None] - pts[:, 1])
        if weights is not None:
            d = d / weights[origin]
        first = np.argmin(d, axis=-1)
        two = np.partition(d, 1, axis=-1)
        return first, two[..., 1] - two[..., 0], wx, wy

    def height(self, x, y):
        first, gap, _, _ = self.cells(self.stones, x, y, self.radius)
        dome = np.clip(gap / 15.0, 0, 1) ** 0.55
        return dome * 7.5 + 1.3 * self.lattice.noise(6, 10, x, y), gap

    def base(self, phase):
        x, y = self.lattice.pixels(phase)
        h, gap = self.height(x, y)
        hx = (self.height(x + 0.7, y)[0] - self.height(x - 0.7, y)[0]) / 1.4
        hy = (self.height(x, y + 0.7)[0] - self.height(x, y - 0.7)[0]) / 1.4
        n = np.dstack([-hx, -hy, np.ones_like(hx)])
        n /= np.linalg.norm(n, axis=-1)[..., None]
        value = n @ LIGHT + 0.24 * self.lattice.noise(7, 45, x, y)
        level = np.searchsorted([0.15, 0.45, 0.72, 0.92], value)
        level = np.where(gap < 2.2, 0, level)
        return SHADES[level], level, gap

    def veins(self, tile, gap, phase, keep):
        x, y = self.lattice.pixels(phase)
        lat = self.lattice
        v = lat.noise(12, 40, x, y) + 0.25 * lat.noise(13, 11, x, y)
        gx = lat.noise(12, 40, x + 1, y) + 0.25 * lat.noise(13, 11, x + 1, y) - v
        gy = lat.noise(12, 40, x, y + 1) + 0.25 * lat.noise(13, 11, x, y + 1) - v
        width = np.abs(v) / (np.hypot(gx, gy) + 1e-6)
        where = lat.noise(14, 55, x, y)
        line = (width < 0.75) & (where > 0.3) & keep
        tile = np.where((width < 2.0) & (where > 0.4) & keep, R0, tile)
        tile = np.where(line, G1, tile)
        tile = np.where(line & (where > 0.45), G2, tile)
        return np.where(line & (where > 0.75), G4, tile)

    def rock(self, phase):
        tile, _, gap = self.base(phase)
        return self.veins(tile, gap, phase, np.ones((16, 16), bool))

    def decor(self, phase):
        """Small glowing crystals in a crack."""
        tile = self.rock(phase).copy()
        rng = np.random.default_rng(600 + phase)
        for i in range(3):
            cx, cy = rng.integers(3, 12), rng.integers(4, 12)
            size = 3 - (i > 0)
            for dy in range(-size, size + 1):
                half = (size - abs(dy)) // 2
                row = slice(cx - half, cx + half + 1)
                tile[cy + dy, cx - half - 1:cx + half + 2] = R0
                tile[cy + dy, row] = G2
                tile[cy + dy, cx] = G4 if dy < 0 else G3
        return tile

    def edge(self, shape, phase):
        x, y = self.lattice.pixels(phase)
        tile, level, gap = self.base(phase)
        dist, nx, ny = rim_distance(shape)
        wide = 7.0 + 1.6 * self.lattice.noise(15, 15, x, y) + 0.7 * self.lattice.noise(16, 6, x, y)
        tile = self.veins(tile, gap, phase, dist > wide + 2)
        # A rounded ledge: its face catches light of the edge, then drops
        facing = nx * LIGHT[0] + ny * LIGHT[1]
        rough = self.lattice.noise(17, 6, x, y)
        lip = np.where(dist < wide * 0.55, 3, 2) + (facing > 0.2) - (facing < -0.4)
        lip = lip + (rough > 0.55) - (rough < -0.45)
        lip = np.where(gap < 1.0, lip - 2, lip)
        tile = np.where(dist < wide, SHADES[np.clip(lip, 0, 4)], tile)
        tile = np.where((dist >= wide) & (dist < wide + 2.0), R0, tile)
        tile = np.where(dist < 3.2, G2, tile)
        tile = np.where(dist < 2.3, G4, tile)
        tile = np.where(dist < 1.4, G5, tile)
        return np.where(dist < 0, FLOOR_BASE, tile)

    def floor(self, phase):
        """A wall far below: the lit sides of big boulders, dim and dithered."""
        x, y = self.lattice.pixels(phase)

        def dome(x, y):
            gap = self.cells(self.far, x, y)[1]
            return np.clip(gap / 20.0, 0, 1) ** 0.6 * 10
        slope = (dome(x + 1, y + 1) - dome(x - 1, y - 1)) / 2.8
        checker = (np.floor(x) + np.floor(y)) % 2 == 0
        dim = (slope > 0.7) | ((slope > 0.45) & checker)
        return np.where(dim, FLOOR_DIM, FLOOR_BASE)


# ------------------------------------------------------------------- tile sets
class TileSet:
    def __init__(self, style):
        self.style = style
        self.lat = style.lattice
        self.tiles = []
        self.index = {}
        n = self.lat.count
        self.floor_by_phase = getattr(style, "floor_phases", False)
        for i in range(n if self.floor_by_phase else 4):
            self.add(("floor", i), style.floor(i))
        self.add(("cell",), cell_shape(style.floor(0), style.key))
        self.add(("used",), style.floor(0))
        for p in range(n):
            self.add(("rock", p), style.rock(p))
        for p in range(n):
            self.add(("decor", p), style.decor(p))
        for shape in COMMON:
            for p in range(n):
                self.add((shape, p), style.edge(shape, p))
        for shape in RARE:
            self.add((shape, 0), style.edge(shape, 0))

    def add(self, key, tile):
        self.index[key] = len(self.tiles)
        self.tiles.append(tile.astype(np.uint8))

    def pick(self, shape, col, screen_row, uw_row):
        """What the game would do: tile number of the generator to tile of the set."""
        phase = self.lat.phase(col, -uw_row)
        if shape < CELL:
            return ("floor", phase if self.floor_by_phase else shape)
        if shape == CELL:
            return ("cell",)
        if shape == CELL_USED:
            return ("used",)
        if shape <= ROCK + 2:
            hashed = (uw_row * 37 + col * 101 + (uw_row >> 3) * col * 13) % 256
            return ("decor" if hashed < 22 else "rock", phase)
        return (shape, phase if shape in COMMON else 0)

    def render(self, rows, first, count):
        """Rows first .. first+count-1 of flight order, the last one on top."""
        img = np.zeros((count * 16, COLS * 16), np.uint8)
        for i in range(count):
            uw = first + count - 1 - i
            for c in range(COLS):
                key = self.pick(int(rows[uw, c]), c, i, uw)
                img[i * 16:i * 16 + 16, c * 16:c * 16 + 16] = self.tiles[self.index[key]]
        return img

    def palette(self, bright=False):
        keys = self.style.glow_bright if bright else self.style.glow
        ramp = [keys[0], mix(keys[0], keys[1]), keys[1], mix(keys[1], keys[2]), keys[2]]
        colors = dict(self.style.colors)
        colors.update({G1 + i: c for i, c in enumerate(ramp)})
        return [rgb(colors[i]) for i in range(16)]


def rgb(v):
    return (v >> 16, v >> 8 & 255, v & 255)


def mix(a, b):
    r, g, bl = ((x + y) // 2 for x, y in zip(rgb(a), rgb(b)))
    return r << 16 | g << 8 | bl


def indexed(pixels, palette):
    img = Image.fromarray(pixels, "P")
    img.putpalette([v for c in palette for v in c])
    return img


# --------------------------------------------------------------------- mock-up
def read_gpl(path):
    lines = path.read_text().splitlines()
    return [tuple(map(int, l.split()[:3])) for l in lines if l.strip()[:1].isdigit()]


def sprite(path, top, height):
    img = Image.open(path).convert("RGB").crop((0, top, 32, top + height))
    data = np.array(img)
    alpha = ~((data[..., 0] == 255) & (data[..., 1] == 0) & (data[..., 2] == 255))
    return Image.fromarray(np.dstack([data, alpha * 255]).astype(np.uint8), "RGBA")


def hud_panel():
    sheet = Image.open(ROOT / "res" / "hud.png").convert("RGB")
    colors = read_gpl(ROOT / "res" / "drones.gpl")
    panel = sheet.crop((0, 0, 320, 16))
    draw = ImageDraw.Draw(panel)
    draw.rectangle((54, 5, 54 + 96 - 1, 10), fill=colors[13])
    draw.rectangle((54, 5, 54 + 66, 10), fill=colors[14])
    for i in range(3):
        panel.paste(sheet.crop((80 if i < 2 else 96, 16, (80 if i < 2 else 96) + 9, 26)), (158 + i * 10, 3))
        panel.paste(sheet.crop((112 if i < 2 else 128, 16, (112 if i < 2 else 128) + 7, 26)), (199 + i * 8, 3))
    for i, digit in enumerate("004250"):
        panel.paste(sheet.crop((int(digit) * 8, 16, int(digit) * 8 + 8, 24)), (264 + i * 8, 4))
    return panel


def shot_sprite(level=1):
    colors = read_gpl(ROOT / "res" / "module.gpl")
    rows = [(0x00, 0x18), (0x00, 0x3C), (0x42, 0x3C), (0x42, 0x3C), (0x42, 0x3C),
            (0x42, 0x3C), (0x42, 0x3C), (0x66, 0x18), (0x3C, 0x00), (0x18, 0x00)]
    img = Image.new("RGBA", (4, 10))
    for y, (p0, p1) in enumerate(rows):
        for x in range(8):
            v = (p0 >> (7 - x) & 1) | (p1 >> (7 - x) & 1) << 1
            if v:
                img.putpixel((x // 2, y), colors[{1: 5, 2: 6, 3: 5}[v]] + (255,))
    return img


def enemy_shot():
    colors = read_gpl(ROOT / "res" / "drones.gpl")
    rows = [".ooo.", "oyyyo", "oywyo", "oyyyo", ".ooo."]
    img = Image.new("RGBA", (5, 5))
    for y, row in enumerate(rows):
        for x, ch in enumerate(row):
            if ch != ".":
                img.putpixel((x, y), colors[{"o": 9, "y": 10, "w": 4}[ch]] + (255,))
    return img


def floor_columns(rows, uw):
    return [c for c in range(COLS) if rows[uw, c] < ROCK]


def find_window():
    """A screen with an island, a narrowing and a long open passage."""
    best = None
    for seed in range(1, 60):
        rows = tunnel(seed, 900)
        widths = [len(floor_columns(rows, r)) for r in range(len(rows))]
        for first in range(30, 880):
            part = rows[first:first + 15]
            island = [r for r in range(15) if np.any(np.diff(np.nonzero(part[r] < ROCK)[0]) > 1)]
            if not (4 <= len(island) <= 7 and island[0] >= 6 and island[-1] <= 13):
                continue
            span = [np.ptp(np.nonzero(p < ROCK)[0]) + 1 for p in part]
            shift = abs(int(np.nonzero(part[0] < ROCK)[0][0]) - int(np.nonzero(part[-1] < ROCK)[0][0]))
            score = (max(span) - min(span)) * 3 + shift - abs(len(island) - 5)
            if min(widths[first:first + 6]) >= 8 and (best is None or score > best[0]):
                best = (score, seed, first)
    return best[1], best[2]


def mockup(tileset, rows, first):
    """320x256: HUD above 15 rows of tunnel, with the sprites of the game."""
    rows = rows.copy()

    def free(x, sy, w, h):
        """Is this rectangle of the play area all floor."""
        return all(rows[first + 14 - min(14, max(0, ty // 16)), min(19, max(0, tx // 16))] < ROCK
                   for tx in range(x, x + w, 4) for ty in range(sy, sy + h, 4))

    def place(x, sy, w, h):
        for d in range(0, 200, 2):
            for nx in (x + d, x - d):
                if free(nx - 2, sy, w + 4, h):
                    return nx
        return x

    cell_row = first + 14 - 8
    cols = floor_columns(rows, cell_row)
    rows[cell_row, cols[1]] = CELL
    screen = Image.new("RGB", (320, 256))
    screen.paste(indexed(tileset.render(rows, first, 15), tileset.palette()).convert("RGB"), (0, 16))
    screen.paste(hud_panel(), (0, 0))

    def put(img, x, y):
        screen.paste(img, (x, y + 16), img)

    drones = ROOT / "res" / "drones.png"
    mx = place(144, 188, 32, 32)
    put(sprite(ROOT / "res" / "module.png", 32, 32), mx, 188)
    shot = shot_sprite()
    for y in (158, 112):
        for side in (2, 26):
            if free(mx + side, y, 4, 10):
                put(shot, mx + side, y)
    for i, (x, y) in enumerate(((104, 20), (140, 38), (176, 56), (212, 74))):
        put(sprite(drones, (i % 2) * 28, 28), place(x, y, 32, 28), y)
    put(sprite(drones, 3 * 28, 28), place(48, 98, 32, 28), 98)
    for x, y in ((mx - 30, 150), (mx - 44, 133), (mx + 52, 120)):
        put(enemy_shot(), place(x, y, 5, 5), y)
    put(sprite(drones, 10 * 28, 28), place(218, 150, 32, 28), 150)
    put(sprite(drones, 12 * 28, 28), place(228, 16, 32, 10), 16)
    return screen


def check(tileset, rows, images):
    """The hard limits; raises on a breach and returns a summary."""
    used = set()
    for tile in tileset.tiles:
        used |= set(np.unique(tile).tolist())
    palette = tileset.palette()
    assert len(set(palette)) == 16 and used <= set(range(16))
    assert len(tileset.tiles) <= 256, len(tileset.tiles)
    checked = 0
    for key, number in tileset.index.items():
        tile = tileset.tiles[number]
        if isinstance(key[0], str):
            if key[0] in ("floor", "used"):
                assert set(np.unique(tile)) <= {FLOOR_BASE, FLOOR_DIM}, key
                assert (tile != FLOOR_BASE).mean() < 0.5, key
            if key[0] in ("rock", "decor"):
                assert not np.isin(tile, (FLOOR_BASE, FLOOR_DIM)).any(), key
            continue
        shape = key[0]
        solid = SOLID[shape]
        dist = rim_distance(shape)[0]
        assert np.array_equal(solid, dist >= 0), ("shape", shape)
        assert (tile[~solid] == FLOOR_BASE).all(), ("free space painted", key)
        assert not np.isin(tile[solid], (FLOOR_BASE, FLOOR_DIM)).any(), ("rock looks free", key)
        assert np.isin(tile[solid & (dist < 1.4)], (G4, G5)).all(), ("edge not bright", key)
        checked += 1
    for shape in np.unique(rows):
        assert shape < CELL or shape in (CELL, ROCK, ROCK + 1, ROCK + 2) or shape in COMMON, shape
    for img in images:
        assert len(img.getcolors(1 << 16)) <= 16
    return (f"{tileset.style.key}: {len(tileset.tiles)} tiles ({len({t.tobytes() for t in tileset.tiles})}"
            f" distinct), {len(used)} of 16 colours used, {tileset.lat.count} positions,"
            f" {checked} edge tiles match tunnelTileIsSolid()")


def sheet_image(tileset):
    n = len(tileset.tiles)
    img = np.zeros(((n + 15) // 16 * 16, 256), np.uint8)
    for i, tile in enumerate(tileset.tiles):
        img[i // 16 * 16:i // 16 * 16 + 16, i % 16 * 16:i % 16 * 16 + 16] = tile
    return indexed(img, tileset.palette())


def labelled(images, labels, scale):
    w, h = images[0].width * scale, images[0].height * scale
    out = Image.new("RGB", (len(images) * w + (len(images) - 1) * 16, h + 40), (0, 0, 0))
    draw = ImageDraw.Draw(out)
    font = ImageFont.load_default(28)
    for i, (img, label) in enumerate(zip(images, labels)):
        x = i * (w + 16)
        out.paste(img.resize((w, h), Image.NEAREST), (x, 40))
        draw.text((x + 8, 4), label, fill=(220, 235, 255), font=font)
    return out


def main():
    global DUMP, SOLID
    DUMP = build_dumper()
    text = subprocess.check_output([str(DUMP), "solid"], text=True).split()
    SOLID = [np.array([int(ch) for ch in line], bool).reshape(16, 16) for line in text]
    seed, first = find_window()
    print("screen: seed", seed, "row", first)
    rows = tunnel(seed, 900)
    screens, frames = [], [[], []]
    for style in (Crystal(), Conduit(), Stone()):
        name = style.key.lower()
        tileset = TileSet(style)
        sheet_image(tileset).save(OUT / f"{name}_tiles.png")
        screen = mockup(tileset, rows, first)
        screen.save(OUT / f"{name}.png")
        screen.resize((960, 768), Image.NEAREST).save(OUT / f"{name}_3x.png")
        strip = indexed(tileset.render(rows, first - 17, 48), tileset.palette())
        strip.save(OUT / f"{name}_strip.png")
        print(check(tileset, rows, [strip]))
        screens.append(screen)
        for bright, store in enumerate(frames):
            part = indexed(tileset.render(rows, first, 15), tileset.palette(bright))
            store.append(part.convert("RGB"))
        lines = [f"{i:2d} #{c[0]:02X}{c[1]:02X}{c[2]:02X}" for i, c in enumerate(tileset.palette())]
        print("  palette", " | ".join(lines))
        print("  glow keys", ["0x%06X" % k for k in style.glow], "bright",
              ["0x%06X" % k for k in style.glow_bright])
    titles = [s.title for s in (Crystal, Conduit, Stone)]
    labelled(screens, titles, 2).save(OUT / "sheet.png")
    pulse = [labelled(f, titles, 1) for f in frames]
    mid = Image.blend(pulse[0], pulse[1], 0.5)
    pulse[0].save(OUT / "motion.png", save_all=True, loop=0, duration=320,
                  append_images=[mid, pulse[1], mid])


if __name__ == "__main__":
    main()
