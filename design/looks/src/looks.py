#!/usr/bin/env python3
"""
Proposals for the two new looks of the tunnel (issue #31): the abandoned mines
and the Voidborn hive, two variants each (the chosen A ones are in tiles.py and
go into the game), as complete tile sets in the layout of res/tiles.png
(src/gate.h), with screens composed of those tiles and the sprites
of the game on one piece of a map of the game's own generator. Original
procedural graphics of our own; needs Pillow, numpy, scipy and gcc.

    python3 looks.py [build-dir]

The palette keeps the meaning of the indices of the crystal cave: 0 floor, 1 dim
floor, 2 a light accent, 3-7 the pulsing ramp, 8-12 the material from light to
darkest, 13-15 the yellows of the cells. The gate, turrets, cells are therefore
drawn by the game's unchanged code (tools/gen_art.py) in the colours of a look.
"""
import pathlib
import subprocess
import sys
import tempfile

sys.dont_write_bytecode = True
SRC = pathlib.Path(__file__).resolve().parent
OUT = SRC.parent
ROOT = OUT.parent.parent
BUILD = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else tempfile.mkdtemp())
sys.path[:0] = [str(ROOT / "tools"), str(ROOT / "design" / "tunnel" / "src"), str(SRC)]
sys.argv = [sys.argv[0], str(BUILD)]

import numpy as np
from PIL import Image, ImageDraw, ImageFont

import gen
import gen_art
from gen import (AMBER, CORNER, EDGE, FLOOR_BASE, FLOOR_DIM, G1, G2, G3, G4, G5, LIGHT,
                 R0, R1, R2, R3, R4, SHADES, SPARK, WHITE, YELLOW, rim_distance)
from tiles import (LAT, X, Y, Cells, Flesh, Look, Shaft, outline, palette, straight,
                   tile_set)

# ------------------------------------------------------------------- the mines
class Gallery(Look):
    """Mines B: a plated gallery of the old colony, ribbed metal and hazard marks."""
    key, name, seed = "mines_b", "MINES B  plated gallery", 200
    colors = [0x07090B, 0x101619, 0xC8E0DC,
              0x35505A, 0x587C86, 0x80A8AE, 0xB6D8D8, 0xEEFFFA,
              0x66767A, 0x43545A, 0x2D3A40, 0x1D262C, 0x0D1216,
              0xEE9911, 0xFFDD33, 0xFFFFCC]
    glow_dim = (0x35505A, 0x80A8AE, 0xEEFFFA)
    glow_bright = (0x4C6E78, 0xA4CCD0, 0xFFFFFF)
    flash, tint = (0x9CB8B8, 0x384C50), (0x102428, 0x0B181C)
    # Courses of 16 px; within 160 px, as (left, width, kind)
    PLATES = (((0, 38, "plain"), (38, 22, "vent"), (60, 44, "rib"), (104, 18, "rock"),
               (122, 38, "plain")),
              ((0, 20, "rib"), (20, 42, "plain"), (62, 20, "rock"), (82, 46, "plain"),
               (128, 32, "vent")))

    def __init__(self):
        self.stone = Cells(210, 9, 2.0)

    def base(self, phase):
        x, y = LAT.pixels(phase)
        x, y = np.floor(x).astype(int), np.floor(y).astype(int)
        tile = np.full((16, 16), R2)
        level = np.full((16, 16), 2)
        for j in range(16):
            for i in range(16):
                course, v = divmod(int(y[j, i]), 16)
                # The lattice moves 64 px every 32 px down
                u = (int(x[j, i]) - 64 * (course // 2)) % 160
                for left, width, kind in self.PLATES[course % 2]:
                    if left <= u < left + width:
                        break
                p, w = u - left, width
                c = R2
                if p == 0 or v == 0:
                    c = R0
                elif v == 1 or p == 1:
                    c = R3
                elif v == 15 or p == w - 1:
                    c = R1
                if kind == "plain" and p in (3, 4, w - 4, w - 3) and v in (3, 4, 12, 13):
                    c = R4 if p in (3, w - 4) and v in (3, 12) else R0
                if kind == "vent" and 4 <= p < w - 3 and 4 <= v < 13:
                    c = (R0, R3, R1)[(v - 4) % 3]
                if kind == "rib" and 2 <= p < w - 1 and 2 <= v < 15:
                    c = (R0, R1, R3, R4, R3, R2)[p % 6]
                    if v in (2, 14):
                        c = R1
                if kind == "rock" and 1 < v < 15 and 1 < p < w - 1:
                    c = -1
                tile[j, i] = c
        cell, gap, dx, dy = self.stone.at(x + 0.5, y + 0.5)
        value = (self.stone.values[cell][..., 0] - .5) - (dx + dy) * .07
        stones = SHADES[np.where(gap < 1.1, 0, np.searchsorted([-0.25, 0.25, 0.7], value))]
        tile = np.where(tile < 0, stones, tile)
        # Rust and wear
        grain = LAT.noise(213, 4, x + 0.5, y + 0.5) + LAT.noise(214, 21, x + 0.5, y + 0.5)
        tile = np.where((grain > 0.75) & (tile == R2), R1, tile)
        tile = np.where((grain < -0.9) & (tile == R2), R3, tile)
        return tile

    rock = base

    def decor(self, phase):
        tile = self.rock(phase)
        if phase % 2 == 0:
            # A hazard panel, scuffed
            box = (X >= 2) & (X <= 13) & (Y >= 4) & (Y <= 11)
            tile = np.where(outline(box), R0, tile)
            stripes = np.where((X + Y) % 6 < 3, AMBER, R0)
            tile = np.where(box, stripes, tile)
            return np.where(box & (LAT.noise(215, 5, *LAT.pixels(phase)) > 0.35), R2, tile)
        lit = phase % 4 == 1
        r = np.hypot(X - 7.5, Y - 7.5)
        tile = np.where(r < 5.5, R0, tile)
        tile = np.where(r < 4.5, R3, tile)
        tile = np.where((r < 4.5) & (X + Y < 13), R4, tile)
        tile = np.where(r < 3, AMBER if lit else R0, tile)
        if lit:
            tile = np.where(r < 1.8, YELLOW, tile)
            tile[6, 6] = WHITE
        return tile

    def edge(self, shape, phase):
        tile = self.rock(phase)
        dist, nx, ny = rim_distance(shape)
        facing = (nx * LIGHT[0] + ny * LIGHT[1]) > 0
        along = np.where(np.abs(ny) < 0.3, Y, np.where(np.abs(nx) < 0.3, X, (X + Y) // 1))
        # Lining: gap, rail, and a channel with hazard chevrons on some walls
        tile = np.where(dist < 11.0, R0, tile)
        tile = np.where(dist < 10.0, np.where(facing, R2, R1), tile)
        tile = np.where((dist < 10.0) & (dist >= 9.0), R3, tile)
        if straight(shape) and phase >= 14:
            hazard = (dist >= 4.0) & (dist < 8.0)
            tile = np.where(hazard, np.where((Y + straight(shape) * X) % 8 < 4, AMBER, R0), tile)
        else:
            tile = np.where((dist >= 4.0) & (dist < 8.0) & (np.mod(along, 8) < 2), R0, tile)
            tile = np.where((dist >= 4.0) & (dist < 5.0) & (np.mod(along, 8) >= 2), R4, tile)
        tile = np.where((dist >= 3.0) & (dist < 4.0), R0, tile)
        if straight(shape) and phase % 10 == 3:
            tile = np.where((dist >= 2.0) & (dist < 12.0) & (Y >= 5) & (Y <= 10), R3, tile)
            tile = np.where((dist >= 2.0) & (dist < 12.0) & (Y == 5), SPARK, tile)
            tile = np.where((dist >= 2.0) & (dist < 12.0) & (Y == 10), R0, tile)
        return self.finish(tile, dist)


# -------------------------------------------------------------------- the hive
class Comb(Look):
    """Hive B: a comb of chitin with glowing eggs, ribs and a membrane edge."""
    key, name, seed = "hive_b", "HIVE B  chitin comb", 400
    colors = [0x0A0414, 0x170A22, 0x8CF060,
              0x4A1C50, 0x84346C, 0xC45C94, 0xF0A8CC, 0xFFEAF6,
              0x7C5A94, 0x56386E, 0x3A2250, 0x261538, 0x140A22,
              0xEE9911, 0xFFDD33, 0xFFFFCC]
    glow_dim = (0x4A1C50, 0xC45C94, 0xFFEAF6)
    glow_bright = (0x682A6C, 0xE480B0, 0xFFFFFF)
    flash, tint = (0xC8A0C8, 0x502850), (0x281034, 0x1A0A24)
    # Cells of 20x16 px, shifted by 12 px from row to row: periodic on the lattice
    G = np.array([[20, 12], [0, 16]], float)

    def cells(self, x, y):
        points, ids = [], []
        for j in range(-3, 9):
            for i in range(-8, 16):
                points.append(self.G @ (i, j))
                # One of the period: g2 twice is the lattice's (64,32) less 2 g1
                ids.append(j % 2 * 8 + (i - 2 * (j // 2)) % 8)
        points, ids = np.array(points), np.array(ids)
        d = np.hypot(x[..., None] - points[:, 0], (y[..., None] - points[:, 1]) * 1.15)
        first = np.argmin(d, axis=-1)
        two = np.partition(d, 1, axis=-1)
        return (ids[first], two[..., 1] - two[..., 0],
                x - points[first, 0], y - points[first, 1])

    def base(self, phase):
        x, y = LAT.pixels(phase)
        x = x + 1.2 * LAT.noise(411, 11, x, y)
        y = y + 1.2 * LAT.noise(412, 11, x, y)
        ident, gap, dx, dy = self.cells(x, y)
        r = np.hypot(dx, dy * 1.15)
        slope = -(dx * 0.6 + dy * 0.8)
        # Raised walls round a hollow, lit from the upper left
        wall = gap < 4.6
        level = np.where(wall, np.where(slope > 2, 3, np.where(slope > -3, 2, 1)),
                         np.where(slope > 2.5, 0, np.where(slope > -2.5, 1, 2)))
        level = np.where(wall & (gap < 1.2), 4 - (slope < 0) * 2, level)
        tile = SHADES[level]
        egg = (ident % 5 == 2) & (r < 5.4)
        tile = np.where(egg, R0, tile)
        tile = np.where(egg & (r < 4.4), np.where(slope > -3.8, SPARK, R3), tile)
        tile = np.where(egg & (np.hypot(dx + 1.5, dy + 1.5) < 1.2), WHITE, tile)
        closed = (ident % 5 == 4) & ~wall
        tile = np.where(closed, SHADES[np.where(slope > 1, 3, np.where(slope > -3, 2, 1))], tile)
        return tile

    rock = base

    def decor(self, phase):
        """A cluster of young eggs on the comb."""
        tile = self.rock(phase)
        rng = np.random.default_rng(430 + phase)
        for cx, cy, r in ((6, 6, 3), (11, 9, 2.4), (6, 11, 1.8)):
            cx += int(rng.integers(-1, 2))
            d = np.hypot(X - cx, Y - cy)
            tile = np.where(d < r + 1.2, R0, tile)
            tile = np.where(d < r, np.where(X + Y < cx + cy + r, SPARK, R3), tile)
            tile[cy - 1, cx - 1] = WHITE
        return tile

    def edge(self, shape, phase):
        tile = self.rock(phase)
        dist, nx, ny = rim_distance(shape)
        side = straight(shape)
        along = Y if side else X
        # Membrane under the edge, then ribs which reach into the comb
        rib = np.abs((along % 8) - 3.5)
        tile = np.where(dist < 7.0, R0, tile)
        reach = 12.5 - rib * 2.2
        tile = np.where(dist < reach, np.where(rib < 1, R4, np.where(rib < 2.5, R3, R2)), tile)
        tile = np.where((dist < 6.0) & (dist >= 3.0), np.where(rib < 2.0, R3, G1), tile)
        tile = np.where((dist >= 3.0) & (dist < 4.0), np.where(rib < 2.0, R4, G2), tile)
        tile = self.finish(tile, dist)
        if phase % 4 == 1 and (side or shape >= CORNER):
            cx = 8 - side * 1
            d = np.hypot(X - cx, Y - 11.5)
            body = (d < 3.2) & (dist >= 4.0)
            tile = np.where((d < 4.2) & (dist >= 3.0), R0, tile)
            tile = np.where(body, SPARK, tile)
            tile = np.where(body & (X + Y > cx + 14), R3, tile)
        return tile


class Today:
    """The crystal cave as it is, read from res/."""
    key, name = "today", "TODAY  crystal cave"
    glow_dim = (0x1B4696, 0x3E9BE4, 0xDDF8FF)
    glow_bright = (0x2E6CC0, 0x6CC6FF, 0xF4FFFF)

    def __init__(self):
        cols = gen.read_gpl(ROOT / "res" / "tiles.gpl")
        self.colors = [r << 16 | g << 8 | b for r, g, b in cols]
        look = {c: i for i, c in enumerate(cols)}
        img = Image.open(ROOT / "res" / "tiles.png").convert("RGB")
        self.tiles = np.array([look[p] for p in img.get_flattened_data()],
                              np.uint8).reshape(-1, 16, 16)


# ---------------------------------------------------------------- the map piece
def dump(seed, rows):
    exe = BUILD / "looks_dump"
    if not exe.exists():
        subprocess.check_call(["gcc", "-O2", "-Wall", "-o", str(exe), str(SRC / "dump.c"),
                               str(ROOT / "src" / "tunnel.c")])
    out = subprocess.check_output([str(exe), str(seed), str(rows)], text=True).split("\n")
    data = np.array([line.split() for line in out if line], np.int64)
    return data[:, 0], data[:, 1:].astype(int)


def open_cols(mask):
    return [c for c in range(20) if not mask >> c & 1]


def find_window():
    """
    15 rows with a straight two-row stretch for a gate near the top, an island,
    slanted walls and a wall for a turret.
    """
    best = None
    for seed in range(1, 80):
        rock, pics = dump(seed, 700)
        for first in range(60, 680):
            top = first + 14
            gate = top - 2
            a = open_cols(rock[gate])
            if not (rock[gate] == rock[gate - 1] == rock[gate + 1] and 7 <= len(a) <= 11
                    and a == list(range(a[0], a[-1] + 1))):
                continue
            lower = pics[first:first + 11]
            slants = int((lower >= 175).sum())
            island = [r for r in range(first, first + 10)
                      if np.any(np.diff(open_cols(rock[r])) > 1)]
            sites = []
            for r in range(first + 5, first + 9):
                cols = open_cols(rock[r])
                for right in (0, 1):
                    col = cols[-1] if right else cols[0]
                    wall = col + 1 if right else col - 1
                    if all(rock[q] >> wall & 1 and not rock[q] >> col & 1
                           for q in range(r - 1, r + 3)):
                        sites.append((r, wall, right))
            if not sites or min(len(open_cols(rock[r])) for r in range(first, first + 5)) < 8:
                continue
            score = slants + 2 * min(len(island), 6) - abs(len(island) - 5)
            if best is None or score > best[0]:
                best = (score, seed, first, gate, sites[len(sites) // 2])
    return best[1:]


PIPE_PIECES = [[(x, y, p) for x, y, p in places] for places, _, _ in gen_art.PIPES]
GATE, TURRET, CELL_HIT, PIPE = 255, 291, 331, 336


def build_map():
    seed, first, gate, (trow, wall, right) = find_window()
    rock, pics = dump(seed, 700)
    rows = pics[first:first + 15].copy()  # flight order, row 14 on top
    # The gate, upper tiles one row further up
    cols = open_cols(rock[gate])
    w = len(cols)
    mids = (w - 4) // 2
    parts = [0] + [1] * mids + [2] + [3] * (w % 2) + [4] + [1] * mids + [5]
    for c, part in zip(cols, parts):
        rows[gate - first + 1][c] = GATE + 2 * part
        rows[gate - first][c] = GATE + 2 * part + 1
    # A turret about to fire: picture 2 of tTurretPicture
    pic = TURRET + (right * 5 + 2) * 4
    head = wall - 1 if right else wall + 1
    r = trow - first
    for dr, q in ((1, pic), (0, pic + 2)):
        rows[dr + r][wall] = q
        rows[dr + r][head] = q + 1
    # Pipes: where the rock has their phases, as world.c does (more of them here,
    # to show them)
    used, start = [], PIPE
    for piece in PIPE_PIECES:
        placed = False
        for y in range(15):
            for x in range(20):
                if placed:
                    break
                spots = []
                for tx, ty, phase in piece:
                    rr, cc = y - ty, x + tx
                    if not (0 <= rr < 15 and cc < 20):
                        break
                    if rows[rr][cc] not in (6 + phase, 26 + phase):
                        break
                    spots.append((rr, cc))
                if len(spots) == len(piece):
                    for i, (rr, cc) in enumerate(spots):
                        rows[rr][cc] = start + i
                    placed = True
        start += len(piece)

    def floor(c, sr):  # column and screen row of the play area
        return rows[14 - sr][c] < 4

    return seed, first, rows, floor


# ----------------------------------------------------------------- the sprites
def keyed(name, top, height):
    im = Image.open(ROOT / "res" / name).convert("RGB").crop((0, top, 32, top + height))
    data = np.array(im)
    alpha = ~((data[..., 0] == 255) & (data[..., 1] == 0) & (data[..., 2] == 255))
    return Image.fromarray(np.dstack([data, alpha * 255]).astype(np.uint8), "RGBA")


def drone(frame):
    return keyed("drones.png", frame * 28, 28)


MECH_COLORS = gen.read_gpl(ROOT / "res" / "module.gpl")
# Rows of src/shotgfx.c (level 2) and src/enemygfx.c
SHOT_ROWS = [(0x00, 0x18), (0x00, 0x3C), (0x42, 0x3C), (0x42, 0x3C), (0x42, 0x3C),
             (0x42, 0x3C), (0x42, 0x3C), (0x66, 0x18), (0x3C, 0x00), (0x18, 0x00)]
ENEMY_ROWS = [(0x0C00, 0), (0x1E00, 0), (0x3F00, 0x1E00), (0x7F80, 0x1E00),
              (0xFFC0, 0x1E00), (0xFFC0, 0x1E00), (0x7F80, 0x1E00), (0x3F00, 0x1E00),
              (0x1E00, 0), (0x0C00, 0)]


def bits(rows, width, colors):
    img = Image.new("RGBA", (width, len(rows)))
    for y, (p0, p1) in enumerate(rows):
        for x in range(width):
            v = (p0 >> (width - 1 - x) & 1) | (p1 >> (width - 1 - x) & 1) << 1
            if v:
                img.putpixel((x, y), MECH_COLORS[colors[v]] + (255,))
    return img


PLAYER_SHOT = bits(SHOT_ROWS, 8, {1: 5, 2: 10, 3: 5})
ENEMY_SHOT = bits(ENEMY_ROWS, 16, {1: 13, 2: 14, 3: 15})


def scene(floor):
    """Sprites and their places on the screen, the same for every look."""
    out, taken = [], []

    def free(x, y, w, h):
        return all(0 <= tx < 320 and floor(tx // 16, (ty - 16) // 16)
                   for tx in list(range(x, x + w, 4)) + [x + w - 1]
                   for ty in list(range(y, y + h, 4)) + [y + h - 1])

    def place(img, x, y, what):
        l, t, r, b = img.getbbox()
        spots = sorted(((dx * dx + 3 * dy * dy, x + dx, y + dy)
                        for dx in range(-120, 121, 4) for dy in range(-32, 33, 4)))
        for _, nx, ny in spots:
            box = (nx + l - 2, ny + t - 2, nx + r + 2, ny + b + 2)
            if (box[1] >= 16 and box[3] <= 256 and free(box[0], box[1], r - l + 4, b - t + 4)
                    and all(box[2] <= o[0] or box[0] >= o[2] or box[3] <= o[1] or box[1] >= o[3]
                            for o in taken)):
                taken.append(box)
                out.append((what, img, nx, ny))
                return nx, ny
        raise ValueError("no room for " + what)

    mx, my = place(keyed("module.png", 44, 32), 80, 216, "mech")
    for y in (my - 24, my - 62):
        for x in (mx + 0, mx + 24):
            if free(x + 2, y, 4, 10):
                out.append(("player shot", PLAYER_SHOT, x, y))
                taken.append((x + 2, y, x + 6, y + 10))
    place(drone(0), 80, 80, "collector")
    place(drone(1), 120, 66, "collector ")
    place(drone(3), 196, 112, "dark drone")
    place(drone(10), 210, 184, "capsule")
    place(drone(4), 76, 168, "dark drone ")
    for x, y in ((110, 190), (196, 160), (130, 130)):
        place(ENEMY_SHOT, x, y, "enemy shot")
    return out


def cells_on(rows, floor, sprites):
    """Two energy cells on free floor: a whole and a cracked one."""
    boxes = [(x, y, x + img.width, y + img.height) for _, img, x, y in sprites]
    result = rows.copy()
    for want, tile in (((7, 11), 4), ((12, 6), CELL_HIT + 1)):
        spots = sorted((abs(c - want[0]) + abs(r - want[1]), c, r)
                       for c in range(20) for r in range(15) if floor(c, r))
        for _, c, r in spots:
            box = (c * 16 - 4, r * 16 + 12, c * 16 + 20, r * 16 + 36)
            if all(box[2] <= o[0] or box[0] >= o[2] or box[3] <= o[1] or box[1] >= o[3]
                   for o in boxes):
                result[14 - r][c] = tile
                boxes.append(box)
                break
    return result


def play_area(tiles, rows):
    img = np.zeros((240, 320), np.uint8)
    for r in range(15):
        for c in range(20):
            img[r * 16:r * 16 + 16, c * 16:c * 16 + 16] = tiles[rows[14 - r][c]]
    return img


def screen(tiles, colors, rows, sprites):
    img = Image.new("RGB", (320, 256))
    img.paste(gen.indexed(play_area(tiles, rows), colors).convert("RGB"), (0, 16))
    img.paste(gen.hud_panel(), (0, 0))
    for _, sprite, x, y in sprites:
        img.paste(sprite, (x, y), sprite)
    return img


def sheet_of(tiles, colors):
    n = len(tiles)
    img = np.zeros(((n + 15) // 16 * 16, 256), np.uint8)
    for i, tile in enumerate(tiles):
        img[i // 16 * 16:i // 16 * 16 + 16, i % 16 * 16:i % 16 * 16 + 16] = tile
    return gen.indexed(img, colors)


# ---------------------------------------------------------------------- checks
def luminance(c):
    def channel(v):
        v /= 255
        return v / 12.92 if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4
    return 0.2126 * channel(c[0]) + 0.7152 * channel(c[1]) + 0.0722 * channel(c[2])


def ratio(a, b):
    a, b = sorted((a, b), reverse=True)
    return (a + 0.05) / (b + 0.05)


def bright_part(img):
    """Luminance of the lighter pixels of a sprite: the third quartile."""
    px = [p[:3] for p in img.get_flattened_data() if p[3]]
    return float(np.quantile([luminance(p) for p in px], 0.75))


def check(look, tiles, rows):
    colors = palette(look, 0.0)  # the dimmest of the pulse
    assert len(tiles) == 349 and len(set(colors)) == 16, (look.key, len(set(colors)))
    # Collision: free pixels of every tunnel picture are floor, solid ones not
    for n in range(255):
        if n == 4:
            continue
        free = n < 6
        if n >= 175:
            k = (n - 175) // 20
            free_mask = [X > Y, X + Y > 15, X < Y, X + Y < 15][k]
        else:
            free_mask = np.full((16, 16), free)
        assert np.isin(tiles[n][free_mask], (0, 1)).all(), ("free painted", look.key, n)
        assert not np.isin(tiles[n][~free_mask], (0, 1)).any(), ("rock looks free", n)
    area = play_area(tiles, rows)
    lum = np.array([luminance(c) for c in colors])[area]
    rock_mask = np.zeros(area.shape, bool)
    for r in range(15):
        for c in range(20):
            if 6 <= rows[14 - r][c] < 46:
                rock_mask[r * 16:r * 16 + 16, c * 16:c * 16 + 16] = True
    floor = luminance(colors[0])
    rock = float(lum[rock_mask].mean())
    res = {
        "edge core / floor": ratio(luminance(colors[G5]), floor),
        "edge 2nd / floor": ratio(luminance(colors[G3]), floor),
        "edge core / mean rock": ratio(luminance(colors[G5]), rock),
        "mean rock / floor": ratio(rock, floor),
        "player shot / floor": ratio(bright_part(PLAYER_SHOT), floor),
        "enemy shot / floor": ratio(bright_part(ENEMY_SHOT), floor),
        "cell / floor": ratio(luminance(colors[YELLOW]), floor),
        "cell amber / floor": ratio(luminance(colors[AMBER]), floor),
        "collector / floor": ratio(bright_part(drone(0)), floor),
        "dark drone / floor": ratio(bright_part(drone(3)), floor),
        "capsule / floor": ratio(bright_part(drone(10)), floor),
        "collector / mean rock": ratio(bright_part(drone(0)), rock),
        "dark drone / mean rock": ratio(bright_part(drone(3)), rock),
        "enemy shot / mean rock": ratio(bright_part(ENEMY_SHOT), rock),
        # The mech red, short of energy
        "red mech / floor": ratio(luminance((221, 51, 34)), floor),
    }
    return res


# ---------------------------------------------------------------------- output
def labelled_grid(images, names, cols, scale):
    w, h = 320 * scale, 256 * scale
    rows = (len(images) + cols - 1) // cols
    out = Image.new("RGB", (cols * w + (cols - 1) * 12, rows * (h + 30)), (40, 40, 40))
    draw = ImageDraw.Draw(out)
    font = ImageFont.load_default(22)
    for i, (img, name) in enumerate(zip(images, names)):
        if img is None:
            continue
        x, y = i % cols * (w + 12), i // cols * (h + 30)
        draw.text((x + 6, y + 2), name, fill=(235, 235, 235), font=font)
        out.paste(img.resize((w, h), Image.NEAREST), (x, y + 30))
    return out


def main():
    seed, first, rows, floor = build_map()
    print("map piece: seed", seed, "flight rows", first, "-", first + 14)
    sprites = scene(floor)
    rows = cells_on(rows, floor, sprites)
    screens, names, numbers = {}, {}, {}
    for cls in (Today, Shaft, Gallery, Flesh, Comb):
        look = cls()
        tiles = look.tiles if cls is Today else np.array(
            tile_set(gen_art, look), np.uint8).reshape(-1, 16, 16)
        colors = palette(look)
        img = screen(tiles, colors, rows, sprites)
        screens[look.key], names[look.key] = img, look.name
        numbers[look.key] = check(look, tiles, rows)
        if cls is Today:
            continue
        img.save(OUT / f"{look.key}.png")
        img.resize((960, 768), Image.NEAREST).save(OUT / f"{look.key}_3x.png")
        sheet_of(tiles, colors).save(OUT / f"{look.key}_tiles.png")
        print(look.key, len(tiles), "tiles,", len({t.tobytes() for t in tiles}), "distinct,",
              len(np.unique(tiles)), "colours")
    order = ["today", "mines_a", "mines_b", "today", "hive_a", "hive_b"]
    images, labels = [screens[k] for k in order], [names[k] for k in order]
    labelled_grid(images, labels, 3, 2).save(OUT / "sheet.png")
    labelled_grid(images, labels, 3, 1).save(BUILD / "sheet_1x.png")
    keys = list(numbers)
    print("\ncontrast (WCAG ratio)".ljust(28) + "".join(k.rjust(9) for k in keys))
    for item in numbers["today"]:
        print(item.ljust(28) + "".join(f"{numbers[k][item]:9.1f}" for k in keys))


if __name__ == "__main__":
    main()
