"""GAME OVER in the title's metallic lettering (colder, red below the horizon), the fixed
palette entries and the sample texts that the game draws itself."""
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

import lettering as L

# title glyphs that FIRST DESCENT did not need, on the same 30 px grid
GLYPHS = dict(L.GLYPHS)
GLYPHS.update({
    "G": (22, [(6, 0), (22, 0), (20, 6), (9, 6), (7, 8), (7, 22), (9, 24), (15, 24), (15, 19), (11, 19), (11, 13),
               (22, 13), (22, 30), (6, 30), (0, 24), (0, 6)], []),
    "A": (22, [(6, 0), (16, 0), (22, 6), (22, 30), (15, 30), (15, 21), (7, 21), (7, 30), (0, 30), (0, 6)],
          [[(9, 6), (13, 6), (15, 8), (15, 15), (7, 15), (7, 8)]]),
    "M": (26, [(0, 0), (7, 0), (13, 9), (19, 0), (26, 0), (26, 30), (19, 30), (19, 12), (15, 18), (11, 18), (7, 12),
               (7, 30), (0, 30)], []),
    "O": (22, [(6, 0), (16, 0), (22, 6), (22, 24), (16, 30), (6, 30), (0, 24), (0, 6)],
          [[(9, 6), (13, 6), (15, 8), (15, 22), (13, 24), (9, 24), (7, 22), (7, 8)]]),
    "V": (22, [(0, 0), (7, 0), (7, 17), (11, 23), (15, 17), (15, 0), (22, 0), (22, 20), (15, 30), (7, 30), (0, 20)], []),
})
SCALE, GAP, SPACE = 1.3, 3, 13
TH = int(round(30 * SCALE))


def title_mask(text):
    width = sum(SPACE if c == " " else GLYPHS[c][0] + GAP for c in text) - GAP
    k = 8 * SCALE
    size = (int(round(width * SCALE)), TH)
    im = Image.new("L", (size[0] * 8, size[1] * 8), 0)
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
    return np.asarray(im.resize(size, Image.BOX), float) / 255 >= 0.5


def draw_game_over(img, y):
    mask = title_mask("GAME OVER")
    full = np.zeros(img.shape[:2], bool)
    x = (img.shape[1] - mask.shape[1]) // 2
    full[y:y + TH, x:x + mask.shape[1]] = mask

    hal = Image.fromarray((L.dilate(L.dilate(full)) * 255).astype(np.uint8))
    wide = np.asarray(hal.filter(ImageFilter.GaussianBlur(6)), float)[..., None] / 255
    img *= 1 - 0.45 * wide
    near = np.asarray(hal.filter(ImageFilter.GaussianBlur(2.4)), float)[..., None] / 255
    img += near * np.array((190, 36, 62)) * 0.62
    np.clip(img, 0, 255, out=img)
    img[L.shift(L.dilate(full), 2, 3)] *= 0.25
    img[L.dilate(full)] = (10, 6, 20)

    stops = [(0, (255, 255, 255)), (4, (226, 236, 255)), (9, (156, 168, 226)), (13, (92, 72, 150)),
             (15, (46, 16, 52)), (16, (255, 222, 214)), (19, (252, 122, 100)), (23, (202, 42, 48)),
             (26, (122, 18, 42)), (29, (220, 110, 108))]
    col = L.ramp([(p * (TH - 1) / 29, c) for p, c in stops], TH)
    face = np.zeros_like(img)
    face[y:y + TH] = col[:, None, :]
    img[full] = face[full]
    top = full & ~L.shift(full, 0, 1)
    left = full & ~L.shift(full, 1, 0)
    bottom = full & ~L.shift(full, 0, -1)
    right = full & ~L.shift(full, -1, 0)
    img[left] = img[left] * 0.45 + 255 * 0.55
    img[right] = img[right] * 0.58
    img[bottom] = img[bottom] * 0.55
    img[top] = (255, 255, 255)
    for gx, gy in ((x + 5, y), (x + mask.shape[1] - 20, y)):
        for d in range(-4, 5):
            f = 1 - abs(d) / 5.0
            for py, px in ((gy, gx + d), (gy + d, gx)):
                img[py, px] = img[py, px] * (1 - f) + 255 * f


# ------------------------------------------------------- palette and sample text
TEXT_RAMP = [tuple(int(v) for v in np.round(r)) for r in L.ramp([(0, (170, 196, 232)), (6, (96, 122, 170))], 7)]
# 0 black/transparent, 1 outline, 2-8 PRESS FIRE (same indices and colours as in the title),
# 9 white, 10 pale cyan, 11 gold, 12 deep gold
FIXED = [(0, 0, 0), (6, 8, 22)] + TEXT_RAMP + [(255, 255, 255), (170, 232, 255), (255, 212, 100), (212, 138, 56)]
OUTLINE, WHITE, CYAN, GOLD, AMBER = 1, 9, 10, 11, 12

FONT = dict(L.SMALL)
FONT.update({
    "B": ["11110", "10001", "10001", "11110", "10001", "10001", "11110"],
    "C": ["01110", "10001", "10000", "10000", "10000", "10001", "01110"],
    "T": ["11111", "00100", "00100", "00100", "00100", "00100", "00100"],
    "0": ["01110", "10001", "10011", "10101", "11001", "10001", "01110"],
    "1": ["00100", "01100", "00100", "00100", "00100", "00100", "01110"],
    "2": ["01110", "10001", "00001", "00110", "01000", "10000", "11111"],
    "3": ["11110", "00001", "00001", "01110", "00001", "00001", "11110"],
    "4": ["00010", "00110", "01010", "10010", "11111", "00010", "00010"],
    "5": ["11111", "10000", "11110", "00001", "00001", "10001", "01110"],
    "6": ["00110", "01000", "10000", "11110", "10001", "10001", "01110"],
    "7": ["11111", "00001", "00010", "00100", "01000", "01000", "01000"],
    "8": ["01110", "10001", "10001", "01110", "10001", "10001", "01110"],
    "9": ["01110", "10001", "10001", "01111", "00001", "00010", "01100"],
})


def line_mask(text):
    """Bold 6x7 glyphs on an 8 px pitch, like an ordinary Amiga 8x8 font."""
    m = np.zeros((9, 8 * len(text)), bool)
    for i, ch in enumerate(text):
        if ch == " ":
            continue
        g = np.array([[c == "1" for c in row] for row in FONT[ch]])
        g = np.pad(g, ((0, 0), (0, 1)))
        g |= L.shift(g, 1, 0)
        m[1:8, i * 8 + 1:i * 8 + 1 + g.shape[1]] = g
    return m


def stamp_line(idx, y, label, value, colours):
    """12-character cell grid, x = 112; returns the rectangle (x, y, w, h)."""
    text = f"{label:<6}{value}"
    face = line_mask(text)
    x = 160 - face.shape[1] // 2
    area = idx[y - 1:y + 8, x:x + face.shape[1]]
    area[L.dilate(face)] = OUTLINE
    for col, sel in ((colours[0], slice(0, 48)), (colours[1], slice(48, None))):
        part = np.zeros_like(face)
        part[:, sel] = face[:, sel]
        area[part] = col
    return x, y, face.shape[1], 7
