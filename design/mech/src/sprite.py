"""Turns the renders into 32x32 sprites with 15 colours, in the format of res/module.png.

Usage: sprite.py RENDER_DIR OUTPUT_DIR ELEVATION...
Writes mech_<elevation>.png (idle, thrust and three explosion frames below each
other), mech.gpl and a preview. The explosion comes from the current module.png.
"""
import pathlib
import sys

from PIL import Image, ImageEnhance

REPO = pathlib.Path(__file__).resolve().parents[3]
SIZE = 32
KEY = (255, 0, 255)
# 1-4, 8, 12, 13 and 15 keep their meaning for the explosion. 5-6 and 9-10 belong to
# the shots, which can reach no other colours: see MODULE_COLORS in tools/gen_art.py.
PALETTE = [
    KEY, (14, 18, 34), (78, 82, 98), (140, 146, 162), (208, 216, 228), (119, 238, 238),
    (255, 255, 255), (38, 60, 104), (255, 153, 34), (119, 238, 238), (255, 255, 255),
    (62, 104, 168), (136, 68, 34), (255, 212, 48), (112, 170, 228), (255, 255, 204),
]
OUTLINE, ORANGE, YELLOW, CREAM, WHITE = 1, 8, 13, 15, 6
BODY = [1, 2, 3, 4, 7, 11, 14]


def nearest(color, choice):
    weights = (3, 4, 2)
    return min(choice, key=lambda i: sum(w * (a - b) ** 2 for w, a, b in zip(weights, color, PALETTE[i])))


def body(path, width=30, top=1):
    """The left half is mirrored: at this size symmetry reads better than shading."""
    img = Image.open(path).convert("RGBA")
    img = img.crop(img.getchannel("A").point(lambda a: 255 * (a > 40)).getbbox())
    height = round(img.height * width / img.width)
    alpha = img.getchannel("A").resize((width, height), Image.BOX)
    rgb = Image.new("RGB", img.size, (30, 40, 60))
    rgb.paste(img, mask=img.getchannel("A"))
    eyes = rgb.copy().convert("RGB").resize((width, height), Image.BOX)
    rgb = rgb.resize((width, height), Image.LANCZOS)
    rgb = ImageEnhance.Contrast(ImageEnhance.Brightness(rgb).enhance(1.12)).enhance(1.45)
    out = [[0] * SIZE for _ in range(SIZE)]
    for y in range(height):
        for x in range(width // 2):
            if alpha.getpixel((x, y)) < 120 or y + top >= SIZE:
                continue
            r, g, b = eyes.getpixel((x, y))
            is_eye = r > 120 and r > b * 1.5
            color = (YELLOW if g > 130 else ORANGE) if is_eye else nearest(rgb.getpixel((x, y)), BODY)
            for column in (x + 1, SIZE - 2 - x):
                out[y + top][column] = color
    return out


def outline(sprite):
    """Dark edge, so that the mech stands out against the bright walls."""
    result = [row[:] for row in sprite]
    for y in range(SIZE):
        for x in range(SIZE):
            if sprite[y][x]:
                continue
            around = [(x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1)]
            if any(0 <= i < SIZE and 0 <= j < SIZE and sprite[j][i] for i, j in around):
                result[y][x] = OUTLINE
    return result


def flames(sprite, nozzles, length):
    """nozzles = (left column, row, width) in the left half; mirrored."""
    result = [row[:] for row in sprite]
    for left, row, width in nozzles:
        for i in range(length):
            shrink = i * width // (2 * length)
            for x in range(left + shrink, left + width - shrink):
                edge = x in (left + shrink, left + width - shrink - 1)
                heat = i / length
                color = CREAM if heat < 0.4 and not edge else YELLOW if heat < 0.7 and not edge else ORANGE
                if row + i < SIZE:
                    result[row + i][x] = result[row + i][SIZE - 1 - x] = color
    return result


def touch_up(sprite, glass):
    """Larger eyes, the mark of this mech, and a dark cockpit. glass = (x, y0, y1), to the middle."""
    result = [row[:] for row in sprite]
    eyes = [(x, y) for y in range(SIZE) for x in range(SIZE // 2) if sprite[y][x] in (YELLOW, ORANGE)]
    x0, y0 = min(x for x, _ in eyes) - 1, min(y for _, y in eyes)
    for y in range(3):
        for x in range(3):
            color = CREAM if (x, y) == (1, 1) else YELLOW if 1 in (x, y) else ORANGE
            result[y0 + y][x0 + x] = result[y0 + y][SIZE - 1 - x0 - x] = color
    left, top, bottom = glass
    for y in range(top, bottom + 1):
        for x in range(left, SIZE // 2):
            color = 14 if y == top and x > left else 7 if y < (top + bottom) // 2 + 1 else OUTLINE
            result[y][x] = result[y][SIZE - 1 - x] = color
    return result


GLASS = {90: (13, 5, 11), 60: (13, 4, 8)}
NOZZLES = {90: [(9, 26, 4)], 60: [(10, 24, 4)]}

renders, target = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2])
target.mkdir(exist_ok=True)
module = Image.open(REPO / "res/module.png").convert("RGB")
sheets = []
for elevation in map(int, sys.argv[3:]):
    base = outline(touch_up(body(renders / f"mech_{elevation}.png"), GLASS[elevation]))
    frames = [flames(base, NOZZLES[elevation], 2), flames(base, NOZZLES[elevation], 7)]
    sheet = Image.new("RGB", (SIZE, SIZE * 5), KEY)
    for n, frame in enumerate(frames):
        for y in range(SIZE):
            for x in range(SIZE):
                sheet.putpixel((x, n * SIZE + y), PALETTE[frame[y][x]])
    for y in range(2 * SIZE, 5 * SIZE):
        for x in range(SIZE):
            color = module.getpixel((x, y))
            sheet.putpixel((x, y), KEY if color == KEY else PALETTE[nearest(color, range(1, 16))])
    sheet.save(target / f"mech_{elevation}.png")
    sheets.append(sheet)
lines = ["GIMP Palette", "Name: module", "#"] + ["%3d %3d %3d\tc%d" % (*c, i) for i, c in enumerate(PALETTE)]
(target / "mech.gpl").write_text("\n".join(lines) + "\n")

sheets.insert(0, module)
preview = Image.new("RGB", (SIZE * 2 * len(sheets) + 8 * len(sheets), SIZE + 8), (0, 17, 51))
for n, sheet in enumerate(sheets):
    for f in range(2):
        cell = sheet.crop((0, f * SIZE, SIZE, (f + 1) * SIZE))
        mask = Image.new("L", cell.size)
        mask.putdata([0 if p == KEY else 255 for p in cell.getdata()])
        preview.paste(cell, (4 + n * (2 * SIZE + 8) + f * (SIZE + 2), 4), mask)
preview.resize((preview.width * 6, preview.height * 6), Image.NEAREST).save(target / "preview.png")
