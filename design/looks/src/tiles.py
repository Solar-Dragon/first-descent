"""
The two further looks of the tunnel (issue #31), the abandoned mines and the
Voidborn hive: every tile of a set, in the layout of res/tiles.png (src/gate.h),
and their colours. tools/gen_art.py writes them to res/. Original procedural
graphics of our own; needs Pillow and numpy.

The palette keeps the meaning of the indices of the crystal cave: 0 floor, 1 dim
floor, 2 a light accent, 3-7 the pulsing ramp, 8-12 the material from light to
darkest, 13-15 the yellows of the cells. The gate, turrets and cells are
therefore drawn by the game's unchanged code in the colours of a look. The
colours 3-7 of the game come from src/veridie.c, which repeats glow_dim and
glow_bright; flash and tint are there only.
"""
import pathlib
import sys

sys.dont_write_bytecode = True
sys.path.append(str(pathlib.Path(__file__).resolve().parents[2] / "tunnel" / "src"))

import numpy as np

import gen
from gen import (AMBER, CORNER, EDGE, FLOOR_BASE, FLOOR_DIM, G1, G2, G3, G4, G5, LIGHT,
                 R0, R1, R2, R3, R4, SHADES, SPARK, WHITE, YELLOW, rim_distance)

LAT = gen.Lattice(10, 4, 2)  # the one of the game's picture phases
Y, X = np.mgrid[0:16, 0:16]

# Open side masks of src/tunnel.h: the six common shapes and four corners, in the
# order of the game's pictures, then the nine rare ones and the four slants
COMMON = [EDGE + 2, EDGE + 8, CORNER, CORNER + 1, CORNER + 2, CORNER + 3]
RARE = [EDGE + m for m in (1, 4, 5, 7, 10, 11, 13, 14, 15)]
SLANTS = [EDGE + m for m in (3, 6, 12, 9)]


class Cells:
    """Broken masses: the cells around random points, periodic on the lattice."""

    def __init__(self, seed, spacing, bend=2.0):
        rng = np.random.default_rng(seed)
        self.points, self.origin = LAT.replicas(LAT.scatter(rng, spacing), 64)
        self.values = rng.random((self.origin.max() + 1, 3))
        self.bend, self.seed = bend, seed

    def at(self, x, y):
        """Cell number, distance to its border, offset from its point."""
        wx = x + self.bend * LAT.noise(self.seed + 1, 13, x, y)
        wy = y + self.bend * LAT.noise(self.seed + 2, 13, x, y)
        d = np.hypot(wx[..., None] - self.points[:, 0], wy[..., None] - self.points[:, 1])
        first = np.argmin(d, axis=-1)
        two = np.partition(d, 1, axis=-1)
        return (self.origin[first], two[..., 1] - two[..., 0],
                wx - self.points[first, 0], wy - self.points[first, 1])


def outline(mask):
    ring = mask.copy()
    for shift in ((0, 1), (1, 0), (0, -1), (-1, 0)):
        ring |= np.roll(mask, shift, (0, 1))
    return ring & ~mask


def straight(shape):
    """(outward x) of a vertical wall, 0 for any other shape."""
    return {EDGE + 2: -1, EDGE + 8: 1}.get(shape, 0)


class Look:
    """What the four looks share: the floor, the edge's bright line."""

    def floor(self, variant):
        tile = np.full((16, 16), FLOOR_BASE)
        rng = np.random.default_rng(self.seed + variant)
        for _ in range((0, 1, 2, 1)[variant]):
            x, y = rng.integers(2, 12, 2)
            tile[y, x] = tile[y, x + 1] = tile[y + 1, x + 1] = FLOOR_DIM
        return tile

    def finish(self, tile, dist):
        """The bright edge, the same width in every look, and the free floor."""
        tile = np.where(dist < 3.0, G3, tile)
        tile = np.where(dist < 2.0, G5, tile)
        return np.where(dist < 0, FLOOR_BASE, tile)


def branches(roots, seed):
    """
    Vessels from every root, forking once and thinning out, repeated on the
    lattice: segments from a to b with their radius at both ends.
    """
    rng = np.random.default_rng(seed)
    segments = []

    def grow(start, angle, length, radius, forks):
        bend = angle + rng.uniform(-0.6, 0.6)
        middle = start + length * np.array([np.cos(angle), np.sin(angle)])
        end = middle + length * np.array([np.cos(bend), np.sin(bend)])
        segments.append((start, middle, radius, radius * 0.8))
        segments.append((middle, end, radius * 0.8, radius * 0.45))
        if forks:
            side = angle + rng.choice((-1, 1)) * rng.uniform(0.7, 1.2)
            grow(middle, side, length * 0.75, radius * 0.7, forks - 1)

    for root in roots:
        first = rng.uniform(0, 2 * np.pi)
        for i in range(2):
            grow(root, first + i * np.pi + rng.uniform(-0.5, 0.5), 9.0, 2.6, 1)
    a, b, ra, rb = (np.array(v) for v in zip(*segments))
    shifts = [LAT.basis @ np.array([i, j]) for i in range(-6, 7) for j in range(-6, 7)]
    a = np.concatenate([a + s for s in shifts])
    b = np.concatenate([b + s for s in shifts])
    ra, rb = np.tile(ra, len(shifts)), np.tile(rb, len(shifts))
    close = (np.abs((a + b)[:, 0] / 2 - 100) < 220) & (np.abs((a + b)[:, 1] / 2 - 100) < 220)
    return a[close], b[close], ra[close], rb[close]


class Shaft(Look):
    """Mines A: blasted rock held by steel frames, a cable and caged lamps."""
    key, name, seed = "mines_a", "MINES A  braced shaft", 100
    # 2 is the bronze of the frames; the pulse's dimmest key (3) is the warm
    # light round the lamps
    colors = [0x0A0809, 0x17120F, 0xB48A58,
              0x4A4438, 0x77705E, 0xA49C86, 0xCEC8B2, 0xF6F2E0,
              0x7A6C62, 0x52453F, 0x382F2D, 0x241E20, 0x120E11,
              0xEE9911, 0xFFDD33, 0xFFFFCC]
    glow_dim = (0x643410, 0xA49C86, 0xF6F2E0)
    glow_bright = (0x7C4414, 0xC8C0A8, 0xFFFFF4)

    def __init__(self):
        self.stone = Cells(110, 12, 3.0)

    def base(self, phase):
        x, y = LAT.pixels(phase)
        cell, gap, dx, dy = self.stone.at(x, y)
        v = self.stone.values[cell]
        # Every block is a tilted flat face, lit from the upper left
        value = ((v[..., 0] - .5) * 1.5 + (v[..., 1] - .5) * .6 - (dx * .045 + dy * .065)
                 + 0.5 * LAT.noise(111, 60, x, y) + 0.16 * LAT.noise(112, 5, x, y))
        level = np.searchsorted([-0.38, 0.12, 0.62, 1.05], value)
        level = np.where(gap < 1.3, 0, level)
        return SHADES[level], level

    def rock(self, phase):
        return self.base(phase)[0]

    # Phases of a straight wall which carry a frame: unevenly apart, here and
    # there two close together
    FRAMES = (4, 7, 10, 11, 13, 15, 16, 18)

    def lamp(self, tile, cx, cy, lit, keep=True):
        if lit:
            # Its light on what is around, thinning out
            r = np.hypot(X - cx, Y - cy)
            glow = (r < 5.5) & (tile != R0) | (r < 8.5) & ((X + Y) % 2 == 0)
            tile = np.where(glow & keep, G1, tile)
        box = (abs(X - cx) <= 3) & (abs(Y - cy) <= 4) & (abs(X - cx) + abs(Y - cy) <= 6)
        tile = np.where(outline(box), R0, tile)
        tile = np.where(box, R2, tile)
        glass = (abs(X - cx) <= 2) & (abs(Y - cy) <= 2) & (abs(X - cx) + abs(Y - cy) <= 3)
        tile = np.where(glass, AMBER if lit else R1, tile)
        if lit:
            tile = np.where((abs(X - cx) <= 1) & (abs(Y - cy) <= 1), YELLOW, tile)
            tile[cy, cx] = WHITE
        tile = np.where((X == cx) & glass & (Y != cy), R0, tile)
        return np.where(box & (Y == cy - 4), R4, tile)

    def decor(self, phase):
        """A lamp, lit or dead, or the plate of a rock bolt."""
        tile = self.rock(phase)
        if phase % 3 != 1:
            return self.lamp(tile, 8, 8, phase % 4 != 1)
        plate = (abs(X - 7) <= 3) & (abs(Y - 8) <= 3)
        tile = np.where(outline(plate), R0, tile)
        tile = np.where(plate, R2, tile)
        tile = np.where(plate & ((X == 4) | (Y == 5)), R3, tile)
        tile = np.where((abs(X - 7) <= 1) & (abs(Y - 8) <= 1), R4, tile)
        tile[9, 8] = R0
        return tile

    def edge(self, shape, phase):
        tile, level = self.base(phase)
        x, y = LAT.pixels(phase)
        dist = rim_distance(shape)[0]
        wide = 5.5 + 1.5 * LAT.noise(113, 14, x, y)
        tile = np.where(dist < wide + 2, SHADES[np.clip(level + 1, 0, 4)], tile)
        # Conveyor cable along the wall, then the steel lip under the edge
        cable = (dist >= 9.0) & (dist < 12.0)
        tile = np.where((dist >= 8.0) & (dist < 13.0), R0, tile)
        tile = np.where(cable, np.where(dist < 10.0, R3, R2), tile)
        tile = np.where((dist >= 3.0) & (dist < 6.0), np.where(dist < 4.0, R0, R2), tile)
        tile = np.where((dist >= 4.0) & (dist < 5.0), R3, tile)
        side = straight(shape)
        if side:
            tile = np.where((dist >= 4.0) & (dist < 5.0) & (Y % 8 == 3), R4, tile)
            # Steel frames which hold the shaft, with lamps on some of them
            if phase in self.FRAMES:
                rock = dist >= 3.0
                tile = np.where(rock & (Y >= 3) & (Y <= 12), R0, tile)
                beam = rock & (Y >= 4) & (Y <= 11)
                tile = np.where(beam, SPARK, tile)
                tile = np.where(beam & (Y == 4), G4, tile)
                tile = np.where(beam & (Y >= 7) & (Y <= 8), R2, tile)
                tile = np.where(beam & (Y == 11), R3, tile)
                foot = rock & (dist < 7.0) & (Y >= 2) & (Y <= 13)
                tile = np.where((dist >= 7.0) & (dist < 8.0) & (Y >= 2) & (Y <= 13), R0, tile)
                tile = np.where(foot, SPARK, tile)
                tile = np.where(foot & (Y == 2), G4, tile)
                tile = np.where(foot & (Y == 13), R3, tile)
                for by in (4, 10):
                    bolt = (dist >= 4.0) & (dist < 6.0) & (Y >= by) & (Y <= by + 1)
                    tile = np.where(bolt, np.where(Y == by, G4, R0), tile)
                if phase in (4, 10, 13, 16, 18, 11):
                    tile = self.lamp(tile, 8 - side * 2, 8, phase not in (11, 18), dist >= 3.0)
            elif phase % 10 == 2:
                tile = self.lamp(tile, 8 - side * 3, 8, True, dist >= 3.0)
        return self.finish(tile, dist)

    def pipe_color(self):
        return None


class Flesh(Look):
    """Hive A: swollen violet tissue, green veins which pulse, egg sacs."""
    key, name, seed = "hive_a", "HIVE A  veins and sacs", 300
    # A yellow green: apart from the blue green of the Collector Drones and
    # from the yellow of the cells
    colors = [0x0C0316, 0x180A26, 0xE4FF9C,
              0x304808, 0x5C8C0C, 0x8CCC14, 0xC4EC48, 0xF4FFC4,
              0x8A4A96, 0x62306E, 0x441F52, 0x2D133A, 0x180822,
              0xEE9911, 0xFFDD33, 0xFFFFCC]
    glow_dim = (0x304808, 0x8CCC14, 0xF4FFC4)
    glow_bright = (0x446410, 0xACEC28, 0xFCFFE8)

    def __init__(self):
        self.lumps = Cells(310, 15, 3.5)
        self.vessels = branches(LAT.scatter(np.random.default_rng(341), 42), 342)

    def base(self, phase):
        x, y = LAT.pixels(phase)

        def height(x, y):
            cell, gap, _, _ = self.lumps.at(x, y)
            return np.clip(gap / 10.0, 0, 1) ** 0.5 * 5 + 0.7 * LAT.noise(311, 7, x, y), gap, cell
        h, gap, cell = height(x, y)
        hx = (height(x + .7, y)[0] - height(x - .7, y)[0]) / 1.4
        hy = (height(x, y + .7)[0] - height(x, y - .7)[0]) / 1.4
        n = np.dstack([-hx, -hy, np.ones_like(hx)])
        n /= np.linalg.norm(n, axis=-1)[..., None]
        value = (n @ LIGHT + 0.25 * LAT.noise(312, 50, x, y)
                 + (self.lumps.values[cell][..., 0] - .5) * .3)
        level = np.searchsorted([0.12, 0.45, 0.75, 0.98], value)
        level = np.where(gap < 1.4, 0, level)
        return SHADES[level], level

    def veins(self, tile, phase, keep):
        """Thick vessels which fork and thin out, not lines of one width."""
        x, y = LAT.pixels(phase)
        a, b, ra, rb = self.vessels
        mid = np.array([x.mean(), y.mean()])
        near = np.linalg.norm((a + b) / 2 - mid, axis=1) < 36
        a, b, ra, rb = a[near], b[near], ra[near], rb[near]
        p = np.dstack([x, y])[:, :, None, :] - a
        d = b - a
        t = np.clip((p * d).sum(-1) / (d * d).sum(-1), 0, 1)
        radius = ra + (rb - ra) * t
        away = np.linalg.norm(p - d * t[..., None], axis=-1) - radius
        nearest = np.argmin(away, axis=-1)[..., None]
        away = np.take_along_axis(away, nearest, -1)[..., 0]
        radius = np.take_along_axis(radius, nearest, -1)[..., 0]
        tile = np.where((away < 1.0) & keep, R0, tile)
        tile = np.where((away < 0.1) & keep, G1, tile)
        return np.where((away < -1.0) & (radius > 1.5) & keep, G2, tile)

    def rock(self, phase):
        tile = self.veins(self.base(phase)[0], phase, np.ones((16, 16), bool))
        if phase in (5, 11, 14):
            tile = self.sac(tile, 8, 8, 3.2, 4.0)
        elif phase in (8, 19):
            for cx, cy, r in ((6, 6, 2.6), (11, 10, 2.2)):
                tile = self.sac(tile, cx, cy, r, r)
        return tile

    def sac(self, tile, cx, cy, rx, ry):
        d = np.hypot((X - cx) / rx, (Y - cy) / ry)
        tile = np.where(d < 1.35, R0, tile)
        tile = np.where((d < 1.35) & (d >= 1.05) & (X + Y < cx + cy), R4, tile)
        tile = np.where(d < 1.0, G1, tile)
        tile = np.where(d < 0.75, G2, tile)
        tile = np.where(np.hypot((X - cx + 1) / rx, (Y - cy + 1) / ry) < 0.4, G4, tile)
        tile[int(cy - ry / 2), int(cx - rx / 3)] = SPARK
        return tile

    def decor(self, phase):
        tile = self.veins(self.base(phase)[0], phase, np.ones((16, 16), bool))
        rng = np.random.default_rng(330 + phase)
        if phase % 2:
            return self.sac(tile, 8, 8, 4.5, 5.5)
        for cx, cy, r in ((5, 5, 3.0), (11, 8, 2.8), (6, 12, 2.2)):
            tile = self.sac(tile, cx + int(rng.integers(-1, 2)), cy, r, r)
        return tile

    def edge(self, shape, phase):
        x, y = LAT.pixels(phase)
        tile, level = self.base(phase)
        dist = rim_distance(shape)[0]
        wide = 6.5 + 2.0 * LAT.noise(313, 12, x, y)
        tile = self.veins(tile, phase, dist > wide + 2)
        # A swollen lip with knuckles, a dark fold behind it
        side = straight(shape)
        along = Y if side else X
        knob = 1.6 * np.cos(2 * np.pi * (along + 2) / 8)
        tile = np.where(dist < wide + knob + 2, R0, tile)
        lip = dist < wide + knob
        tile = np.where(lip, np.where(level >= 2, R4, R3), tile)
        tile = np.where(lip & (dist >= wide + knob - 1.5), R2, tile)
        tile = np.where((dist >= 3.0) & (dist < 4.0), R0, tile)
        tile = np.where((dist >= 4.0) & lip & (along % 8 == 2), R1, tile)
        tile = self.finish(tile, dist)
        # Buds of the green light along the lip
        return np.where((dist >= 3.0) & (dist < 5.0) & (along % 8 >= 1) & (along % 8 <= 3)
                        & (phase % 3 == 0), G2, tile)


# ------------------------------------------------------------ pipes / tendrils
def pipes(art, look, tiles):
    """
    The 13 tiles of the pipes. The mines keep the game's own conduits (recoloured
    by the palette); the hive gets tendrils along the same runs, over the same
    phases of the rock, as world.c lays them. art is tools/art.py.
    """
    if look.key.startswith("mines"):
        return art.pipe_tiles(tiles)
    rows = []
    for places, runs, width in art.PIPES:
        w = (max(x for x, _, _ in places) + 1) * 16
        h = (max(y for _, y, _ in places) + 1) * 16
        root = {}
        total = sum(len(art.line(a, b)) for p in runs for a, b in zip(p, p[1:]))
        for points in runs:
            done = 0
            for a, b in zip(points, points[1:]):
                flat = a[1] == b[1]
                for x, y in art.line(a, b):
                    swell = width / 2 + 0.9 * np.sin(done * 0.42)
                    bend = round(1.6 * np.sin(done * 0.23))
                    taper = min(1.0, 0.35 + min(done, total - done) / 9)
                    half = max(1, round(swell * taper))
                    for i in range(-half, half + 1):
                        pos = (x, y + bend + i) if flat else (x + bend + i, y)
                        if 0 <= pos[0] < w and 0 <= pos[1] < h:
                            root[pos] = R4 if i == -half + 1 else R3 if i < half - 1 else R2
                    if done % 14 == 7:
                        root[(x, y + bend) if flat else (x + bend, y)] = (
                            SPARK if look.key == "hive_b" else G3)
                    done += 1
        ring = {(x + dx, y + dy) for x, y in root
                for dx in (-1, 0, 1) for dy in (-1, 0, 1)} - set(root)
        for x, y in ring:
            if 0 <= x < w and 0 <= y < h:
                root[x, y] = R0
        for tx, ty, phase in places:
            under = tiles[(art.ROCK + phase) * 16:(art.ROCK + phase + 1) * 16]
            rows += [[root.get((tx * 16 + x, ty * 16 + y), under[y][x]) for x in range(16)]
                     for y in range(16)]
    return rows


# ------------------------------------------------------------------- tile sets
def tile_set(art, look):
    """
    All the tiles as rows of indices, in the order of the game; art is
    tools/art.py, whose code draws the gate, turrets and cells over them.
    """
    n = LAT.count
    tiles = [look.floor(i) for i in range(4)]
    tiles.append(gen.cell_shape(look.floor(0), "A"))  # the cell of the cave
    tiles.append(look.floor(0))
    tiles += [look.rock(p) for p in range(n)]
    tiles += [look.decor(p) for p in range(n)]
    for shape in COMMON:
        tiles += [look.edge(shape, p) for p in range(n)]
    tiles += [look.edge(shape, 0) for shape in RARE]
    for shape in SLANTS:
        tiles += [look.edge(shape, p) for p in range(n)]
    assert len(tiles) == art.PICTURES
    rows = [[int(c) for c in row] for tile in tiles for row in tile]
    rows += art.gate_tiles()
    rows += art.turret_tiles(rows)
    rows += art.cell_tiles(rows[art.CELL * 16:art.CELL * 16 + 16])
    rows += pipes(art, look, rows)
    return rows


def ramp(keys):
    return [keys[0], gen.mix(keys[0], keys[1]), keys[1], gen.mix(keys[1], keys[2]), keys[2]]


def palette(look, pulse=0.5):
    """The 16 colours as RGB, the edge at a point of its pulse."""
    colors = list(look.colors)
    a, b = ramp(look.glow_dim), ramp(look.glow_bright)
    for i in range(5):
        colors[G1 + i] = sum(
            round(x + (z - x) * pulse) << s
            for x, z, s in zip(gen.rgb(a[i]), gen.rgb(b[i]), (16, 8, 0)))
    return [gen.rgb(c) for c in colors]
