#!/usr/bin/env python3
"""
Fills res/ (needs Pillow): takes the tunnel tiles and the drones from the chosen
proposals in design/, draws the HUD, copies the mech sprite from design/mech/ and
prepares the title and Game Over pictures from design/title/ and design/gameover/.
"""
import importlib
import pathlib
import re
import shutil
import sys

from PIL import Image

ROOT = pathlib.Path(__file__).resolve().parent.parent
RES = ROOT / "res"
DESIGN = ROOT / "design"
MECH = DESIGN / "mech"
TITLE = DESIGN / "title"
GAMEOVER = DESIGN / "gameover"
STORY = DESIGN / "story"
# The chosen proposals of #14, in the order of the screens
STORY_PICTURES = ("1a", "2a", "3b", "4a")


def rgb(value):
    """24-bit 0xRRGGBB colour to channels."""
    return tuple((value >> s) & 255 for s in (16, 8, 0))


# The chosen proposals of issue #8, see design/tunnel/ and design/enemies/
TUNNEL_SHEET = DESIGN / "tunnel" / "a_tiles.png"
ENEMY_SHEET = DESIGN / "enemies" / "b.png"

# Two palettes of 16, one for each playfield. The tunnel's is that of its sheet,
# with the edge glow at 3-7, which the game pulses (src/game.c).
# The drones', playfield 2: 0 is see-through. The HUD, which lies in playfield 1,
# is shown with the last five of these.
BLACK, TEXT, BAR_BG, BAR_FILL, BAR_LOW = 11, 12, 13, 14, 15
YELLOW = 10
# The lit parts of the Dark Drone are a little brighter than in the proposal,
# whose wine hull was dark against the floor
BRIGHTER = {0x8A385C: 0xA84670, 0xC86C7C: 0xE88C98}
SHEET_TILES = 16  # tiles in a row of the tunnel's sheet
PICTURES = 255    # PICTURE_COUNT of src/tunnel.h, the gate's follow them
DRONE_W, DRONE_H = 32, 28
BONUS_FRAME = 12  # the last one of the sheet; energy cell and explosions follow it


def read_palette(image):
    flat = image.getpalette()
    return [flat[i] << 16 | flat[i + 1] << 8 | flat[i + 2] for i in range(0, 48, 3)]


def write_gpl(name, colors):
    lines = ["GIMP Palette", "Name: " + name, "#"]
    lines += ["%3d %3d %3d\tc%d" % (*rgb(c), i) for i, c in enumerate(colors)]
    (RES / (name + ".gpl")).write_text("\n".join(lines) + "\n")


def save(name, pixels, width, height, colors):
    img = Image.new("RGB", (width, height))
    img.putdata([rgb(colors[pixels[y][x]]) for y in range(height) for x in range(width)])
    img.save(RES / name)


def make_tiles():
    """
    The tiles of the sheet, one below another. The sheet holds them in the order
    of its generator: floor, cell, used cell, rock, rock with crystals, the
    shapes 2, 3, 6, 8, 9, 12 and four corners in all 20 positions each, nine rare
    shapes. The game wants the four slanted edges (3, 6, 12, 9) last.
    """
    sheet = Image.open(TUNNEL_SHEET)
    colors = read_palette(sheet)
    assert len(set(colors)) == 16
    pixels = sheet.load()

    def common(i):
        return list(range(46 + 20 * i, 66 + 20 * i))

    order = list(range(46))  # floor, cell, used, rock, crystals
    for i in (0, 3, 6, 7, 8, 9):  # shapes 2 and 8, the corners
        order += common(i)
    order += range(246, PICTURES)  # rare shapes
    for i in (1, 2, 5, 4):  # slanted: up right, right down, down left, left up
        order += common(i)
    assert sorted(order) == list(range(PICTURES))
    rows = []
    for tile in order:
        x, y = tile % SHEET_TILES * 16, tile // SHEET_TILES * 16
        rows += [[pixels[x + dx, y + dy] for dx in range(16)] for dy in range(16)]
    write_gpl("tiles", colors)
    rows += gate_tiles()
    rows += turret_tiles(rows)
    rows += cell_tiles(rows[CELL * 16:CELL * 16 + 16])
    rows += pipe_tiles(rows)
    save("tiles.png", rows, 16, len(rows), colors)


# Indices of the tunnel's palette, see design/tunnel/src/gen.py
FLOOR_BASE, ROCK_R4, ROCK_R3, ROCK_R2, ROCK_R0, PIPE_DOT = 0, 8, 9, 10, 12, 2
CELL_AMBER, CELL_YELLOW, CELL_WHITE = 13, 14, 15
CELL, ROCK = 4, 6  # pictures of src/tunnel.h

# The cracks of the energy cell after one and two hits, as polylines
CRACKS = (
    (((5, 5), (7, 7), (6, 9), (8, 10)),),
    (((11, 4), (9, 6), (10, 8), (8, 10), (9, 12), (7, 14)), ((3, 8), (6, 9))),
)


def line(a, b):
    """Pixels from a to b."""
    n = max(abs(b[0] - a[0]), abs(b[1] - a[1]))
    return [(a[0] + round((b[0] - a[0]) * i / n), a[1] + round((b[1] - a[1]) * i / n))
            for i in range(n + 1)]


def cell_tiles(cell):
    """
    The pictures of a hit energy cell, one for each hit it survives (CELL_HITS
    of src/config.h) in two looks drawn over the whole one: cracked for the
    first half of the hits, then also dimmed and with a splinter off.
    """
    config = (ROOT / "src" / "config.h").read_text()
    survived = int(re.search(r"#define CELL_HITS (\d+)", config).group(1)) - 1
    looks = []
    tile = [list(row) for row in cell]
    for stage, cracks in enumerate(CRACKS):
        if stage:
            dim = {CELL_WHITE: CELL_YELLOW, CELL_YELLOW: CELL_AMBER}
            tile = [[dim.get(c, c) for c in row] for row in tile]
            for x, y in ((9, 1), (10, 2), (11, 2), (10, 3), (11, 3), (12, 4)):
                tile[y][x] = FLOOR_BASE
        for points in cracks:
            for a, b in zip(points, points[1:]):
                for x, y in line(a, b):
                    tile[y][x] = ROCK_R0
        looks.append([list(row) for row in tile])
    rows = []
    for hits in range(survived):
        rows += looks[hits * len(looks) // survived]
    return rows


# The pipes in the rock, in the order of s_pPipes in src/world.c: the tiles of
# each piece as (x, y, phase of the rock under it), then its runs as the points,
# in pixels of the piece, of the pipe's middle line, and its width
PIPES = (
    (((0, 0, 1), (1, 0, 2), (2, 0, 3), (3, 0, 4)),
     (((3, 7), (60, 7)),), 7),
    (((0, 0, 16), (1, 0, 17), (2, 0, 18)),
     (((3, 4), (44, 4)), ((7, 11), (40, 11))), 4),
    (((0, 0, 12), (1, 0, 13), (1, 1, 9)),
     (((3, 7), (23, 7), (23, 28)),), 6),
    (((0, 0, 6), (0, 1, 16), (0, 2, 2)),
     (((8, 3), (8, 44)),), 6),
)


def pipe_tiles(tiles):
    """
    Old conduits of Veridie: dull blue tubes in the colours of the rock, with
    collars, ending in the rock. No glow, as that marks the tunnel's edges, and
    no yellow, as that marks the energy cells.
    """
    rows = []
    for places, runs, width in PIPES:
        w = (max(x for x, _, _ in places) + 1) * 16
        h = (max(y for _, y, _ in places) + 1) * 16
        pipe = {}
        half = width // 2

        def put(x, y, color):
            if 0 <= x < w and 0 <= y < h:
                pipe[x, y] = color

        # Across the pipe, from its lit side
        shades = [ROCK_R4 if i == 1 else ROCK_R3 if i < width - 2 else ROCK_R2
                  for i in range(width)]
        for points in runs:
            for a, b in zip(points, points[1:]):
                flat = a[1] == b[1]
                for x, y in line(a, b):
                    for i in range(width):
                        put(x, y - half + i, shades[i]) if flat else \
                            put(x - half + i, y, shades[i])
            # Collars at the ends and every 16 pixels between
            for a, b in zip(points, points[1:]):
                flat = a[1] == b[1]
                run = line(a, b)
                for j in sorted({0, len(run) - 1, *range(12, len(run) - 5, 16)}):
                    x, y = run[j]
                    for i in range(-1, width + 1):
                        for k, color in ((-1, ROCK_R4), (0, ROCK_R3)):
                            if flat:
                                put(x + k, y - half + i, color)
                            else:
                                put(x - half + i, y + k, color)
                    put(x, y, PIPE_DOT)
        outline = {(x + dx, y + dy) for x, y in pipe
                   for dx in (-1, 0, 1) for dy in (-1, 0, 1)} - set(pipe)
        for x, y in outline:
            put(x, y, ROCK_R0)
        for tx, ty, phase in places:
            under = tiles[(ROCK + phase) * 16:(ROCK + phase) * 16 + 16]
            rows += [[pipe.get((tx * 16 + x, ty * 16 + y), under[y][x])
                      for x in range(16)] for y in range(16)]
    return rows


def gate_tiles():
    """
    The pictures of the Voidborn gate, look A of design/gate, drawn by its code
    without changes to it: two tiles for each part, in the order of tGatePart in
    src/gate.h. Reads res/tiles.gpl.
    """
    sys.dont_write_bytecode = True
    source = str(DESIGN / "gate" / "src")
    sys.path.insert(0, source)
    import common
    import gate_a

    parts = common.Gate("a", gate_a.NAME, gate_a).parts
    closed = ("AL", "MID", "LL", "LM", "LR", "AR")
    order = [("closed", p) for p in closed] + [("hit", p) for p in ("LL", "LM", "LR")]
    order += [("damaged", p) for p in closed + ("MID2",)] + [("open", p) for p in ("AL", "AR")]
    rows = []
    for state, part in order:
        rows += [[int(c) for c in row] for row in parts[state][part]]
    # The boss's design has modules of the same names
    sys.path.remove(source)
    del sys.modules["common"]
    return rows


def turret_tiles(tiles):
    """
    The pictures of the turrets, design/turret, over the rock and floor tiles
    made above: see tTurretPicture in src/gate.h. Reads res/tiles.gpl.
    """
    sys.dont_write_bytecode = True
    source = str(DESIGN / "turret" / "src")
    sys.path.insert(0, source)
    import turret

    rows = turret.tiles(tiles)
    sys.path.remove(source)
    return rows


FONT = {
    "A": "01110 10001 10001 11111 10001 10001 10001",
    "C": "01111 10000 10000 10000 10000 10000 01111",
    "D": "11110 10001 10001 10001 10001 10001 11110",
    "E": "11111 10000 10000 11110 10000 10000 11111",
    "F": "11111 10000 10000 11110 10000 10000 10000",
    "G": "01111 10000 10000 10111 10001 10001 01111",
    "H": "10001 10001 10001 11111 10001 10001 10001",
    "I": "01110 00100 00100 00100 00100 00100 01110",
    "L": "10000 10000 10000 10000 10000 10000 11111",
    "N": "10001 11001 10101 10101 10011 10001 10001",
    "O": "01110 10001 10001 10001 10001 10001 01110",
    "P": "11110 10001 10001 11110 10000 10000 10000",
    "R": "11110 10001 10001 11110 10100 10010 10001",
    "S": "01111 10000 10000 01110 00001 00001 11110",
    "T": "11111 00100 00100 00100 00100 00100 00100",
    "U": "10001 10001 10001 10001 10001 10001 01110",
    "W": "10001 10001 10001 10101 10101 11011 10001",
    "Y": "10001 10001 01010 00100 00100 00100 00100",
    "0": "01110 10001 10011 10101 11001 10001 01110",
    "1": "00100 01100 00100 00100 00100 00100 01110",
    "2": "01110 10001 00001 00110 01000 10000 11111",
    "3": "11110 00001 00001 01110 00001 00001 11110",
    "4": "00010 00110 01010 10010 11111 00010 00010",
    "5": "11111 10000 11110 00001 00001 10001 01110",
    "6": "00110 01000 10000 11110 10001 10001 01110",
    "7": "11111 00001 00010 00100 01000 01000 01000",
    "8": "01110 10001 10001 01110 10001 10001 01110",
    "9": "01110 10001 10001 01111 00001 00010 01100",
    ":": "00000 00100 00100 00000 00100 00100 00000",
    " ": "00000 00000 00000 00000 00000 00000 00000",
}


def draw_text(pixels, x, y, text, color):
    for char in text:
        for dy, row in enumerate(FONT[char].split()):
            for dx, bit in enumerate(row):
                if bit == "1":
                    pixels[y + dy][x + dx] = color
        x += 7


# The HUD's icon of one life, a small mech
LIFE_ICON = """
....#....
..#####..
.##.o.##.
#########
#.#####.#
#.#####.#
..#####..
..##.##..
..#...#..
.##...##.
""".split()


# The HUD's mark of one shot level, an arrow like those on the capsule
LEVEL_ICON = """
.......
...#...
..###..
.##.##.
##...##
...#...
..###..
.##.##.
##...##
.......
""".split()


def make_hud(colors):
    """
    Rows 0-15: status panel. From row 16: digits, then at x=80 the icon of a
    spare life and at x=96 of a lost one, at x=112 the mark of a reached shot
    level and at x=128 of an unreached one.
    """
    pixels = [[BLACK] * 320 for _ in range(26)]
    pixels[15] = [BAR_BG] * 320
    draw_text(pixels, 8, 4, "ENERGY", TEXT)
    # Between the shot levels, which end at x 221, and the digits from x 264
    draw_text(pixels, 227, 4, "SCORE", TEXT)
    for digit in range(10):
        draw_text(pixels, digit * 8 + 1, 16, str(digit), TEXT)
    for x, shades in ((80, {"#": BAR_FILL, "o": TEXT}), (96, {"#": BAR_BG, "o": BAR_BG})):
        for dy, row in enumerate(LIFE_ICON):
            for dx, char in enumerate(row):
                pixels[16 + dy][x + dx] = shades.get(char, BLACK)
    for x, color in ((112, BAR_FILL), (128, BAR_BG)):
        for dy, row in enumerate(LEVEL_ICON):
            for dx, char in enumerate(row):
                pixels[16 + dy][x + dx] = color if char == "#" else BLACK
    save("hud.png", pixels, 320, 26, colors)


def bonus_number():
    """
    The points of a completed formation: bold yellow digits with a black outline
    in the top nine rows of a frame, the rest is see-through. Drawn here, not
    taken from the sheet, so that it follows config.h.
    """
    config = (ROOT / "src" / "config.h").read_text()
    text = re.search(r"#define SCORE_FORMATION (\d+)", config).group(1)
    face = [[0] * DRONE_W for _ in range(DRONE_H)]
    left = (DRONE_W - 7 * len(text)) // 2 + 1
    for shift in (0, 1):
        draw_text(face, left + shift, 1, text, YELLOW)
    near = (-1, 0, 1)
    return [[pixel or (BLACK if any(
        0 <= y + dy < DRONE_H and 0 <= x + dx < DRONE_W and face[y + dy][x + dx]
        for dx in near for dy in near) else 0)
        for x, pixel in enumerate(row)] for y, row in enumerate(face)]


# The energy cell which a shot down minion leaves: a crystal in a ring
CELL_ICON = """
.......kk.......
......kWWk......
.....kWCCCk.....
....kWCCCCCk....
...kWCCWWCCCk...
..kWCCWWCCCCCk..
.kWCCWWCCCCCCCk.
.kCCCCCCCCCCccK.
..kCCCCCCCCcck..
...kCCCCCCcck...
....kCCCCcck....
.....kCCcck.....
......kcck......
.......kk.......
""".split()


def energy_cell():
    ink = {"k": BLACK, "K": BLACK, "W": 4, "C": BAR_FILL, "c": 8}
    frame = [[0] * DRONE_W for _ in range(DRONE_H)]
    top = (DRONE_H - len(CELL_ICON)) // 2
    left = (DRONE_W - len(CELL_ICON[0])) // 2
    for dy, row in enumerate(CELL_ICON):
        for dx, char in enumerate(row):
            frame[top + dy][left + dx] = ink.get(char, 0)
    return frame


# Data of the bosses, see src/bossgfx.c. The game puts the poses together from
# the body and the pieces; MARGIN and the sizes of the frames are there.
BOSS_W, BOSS_H = 128, 72  # BOSS_WIDTH, BOSS_HEIGHT; a narrower body is centred
FLAME_ROWS = 176  # BOSS_FLAME_ROWS
BAR_H = 12
NAME_W = 80       # of the health bar's picture, the part with the name
CHECK_Y, CHECK_H, CHECK_W = 2 * BAR_H, 18, 144
CHECK_SMALL_H, CHECK_SMALL_W = 9, 80  # beside it, for a narrow gate
# The order of tBossPose in src/boss.h
POSES = ("covered", "hatch", "half", "open", "aim", "warn", "hit")
SHOT_W = 32  # two pictures of 16x16
ENGINE_W = 32

# Per boss: the module in design/boss/src, the pieces of POSE_AIM, the state they
# lie on, the columns of the engine pictures within the 128 and their rows.
# BULWARK's engine pictures are whole strips of its rear, 16 columns of them; the
# others' only the pixels which glow, as what is around them opens and closes.
BOSSES = (
    ("bulwark", "boss_a", "open", ("gun L warning", "gun R warning"),
     (32, 80), 16, 3, False),
    ("matriarch", "boss_b", "open", ("gun L warning", "gun R warning"),
     (32, 64), 32, 6, True),
    ("mantis", "boss_c", "half",
     ("lamp L warning", "lamp R warning", "claw L warning", "claw R warning"),
     (48,), 32, 5, True),
)


def banner(common, width, height, lines, scale=2):
    """Words scale times as large, with a black outline."""
    font = dict(common.FONT)
    font.setdefault("K", "10001 10010 10100 11000 10100 10010 10001")
    words = [[0] * (width // scale) for _ in range(height // scale)]
    for text, y, color in lines:
        x = (width // scale - 7 * len(text)) // 2
        if not x:  # no room for the outline: centre the letters themselves
            x = (width // scale - 7 * len(text) + 2) // 2
        for i, char in enumerate(text):
            for dy, bits in enumerate(font[char].split()):
                for dx, bit in enumerate(bits):
                    if bit == "1":
                        words[y + dy][x + 7 * i + dx] = color
    big = [[words[y // scale][x // scale] for x in range(width)]
           for y in range(height)]
    near = (-1, 0, 1)
    return [[c or (BLACK if any(
        0 <= y + dy < height and 0 <= x + dx < width and big[y + dy][x + dx]
        for dx in near for dy in near) else 0) for x, c in enumerate(row)]
        for y, row in enumerate(big)]


def pack(sizes):
    """Places of the rectangles in a sheet BOSS_W wide, shelf by shelf."""
    shelves, places = [], []  # a shelf: top, height, columns used
    top = 0
    for w, h in sizes:
        for shelf in shelves:
            if h <= shelf[1] and shelf[2] + w <= BOSS_W:
                break
        else:
            shelf = [top, h, 0]
            shelves.append(shelf)
            top += h
        places.append((shelf[2], shelf[0]))
        shelf[2] += w
    return places, top


def make_boss(colors, name, module, aim_base, aim_names, engine_x, engine_w,
              engine_rows, isGlowOnly):
    """
    One boss, taken as it is from design/boss: its sheet of the body, the pieces
    of its poses and its small pictures, and the layout of the sheet. The pieces
    are checked to make exactly the frames of the design.
    """
    import numpy as np

    common = importlib.import_module("common")
    mod = importlib.import_module(module)
    ox = (BOSS_W - mod.W_) // 2
    assert ox % 16 == 0 and mod.H_ == BOSS_H

    def wide(a):
        out = np.zeros((BOSS_H, BOSS_W), np.uint8)
        out[:, ox:ox + mod.W_] = a
        return out

    frames = {key: wide(a) for key, a in mod.frames().items()}
    rects = {key: (state, x + ox, y, w, h)
             for key, (state, x, y, w, h) in mod.PIECES.items()}
    recipes = {"covered": [], "aim": mod.RECIPES[aim_base] + list(aim_names)}
    for pose in ("hatch", "half", "open", "warn", "hit", "damaged"):
        recipes[pose] = mod.RECIPES[pose]
    used = {piece for names in recipes.values() for piece in names}
    pieces = [piece for piece in rects if piece in used]  # the design's order

    covered, damaged = frames["covered"], frames["damaged"]
    harm = covered != damaged
    assert damaged[harm].all(), "damage cannot be laid over with colour 0"

    def cut(piece):
        state, x, y, w, h = rects[piece]
        part = frames[state][y:y + h, x:x + w].copy()
        if piece in recipes["damaged"]:
            part[~harm[y:y + h, x:x + w]] = 0
        return part

    # What the game will make of them must be the design's frames
    def compose(names):
        out = covered.copy()
        for piece in pieces:
            if piece in names:
                _, x, y, w, h = rects[piece]
                part = cut(piece)
                region = out[y:y + h, x:x + w]
                keep = part == 0 if piece in recipes["damaged"] else np.zeros_like(part, bool)
                region[~keep] = part[~keep]
        return out

    for pose in POSES:
        if pose == "aim":
            wanted = frames[aim_base].copy()
            for piece in aim_names:
                _, x, y, w, h = rects[piece]
                wanted[y:y + h, x:x + w] = frames["warn"][y:y + h, x:x + w]
        else:
            wanted = frames[pose]
        assert (compose(recipes[pose]) == wanted).all(), (name, pose)
        hurt = wanted.copy()
        hurt[harm] = damaged[harm]
        assert (compose(recipes[pose] + recipes["damaged"]) == hurt).all(), (name, pose)

    label = mod.NAME
    warning_w = max(112, (14 * len(label) + 15) // 16 * 16)
    label_w = max(64, (4 + 7 * len(label) + 15) // 16 * 16)
    labels = np.full((20, label_w), BLACK, np.uint8)
    for i, text in enumerate((label, "ENERGY")):
        common.text(labels[10 * i:10 * i + 10], 4, 1, text, TEXT)
    glow = frames["engine"].copy()
    if isGlowOnly:
        glow[frames["engine"] == covered] = 0
    engines = []
    for x0 in engine_x:
        engine = np.zeros((engine_rows, ENGINE_W), np.uint8)
        engine[:, :engine_w] = glow[0:engine_rows, x0:x0 + engine_w]
        engines.append(engine)
    shot = common.shots(mod.SHOT)

    # The fixed pictures, in the order of tBossRect in src/bossgfx.c: each with
    # its offset in the body and whether colour 0 of it is see-through
    fixed = [
        (np.concatenate([shot["shot a"], shot["shot b"]], axis=1), 0, 0, 0),
        (covered, 0, 0, 0),
        (common.hpbar(label, 1.0)[:, :NAME_W], 0, 0, 0),
        (np.array(banner(common, warning_w, 40, (
            ("WARNING", 1, common.OR), (label, 11, common.IV))), np.uint8), 0, 0, 0),
        (labels, 0, 0, 0),
    ]
    fixed += [(engine, x0, 0, 1) for engine, x0 in zip(engines, engine_x)]
    missing = 7 - len(fixed)
    parts = []
    for piece in pieces:
        _, x, y, w, h = rects[piece]
        parts.append((cut(piece), x, y, int(piece in recipes["damaged"])))

    everything = fixed + parts
    # The shot first, at the left edge; then the tallest first
    order = [0] + sorted(range(1, len(everything)),
                         key=lambda i: -everything[i][0].shape[0])
    places, rows = pack([everything[i][0].shape[::-1] for i in order])
    where = dict(zip(order, places))
    sheet = np.zeros((rows, BOSS_W), np.uint8)
    entries = []
    for i, (a, dx, dy, isMasked) in enumerate(everything):
        x, y = where[i]
        h, w = a.shape
        sheet[y:y + h, x:x + w] = a
        entries.append(bytes((x, y >> 8, y & 0xFF, dx, dy, w, h, isMasked)))
    assert where[0] == (0, 0)
    entries[len(fixed):len(fixed)] = [bytes(8)] * missing
    save(name + ".png", [[int(c) for c in row] for row in sheet], BOSS_W, rows, colors)

    def mask(names):
        return sum(1 << i for i, piece in enumerate(pieces) if piece in names).to_bytes(2, "big")

    assert len(pieces) <= 16
    # The row below the lowest pixel of every column of the body, for the hits
    bottom = bytes(max((y + 1 for y in range(BOSS_H) if covered[y][x]), default=0)
                   for x in range(BOSS_W))
    (RES / (name + ".lay")).write_bytes(
        bottom + bytes((len(pieces),)) + b"".join(mask(recipes[p]) for p in POSES)
        + mask(recipes["damaged"]) + b"".join(entries))


def make_bosses(colors):
    """
    The bosses, and what they share: the flame column, the health bar without a
    name and the CHECKPOINT of the gates.
    """
    sys.dont_write_bytecode = True
    sys.path.insert(0, str(DESIGN / "boss" / "src"))
    common = importlib.import_module("common")

    flame = common.flame()
    rows = []
    for order in (("a", "b"), ("b", "a")):
        parts = ["flame root"] + ["flame body " + order[i % 2] for i in range(9)]
        parts += ["flame tip"]
        column = [[int(c) for c in row] for name in parts for row in flame[name]]
        assert len(column) == FLAME_ROWS
        rows += column
    save("flame.png", rows, 48, len(rows), colors)

    ui = [[0] * 320 for _ in range(CHECK_Y + CHECK_H)]

    def put(a, x, y):
        for dy, row in enumerate(a):
            for dx, c in enumerate(row):
                if c:
                    ui[y + dy][x + dx] = int(c)

    put(common.hpbar("", 1.0), 0, 0)
    put(common.hpbar("", 0.0), 0, BAR_H)
    put(banner(common, CHECK_W, CHECK_H, (("CHECKPOINT", 1, common.IV),)), 0, CHECK_Y)
    put(banner(common, CHECK_SMALL_W, CHECK_SMALL_H, (("CHECKPOINT", 1, common.IV),), 1),
        CHECK_W, CHECK_Y)
    save("boss_ui.png", ui, 320, CHECK_Y + CHECK_H, colors)

    for boss in BOSSES:
        make_boss(colors, *boss)


def explosions(colors):
    """
    Explosions of design/explosion: writes the large ones to their own sheet and
    returns the small ones, which go into that of the drones.
    """
    sys.dont_write_bytecode = True
    source = str(DESIGN / "explosion" / "src")
    sys.path.insert(0, source)
    import explosion

    rows = explosion.sheet_rows()
    # The small one again in the colours of the energy cell, which it ends
    warm = {explosion.DEEP_GREEN: 9, explosion.GREEN: 15,
            explosion.PALE_GREEN: 10, explosion.STEEL: 9}
    rows += [[warm.get(c, c) for c in row]
             for frame in explosion.small() for row in frame]
    large = explosion.large_rows()
    save("boom.png", large, explosion.LARGE_W, len(large), colors)
    sys.path.remove(source)
    return rows


def make_drones():
    """
    The frames of the sheet, one below another in the order of enemygfx.c.
    Returns the palette, which the HUD uses too.
    """
    sheet = Image.open(ENEMY_SHEET)
    assert sheet.size == (DRONE_W, DRONE_H * (BONUS_FRAME + 1))
    colors = [BRIGHTER.get(c, c) for c in read_palette(sheet)]
    assert len(set(colors)) == 16
    data = sheet.load()
    pixels = [[data[x, y] for x in range(DRONE_W)] for y in range(DRONE_H * BONUS_FRAME)]
    pixels += bonus_number()
    pixels += energy_cell()
    pixels += explosions(colors)
    save("drones.png", pixels, DRONE_W, len(pixels), colors)
    write_gpl("drones", colors)
    return colors


def make_looks():
    """
    The tile sets and colours of the mines and the hive (#31), drawn by
    design/looks/src/tiles.py over the same gate, turrets and cells as the
    crystal cave's, in the order of src/gate.h. Reads res/tiles.gpl.
    """
    sys.dont_write_bytecode = True
    sys.path.insert(0, str(DESIGN / "looks" / "src"))
    looks = importlib.import_module("tiles")
    for name, look in (("mines", looks.Shaft()), ("hive", looks.Flesh())):
        rows = looks.tile_set(sys.modules[__name__], look)
        colors = [r << 16 | g << 8 | b for r, g, b in looks.palette(look)]
        assert len(set(colors)) == 16
        write_gpl(name, colors)
        save(name + ".png", rows, 16, len(rows), colors)


def copy_mech():
    """
    The player's mech is finished art: five 32x32 frames (idle, thrust, three of
    the explosion) and their sixteen colours, index 0 transparent. The shot
    sprites use its indices 5-6 and 9-10, which hold pale cyan and white. Two
    frames short of energy are made from the idle one and added below.
    """
    mech = Image.open(MECH / "mech_60.png").convert("RGB")
    assert mech.size == (32, 5 * 32)
    sheet = Image.new("RGB", (32, 7 * MECH_HEIGHT), CLEAR)
    for i in range(5):
        sheet.paste(mech.crop((0, 32 * i, 32, 32 * i + 32)), (0, MECH_HEIGHT * i))
    for i in range(2):
        sheet.paste(low_mech(mech.crop((0, 0, 32, 32)), i), (0, (5 + i) * MECH_HEIGHT))
    sheet.save(RES / "module.png")
    shutil.copyfile(MECH / "mech.gpl", RES / "module.gpl")


# Colours of design/mech/mech.gpl
CLEAR, SMOKE_DARK, SMOKE, FLAME_ORANGE, FLAME_DIM = (
    (255, 0, 255), (78, 82, 98), (140, 146, 162), (255, 153, 34), (136, 68, 34))
FLAME_YELLOW, FLAME_PALE = (255, 212, 48), (255, 255, 204)
# The height of a frame, MODULE_PICTURE_HEIGHT of src/module.h: below the hull,
# which is 32 high, there is room for what trails from it short of energy
MECH_HEIGHT = 44
NOZZLES = (10, 18)  # left columns of the thrusters' flames, each 4 wide
LAMPS = ((5, 1, 12, 8), (20, 1, 27, 8))  # around the lamps on the shoulders


def low_mech(idle, phase):
    """
    One of the two pictures of the mech short of energy. In the first the
    shoulder lamps flare and long ragged flames break from the thrusters: the
    game turns the whole mech red with it (s_pAlarmColors of src/game.c). In
    the second the lamps are out, the thrusters dead and a cloud of smoke
    trails behind. Sparks fly in both.
    """
    frame = Image.new("RGB", (32, MECH_HEIGHT), CLEAR)
    frame.paste(idle, (0, 0))
    px = frame.load()

    def put(x, y, color):
        if 0 <= x < 32 and 0 <= y < MECH_HEIGHT:
            px[x, y] = color

    for x0, y0, x1, y1 in LAMPS:
        cx, cy = (x0 + x1 - 1) // 2, (y0 + y1 - 1) // 2
        for y in range(y0, y1):
            for x in range(x0, x1):
                far = abs(x - cx) + abs(y - cy)
                if phase == 0 and far <= 4:
                    put(x, y, FLAME_PALE if far <= 1 else
                        FLAME_YELLOW if far <= 2 else FLAME_ORANGE)
                elif phase == 1 and far <= 2:
                    put(x, y, FLAME_DIM)
    for left in NOZZLES:
        for y in (24, 25):
            for x in range(left, left + 4):
                put(x, y, CLEAR)
    if phase == 0:
        # Half width of a flame, row by row from the nozzle
        for left, halves in zip(NOZZLES, ((2, 3, 3, 2, 3, 2, 2, 1, 2, 1, 1, 0, 1),
                                          (2, 2, 3, 3, 2, 2, 3, 2, 1, 1, 0, 1))):
            for row, half in enumerate(halves):
                lean = (-1 if left == NOZZLES[0] else 1) * (row // 4)
                middle = left + 2 + lean
                for x in range(middle - half, middle + half):
                    inner = middle - half < x < middle + half - 1
                    put(x, 24 + row,
                        FLAME_PALE if inner and row < 4 else
                        FLAME_YELLOW if inner and row < 8 else FLAME_ORANGE)
        sparks = ((2, 30, 2), (29, 27, 2), (5, 39, 1), (26, 38, 2), (15, 35, 1))
    else:
        # Puffs of smoke drifting away, growing as they go
        for cx, cy, size in ((11, 27, 3), (21, 28, 2), (8, 33, 3), (22, 34, 4),
                             (12, 40, 3), (25, 41, 2)):
            for dy in range(-size, size + 1):
                for dx in range(-size - 1, size + 2):
                    if dx * dx * 0.7 + dy * dy <= size * size + 1:
                        put(cx + dx, cy + dy,
                            SMOKE if dx + 2 * dy < 0 else SMOKE_DARK)
        sparks = ((3, 25, 1), (28, 32, 2), (17, 31, 1), (4, 40, 2), (29, 40, 1))
    for x, y, size in sparks:
        put(x, y, FLAME_PALE)
        for step in range(1, size + 1):
            color = FLAME_YELLOW if step < size else FLAME_ORANGE
            for dx, dy in ((-1, 0), (1, 0), (0, -1), (0, 1)):
                put(x + step * dx, y + step * dy, color)
    return frame


# Where the blinking PRESS FIRE lies on both pictures, keep in step with
# src/game.c and src/gameover.c
PRESS_FIRE_POS = (112, 228)


def make_picture(source, name):
    """
    A full screen picture with its 256 colours, and the patch which blinks on it:
    80x18, the bare picture above and the same with PRESS FIRE below. Colours of
    PRESS FIRE missing in the picture's palette go to its unused entries.
    """
    picture = Image.open(source)
    assert picture.mode == "P" and picture.size == (320, 256)
    flat = picture.getpalette()
    colors = [tuple(flat[i:i + 3]) for i in range(0, 768, 3)]
    assert colors[0] == (0, 0, 0), "colour 0 is also the border"
    used = {index for _, index in picture.getcolors()}
    free = [i for i in range(256) if i not in used]
    text = Image.open(TITLE / "press_fire.png").convert("RGBA")
    missing = {p[:3] for _, p in text.getcolors() if p[3]} - {colors[i] for i in used}
    assert len(missing) <= len(free), "PRESS FIRE does not fit the palette"
    for color in sorted(missing):
        colors[free.pop(0)] = color

    picture = picture.convert("RGB")
    bare = picture.crop((*PRESS_FIRE_POS, PRESS_FIRE_POS[0] + text.width,
                         PRESS_FIRE_POS[1] + text.height))
    patch = Image.new("RGB", (text.width, 2 * text.height))
    patch.paste(bare, (0, 0))
    patch.paste(bare, (0, text.height))
    patch.paste(text, (0, text.height), text)
    picture.save(RES / (name + ".png"))
    patch.save(RES / (name + "_fire.png"))
    write_gpl(name, [r << 16 | g << 8 | b for r, g, b in colors])


def pack_story(data):
    """The packing of src/unpack.h."""
    def more(value):
        out = []
        if value >= 15:
            value -= 15
            out = [255] * (value // 255) + [value % 255]
        return bytes(out)

    def token(literals, match, distance=0):
        out = bytes([min(len(literals), 15) << 4 | min(match, 15)]) + more(len(literals))
        out += literals
        return out + (distance.to_bytes(2, "big") + more(match) if distance else b"")

    seen, out, start, at = {}, bytearray(), 0, 0
    while at < len(data):
        length, distance = 0, 0
        for back in reversed(seen.get(data[at:at + 4], ())[-200:]):
            if at - back > 0xFFFF:
                break
            n = 0
            while at + n < len(data) and data[back + n] == data[at + n]:
                n += 1
            if n > length:
                length, distance = n, at - back
        step = length if length >= 4 else 1
        for i in range(at, at + step):
            seen.setdefault(data[i:i + 4], []).append(i)
        if length >= 4:
            out += token(data[start:at], length - 4, distance)
            start = at + step
        at += step
    if start < len(data):
        out += token(data[start:], 0)
    return bytes(out)


def planar(indices, width, height, depth):
    """Rows of pixels as an interleaved bitmap: every plane of a row in turn."""
    out = bytearray()
    for y in range(height):
        for plane in range(depth):
            for x in range(0, width, 8):
                byte = 0
                for i in range(8):
                    byte = byte << 1 | indices[y * width + x + i] >> plane & 1
                out.append(byte)
    return bytes(out)


def make_story():
    """
    The pictures of the story, 320x144 with 32 colours each, colour 0 black. The
    game takes them packed (.pk), the .png is there to look at.
    """
    for number, source in enumerate(STORY_PICTURES, 1):
        picture = Image.open(STORY / (source + ".png"))
        assert picture.mode == "P" and picture.size == (320, 144)
        flat = picture.getpalette()[:96]
        colors = [tuple(flat[i:i + 3]) for i in range(0, len(flat), 3)]
        colors += [(0, 0, 0)] * (32 - len(colors))
        assert colors[0] == (0, 0, 0), "colour 0 is also the border"
        picture.convert("RGB").save(RES / ("story%d.png" % number))
        indices = picture.tobytes()
        (RES / ("story%d.pk" % number)).write_bytes(pack_story(planar(indices, 320, 144, 5)))
        write_gpl("story%d" % number, [r << 16 | g << 8 | b for r, g, b in colors])


if __name__ == "__main__":
    RES.mkdir(exist_ok=True)
    make_tiles()
    make_looks()
    drone_colors = make_drones()
    make_hud(drone_colors)
    make_bosses(drone_colors)
    copy_mech()
    make_picture(TITLE / "final.png", "title")
    make_picture(GAMEOVER / "b.png", "gameover")
    make_story()
