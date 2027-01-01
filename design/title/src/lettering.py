"""Hand-built title and small pixel lettering (own designs, no font files)."""
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

H = 30
# Title glyphs: (width, outline polygon, holes) on a 30 px high grid.
GLYPHS = {
    "F": (21, [(3, 0), (21, 0), (19, 7), (7, 7), (7, 12), (17, 12), (16, 18), (7, 18), (7, 27), (4, 30), (0, 30), (0, 3)], []),
    "I": (8, [(2, 0), (8, 0), (8, 27), (6, 30), (0, 30), (0, 3)], []),
    "R": (22, [(0, 0), (17, 0), (22, 5), (22, 13), (18, 17), (22, 23), (22, 30), (15, 30), (15, 24), (11, 19), (7, 19), (7, 30), (0, 30)],
          [[(7, 6), (14, 6), (15, 7), (15, 12), (14, 13), (7, 13)]]),
    "S": (22, [(5, 0), (22, 0), (20, 6), (8, 6), (7, 7), (7, 11), (8, 12), (18, 12), (22, 16), (22, 25), (17, 30), (0, 30), (2, 24),
               (14, 24), (15, 23), (15, 19), (14, 18), (4, 18), (0, 14), (0, 5)], []),
    "T": (22, [(0, 0), (22, 0), (22, 3), (19, 7), (15, 7), (15, 27), (12, 30), (7, 30), (7, 7), (3, 7), (0, 3)], []),
    "D": (22, [(0, 0), (15, 0), (22, 7), (22, 23), (15, 30), (0, 30)],
          [[(7, 6), (13, 6), (15, 8), (15, 22), (13, 24), (7, 24)]]),
    "E": (20, [(3, 0), (20, 0), (18, 6), (7, 6), (7, 12), (16, 12), (15, 18), (7, 18), (7, 24), (18, 24), (20, 30), (0, 30), (0, 3)], []),
    "C": (21, [(6, 0), (21, 0), (19, 6), (9, 6), (7, 8), (7, 22), (9, 24), (19, 24), (21, 30), (6, 30), (0, 24), (0, 6)], []),
    "N": (22, [(0, 0), (7, 0), (15, 15), (15, 0), (22, 0), (22, 30), (15, 30), (7, 15), (7, 30), (0, 30)], []),
}
GAP, SPACE = 3, 12

SMALL = {
    "A": ["01110", "10001", "10001", "11111", "10001", "10001", "10001"],
    "D": ["11110", "10001", "10001", "10001", "10001", "10001", "11110"],
    "E": ["11111", "10000", "10000", "11110", "10000", "10000", "11111"],
    "F": ["11111", "10000", "10000", "11110", "10000", "10000", "10000"],
    "G": ["01110", "10001", "10000", "10111", "10001", "10001", "01111"],
    "I": ["111", "010", "010", "010", "010", "010", "111"],
    "L": ["10000", "10000", "10000", "10000", "10000", "10000", "11111"],
    "N": ["10001", "11001", "11001", "10101", "10011", "10011", "10001"],
    "O": ["01110", "10001", "10001", "10001", "10001", "10001", "01110"],
    "P": ["11110", "10001", "10001", "11110", "10000", "10000", "10000"],
    "R": ["11110", "10001", "10001", "11110", "10100", "10010", "10001"],
    "S": ["01111", "10000", "10000", "01110", "00001", "00001", "11110"],
}


def title_mask(text):
    width = sum(SPACE if c == " " else GLYPHS[c][0] + GAP for c in text) - GAP
    k = 8
    im = Image.new("L", (width * k, H * k), 0)
    d = ImageDraw.Draw(im)
    x = 0
    for c in text:
        if c == " ":
            x += SPACE
            continue
        w, outline, holes = GLYPHS[c]
        d.polygon([((x + px) * k, py * k) for px, py in outline], fill=255)
        for h in holes:
            d.polygon([((x + px) * k, py * k) for px, py in h], fill=0)
        x += w + GAP
    a = np.asarray(im.resize((width, H), Image.BOX), dtype=float) / 255
    return a >= 0.5


def shift(m, dx, dy):
    out = np.zeros_like(m)
    h, w = m.shape
    out[max(dy, 0):h + min(dy, 0), max(dx, 0):w + min(dx, 0)] = \
        m[max(-dy, 0):h + min(-dy, 0), max(-dx, 0):w + min(-dx, 0)]
    return out


def dilate(m):
    out = m.copy()
    for dx in (-1, 0, 1):
        for dy in (-1, 0, 1):
            out |= shift(m, dx, dy)
    return out


def ramp(stops, n):
    ys = np.arange(n)
    pos = [s[0] for s in stops]
    return np.stack([np.interp(ys, pos, [s[1][i] for s in stops]) for i in range(3)], axis=1)


def draw_title(img, y, text="FIRST DESCENT", glow=(40, 130, 255)):
    """img: float RGB array 256x320x3 (0..255); modified in place."""
    mask = title_mask(text)
    full = np.zeros(img.shape[:2], bool)
    x = (img.shape[1] - mask.shape[1]) // 2
    full[y:y + H, x:x + mask.shape[1]] = mask

    # dark backing and coloured halo
    hal = Image.fromarray((dilate(dilate(full)) * 255).astype(np.uint8))
    wide = np.asarray(hal.filter(ImageFilter.GaussianBlur(5)), float)[..., None] / 255
    img *= 1 - 0.38 * wide
    near = np.asarray(hal.filter(ImageFilter.GaussianBlur(2.2)), float)[..., None] / 255
    img += near * np.array(glow) * 0.75
    np.clip(img, 0, 255, out=img)
    img[shift(dilate(full), 2, 2)] *= 0.25
    img[dilate(full)] = (6, 8, 22)

    # chrome: ice sky above the horizon, warm ember reflection below
    col = ramp([(0, (255, 255, 255)), (4, (214, 240, 255)), (9, (128, 190, 250)), (13, (60, 102, 200)),
                (15, (26, 40, 104)), (16, (255, 244, 214)), (19, (255, 196, 96)), (23, (206, 116, 52)),
                (26, (128, 66, 60)), (29, (214, 158, 120))], H)
    face = np.zeros_like(img)
    face[y:y + H] = col[:, None, :]
    img[full] = face[full]
    top = full & ~shift(full, 0, 1)
    left = full & ~shift(full, 1, 0)
    bottom = full & ~shift(full, 0, -1)
    right = full & ~shift(full, -1, 0)
    img[left] = img[left] * 0.45 + np.array((255, 255, 255)) * 0.55
    img[right] = img[right] * 0.58
    img[bottom] = img[bottom] * 0.55
    img[top] = (255, 255, 255)
    # two specular glints
    for gx, gy in ((x + 3, y), (x + mask.shape[1] - 46, y)):
        for d in range(-4, 5):
            f = (1 - abs(d) / 5.0)
            for py, px in ((gy, gx + d), (gy + d, gx)):
                img[py, px] = img[py, px] * (1 - f) + 255 * f


def small_mask(text, bold, tracking):
    cols = []
    for c in text:
        if c == " ":
            cols.append(np.zeros((7, 4), bool))
            continue
        g = np.array([[ch == "1" for ch in row] for row in SMALL[c]])
        if bold:
            g = np.pad(g, ((0, 0), (0, 1)))
            g = g | shift(g, 1, 0)
        cols.append(g)
        cols.append(np.zeros((7, tracking), bool))
    return np.concatenate(cols[:-1], axis=1)


def draw_small(img, y, text, top, bottom, bold=False, tracking=2):
    mask = small_mask(text, bold, tracking)
    full = np.zeros(img.shape[:2], bool)
    x = (img.shape[1] - mask.shape[1]) // 2
    full[y:y + 7, x:x + mask.shape[1]] = mask
    halo = Image.fromarray((dilate(dilate(full)) * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(3))
    img *= 1 - 0.55 * np.asarray(halo, float)[..., None] / 255
    img[dilate(full)] *= 0.3
    col = ramp([(0, top), (6, bottom)], 7)
    face = np.zeros_like(img)
    face[y:y + 7] = col[:, None, :]
    img[full] = face[full]
