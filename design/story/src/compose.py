"""Composite the story renders, paint light effects, drones and the wreck of BULWARK, and
convert to 320x144 indexed PNGs of at most 32 colours.

Usage (after src/render.sh): python3 -B src/compose.py <render_dir> <out_dir> [1a 1b ...]

Writes <n>.png, <n>_3x.png, reports the zlib size of the interleaved 5 bitplane data and,
when all eight exist, sheet.png with the captions of issue #14. No text in the pictures.
"""
import importlib.util
import json
import os
import sys
import zlib

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
DESIGN = os.path.join(HERE, "..", "..")
sys.path.append(os.path.join(DESIGN, "title", "src"))      # lettering, imported by the title's compose
sys.path.append(os.path.join(DESIGN, "boss", "src"))

spec = importlib.util.spec_from_file_location("title_compose", os.path.join(DESIGN, "title", "src", "compose.py"))
c = importlib.util.module_from_spec(spec)
spec.loader.exec_module(c)
import boss_a
from lib import PAL as BOSS_PAL

# the title's helpers work on module globals: switch them to 320x144
W, H, K = 320, 144, 4
BW, BH = W * K, H * K
c.W, c.H, c.BW, c.BH = W, H, BW, BH
c.YY, c.XX = np.mgrid[0:BH, 0:BW].astype(np.float32)
XX, YY = c.XX, c.YY
yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
RENDER, OUT = sys.argv[1], sys.argv[2]
NAMES = "1a 1b 2a 2b 3a 3b 4a 4b".split()
LIMIT = 15000


def col(*v):
    return np.array(v, np.float32)


def paint(img, mask, colour, alpha=1.0):
    a = (np.clip(mask, 0, 1) * alpha)[..., None]
    return img * (1 - a) + col(*colour) * a


def solid(*v):
    img = np.zeros((BH, BW, 3), np.float32)
    img[:] = v
    return img


def stars(small, free, seed, count):
    """Single pixel stars at final resolution where `free` (0..1) allows."""
    rng = np.random.default_rng(seed)
    for i in range(count):
        x, y = rng.integers(1, W - 1), rng.integers(1, H - 1)
        if free[y, x] < 0.5:
            continue
        f = rng.uniform(0.25, 1.0) ** 1.6
        tint = col(255, 214, 170) if rng.random() < 0.18 else col(190, 220, 255)
        small[y, x] = np.maximum(small[y, x], tint * f)
        if i % 37 == 0:
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                small[y + dy, x + dx] = np.maximum(small[y + dy, x + dx], tint * 0.35)
    return small


def dot(small, x, y, colour, halo=0.0, radius=3.0, w=1):
    x, y = int(round(x)), int(round(y))
    if not (0 <= x < W - w and 0 <= y < H):
        return small
    if halo:
        d = (xx - x - (w - 1) / 2) ** 2 + (yy - y) ** 2
        small = c.screen(small, np.exp(-d / radius)[..., None] * col(*colour) * halo)
    small[y, x:x + w] = colour
    return small


# ------------------------------------------------------------------ pixel sprites of the game
def load_drones():
    """The Collector and the Dark Drone exactly as in design/enemies/b.png."""
    im = Image.open(os.path.join(DESIGN, "enemies", "b.png"))
    idx = np.asarray(im)
    pal = np.array(im.getpalette()[:48], np.float32).reshape(-1, 3)
    return {"c": idx[0:28, :32], "d": idx[3 * 28:4 * 28, :32]}, pal


DRONES, DPAL = load_drones()
LAMPS = (9, 10, 15)                                   # red, yellow, amber of the drones


def upscale(idx, scale):
    """Smooth enlargement of an indexed sprite: every colour is resized as a mask, the
    strongest one wins, so outlines stay clean instead of blocky."""
    h, w = idx.shape
    size = (max(1, int(round(w * scale))), max(1, int(round(h * scale))))
    pad = np.pad(idx, 1)
    used = np.unique(pad)
    big = []
    for i in used:
        m = Image.fromarray(((pad == i) * 255).astype(np.uint8))
        m = m.resize((int(round((w + 2) * scale)), int(round((h + 2) * scale))), Image.BICUBIC)
        big.append(np.asarray(m, np.float32))
    out = used[np.argmax(np.stack(big), axis=0)]
    o = int(round(scale))
    return out[o:o + size[1], o:o + size[0]]


def blit(small, layer_rgb, mask, x, y):
    """Alpha blend a patch centred at (x, y)."""
    h, w = mask.shape
    x0, y0 = int(x - w / 2), int(y - h / 2)
    sx, sy = max(0, -x0), max(0, -y0)
    ex, ey = min(w, W - x0), min(h, H - y0)
    if ex <= sx or ey <= sy:
        return small
    area = small[y0 + sy:y0 + ey, x0 + sx:x0 + ex]
    a = mask[sy:ey, sx:ex, None]
    area[:] = area * (1 - a) + layer_rgb[sy:ey, sx:ex] * a
    return small


# The large drones of 2a and 2b, drawn anew at the resolution of the picture: the shapes
# of the sprites of design/enemies/b.png as outlines in their 32x28 frame, in their
# colours. Only the left half is given, each shape is mirrored. A shape: colour, points.
def ellipse(cx, cy, rx, ry, a0=0, a1=360):
    return [(cx + rx * np.cos(np.radians(a)), cy + ry * np.sin(np.radians(a))) for a in range(a0, a1 + 1, 6)]


g, G, Hi, Wh, m, Mr, N, S, r, y, K, P, s_, o = 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 15
SHAPES = {
    # the Collector: a green dome split by a seam, the amber visor, two grabbing claws
    "c": [
        # claw: a joint at the shoulder, a bent arm, a pointed tip
        (K, [(8.6, 8.6), (5, 9), (2, 12.5), (1.8, 20), (3.8, 23), (7.5, 25.4), (10.2, 24.6), (10, 21.6),
             (7.4, 20.6), (6.4, 17.5), (7.4, 14), (10, 13)]),
        (S, [(8.2, 9.4), (5.4, 9.8), (3, 13), (2.8, 19.6), (4.6, 22.4), (7.7, 24.4), (9.2, 23.9), (9, 22.4),
             (6.6, 21.4), (5.3, 18), (6.2, 13.6), (9, 12)]),
        (P, [(5.4, 10), (3.2, 13.2), (3, 19.4), (4.6, 22), (5, 20.6), (3.9, 18.6), (4.1, 13.8), (6.4, 10.6)]),
        (s_, [(5.4, 14), (6.6, 13.2), (5.6, 16.6), (6.4, 20.8), (5.4, 20), (4.8, 17)]),
        (s_, ellipse(5.2, 13.6, 1.7, 1.7)), (S, ellipse(5.0, 13.4, 1.0, 1.0)),
        # the shell
        (K, ellipse(16, 12, 11.3, 10.2)),
        (S, ellipse(16, 12, 10.4, 9.3)),
        (s_, ellipse(16, 12.6, 9.6, 8.6)),
        (g, ellipse(16, 11.4, 9.4, 8.4)),
        (G, ellipse(15.2, 10.2, 8.2, 6.9)),
        (Hi, [(15, 3.1), (11.6, 3.6), (8.8, 5.6), (7.3, 8.6), (9.4, 8.2), (11.4, 6.2), (14, 5)]),
        (Wh, [(13.6, 3.9), (11.4, 4.4), (9.6, 6), (10.6, 6.5), (12.4, 5.2), (13.8, 4.9)]),
        # the seam
        (s_, [(14.7, 2.6), (16, 2.5), (16, 21.4), (14.9, 21.3)]),
        (K, [(15.65, 2.6), (16, 2.5), (16, 9), (15.65, 9)]),
        # the visor
        (K, [(16, 9.6), (10, 9.6), (8.4, 10.8), (8.4, 14), (10, 15.4), (16, 15.4)]),
        (o, [(16, 10.4), (10.4, 10.4), (9.4, 11.4), (9.4, 13.4), (10.6, 14.3), (16, 14.3)]),
        (y, [(16, 11.6), (12, 11.6), (11, 13), (12.4, 14.3), (16, 14.3)]),
        (Wh, [(16, 11.7), (14.4, 11.7), (14.6, 13), (16, 13)]),
        # jaw plate and lamp
        (K, [(16, 16.4), (13, 16.6), (11, 17.6), (12.6, 20.6), (16, 21.8)]),
        (S, [(16, 17.2), (13.4, 17.4), (12, 18), (13.2, 20), (16, 20.8)]),
        (y, [(16, 18.2), (14.7, 18.4), (14.9, 19.8), (16, 20)]),
    ],
    # the Dark Drone: horns, a pointed crown, slanting eyes, blade wings, two fangs
    "d": [
        # blade wing with the horn
        (K, [(3.8, 2), (6.6, 2), (8, 4.6), (8.6, 10), (11, 12), (10, 17), (5.4, 15), (3.6, 18.6), (2, 17),
             (2, 12), (5, 9), (4.4, 6)]),
        (Mr, [(4.6, 2.8), (6, 2.8), (7.2, 5), (7.8, 10.4), (10.2, 12.6), (9.4, 15.8), (5.2, 14), (3.4, 17.4),
              (2.8, 16.4), (2.8, 12.4), (5.9, 9.4), (5.2, 6)]),
        (N, [(4.6, 2.8), (6, 2.8), (7.2, 5), (7.4, 8.4), (3, 13.6), (3, 12.4), (5.9, 9.4), (5.2, 6)]),
        (m, [(6.2, 13.2), (10, 14.4), (9.4, 15.8), (5.2, 14), (3.4, 17.4), (3.2, 15.4), (5, 13.2)]),
        # fang
        (K, [(8, 15), (13.4, 15), (13, 21), (12, 24.4), (11, 26), (9.2, 25), (8, 22)]),
        (Mr, [(9, 15), (12.6, 15), (12.1, 20.8), (11.2, 23.8), (10.6, 25), (9.8, 24.4), (9, 22)]),
        (N, [(9, 15.4), (10.4, 15.4), (10, 22.4), (9, 22)]),
        (Wh, [(9.4, 22.8), (10.8, 22.8), (11, 24), (10.6, 25), (9.8, 24.4)]),
        # the head
        (K, [(16, 2.8), (10.4, 2.9), (10, 4.4), (7.4, 6.4), (7.4, 12), (9, 16), (16, 17)]),
        (Mr, [(16, 3.8), (10.9, 3.8), (10.6, 5), (8.4, 7), (8.4, 11.8), (9.8, 15.2), (16, 16)]),
        (N, [(16, 3.8), (10.9, 3.8), (10.6, 5), (8.4, 7), (8.4, 8.6), (11.6, 5.8), (16, 5.6)]),
        (m, [(9, 8.4), (12, 9.6), (16, 11.6), (16, 16), (9.8, 15.2), (8.6, 12)]),
        (Mr, [(10, 13.4), (13, 14), (13.4, 15.6), (10.4, 15)]),
        # the seam down the face
        (s_, [(16, 4.6), (14.7, 4.8), (14.7, 9), (15.1, 16.6), (16, 17)]),
        (y, [(16, 6.2), (14.9, 6.4), (15.1, 7.8), (16, 8)]),
        (S, [(16, 13.6), (14.9, 13.8), (15, 15.8), (16, 16)]),
        # the eye, slanting down to the middle
        (K, [(8.8, 9.2), (11, 9.2), (14.6, 11.8), (14, 14), (10.4, 13.4), (8.6, 11)]),
        (r, [(9.4, 9.8), (10.8, 9.8), (14, 12.1), (13.6, 13.3), (10.8, 12.8), (9.3, 10.9)]),
        (o, [(10, 10.1), (10.9, 10.2), (13.4, 12), (13.1, 12.8), (11, 12.4), (9.9, 11)]),
        (y, [(10.6, 10.8), (12.8, 12), (12.5, 12.5), (11.2, 12.2)]),
        # the muzzle between the fangs
        (K, [(16, 16), (13.8, 16.4), (13.8, 20.6), (16, 22.4)]),
        (r, [(16, 16.8), (14.7, 17), (14.7, 20), (16, 21.2)]),
        (o, [(16, 17.6), (15.4, 17.8), (15.4, 19.4), (16, 20)]),
    ],
}


def redrawn(kind, scale, sub=8):
    """The drone as a 32x28 frame enlarged `scale` times, with one pixel detail."""
    w, h = int(round(32 * scale)), int(round(28 * scale))
    im = Image.new("L", (w * sub, h * sub), 0)
    d = ImageDraw.Draw(im)
    for colour, pts in SHAPES[kind]:
        for side in (pts, [(32 - x, py) for x, py in pts]):
            d.polygon([(x * scale * sub, py * scale * sub) for x, py in side], fill=colour)
    big = np.asarray(im)
    # every pixel takes the colour which covers most of it
    cover = np.stack([(big == i).reshape(h, sub, w, sub).mean((1, 3)) for i in range(16)])
    return cover.argmax(0).astype(np.uint8)


def drone(small, kind, x, y, scale, light, tint=(1.0, 1.0, 1.0), air=(0, 0, 0), fade=0.0,
          rim=(70, 130, 220), rim_a=0.75, glow=0.5):
    """light: how bright the body is; its lamps always shine at full strength."""
    idx = DRONES[kind] if scale == 1 else redrawn(kind, scale) if scale >= 2 else upscale(DRONES[kind], scale)
    body = idx > 0
    lamp = np.isin(idx, LAMPS)
    rgb = DPAL[idx] * light * col(*tint)
    rgb = rgb * (1 - fade) + col(*air) * fade
    if rim_a:
        edge = body & ~np.roll(body, 1, axis=0)
        inner = edge | (body & ~np.roll(body, 2, axis=0) & (idx != 11))
        rgb[inner] = rgb[inner] * (1 - rim_a) + col(*rim) * rim_a
    rgb[lamp] = DPAL[idx][lamp] * (1 - fade * 0.4) + col(*air) * fade * 0.4
    small = blit(small, rgb, body.astype(np.float32), x, y)
    if glow and lamp.any():
        h, w = idx.shape
        full = np.zeros((H, W, 3), np.float32)
        colour = np.where(lamp[..., None], DPAL[idx], 0)
        full = blit(full, colour, lamp.astype(np.float32), x, y)
        halo = c.blur(full, 1.2 + 1.4 * scale) * 2.6 + c.blur(full, 4 + 3 * scale) * 2.0
        small = c.screen(small, halo * glow)
    return small


def far_drone(small, x, y, kind, level):
    """A drone too far to be seen: only its lamps, in the shape the near ones have."""
    if kind == "c":
        colour = col(255, 166, 40) * level
        small = dot(small, x, y, colour, 0.35, 5, w=4)
        small = dot(small, x + 1, y, col(255, 236, 150) * level, w=2)
    else:
        colour = col(255, 90, 40) * level
        small = dot(small, x - 2, y - 1, colour, 0.3, 4)
        small = dot(small, x - 1, y, col(255, 200, 60) * level)
        small = dot(small, x + 2, y, col(255, 200, 60) * level)
        small = dot(small, x + 3, y - 1, colour, 0.3, 4)
    return small


# ------------------------------------------------------------------ the broken BULWARK
def wreck_pieces():
    """The damaged BULWARK of design/boss cut along jagged breaks."""
    f = boss_a.frame("damaged")
    h, w = f.shape
    pal = np.array(BOSS_PAL, np.float32)

    def cut(poly):
        m = Image.new("L", (w, h), 0)
        ImageDraw.Draw(m).polygon(poly, fill=1)
        return np.where(np.asarray(m) > 0, f, 0)

    left = cut([(0, 0), (52, 0), (46, 14), (56, 26), (44, 38), (53, 52), (42, 71), (0, 71)])
    right = cut([(127, 0), (76, 0), (84, 18), (72, 30), (86, 44), (74, 58), (82, 71), (127, 71)])
    mid = cut([(53, 0), (75, 0), (83, 18), (71, 30), (85, 44), (73, 58), (81, 71), (43, 71), (54, 52), (45, 38),
               (57, 26), (47, 14)])
    return {"left": left, "right": right, "mid": mid}, pal


def wreck(img, idx, pal, pos, scale, angle, light, rim, seed):
    """A piece on the 4x canvas: dark metal, lit from the glow behind it."""
    ys, xs = np.nonzero(idx)
    idx = idx[ys.min():ys.max() + 1, xs.min():xs.max() + 1]
    big = upscale(idx, scale * K)
    rgba = np.zeros(big.shape + (4,), np.uint8)
    rgba[..., :3] = pal[big]
    rgba[..., 3] = np.where(big > 0, 255, 0)
    im = Image.fromarray(rgba, "RGBA").rotate(angle, Image.BICUBIC, expand=True)
    full = Image.new("RGBA", (BW, BH))
    full.paste(im, (int(pos[0] * K - im.width / 2), int(pos[1] * K - im.height / 2)))
    a = np.asarray(full, np.float32)
    rgb, m = a[..., :3], a[..., 3] / 255
    soot = np.clip((c.value_noise(seed, 60) - 0.42) * 3, 0, 1)[..., None]
    rgb = rgb * col(0.62, 0.76, 1.05) * light * (1 - 0.6 * soot)
    shade = c.blur(m * 255, 20)[..., None] / 255
    img = img * (1 - 0.55 * shade * (1 - m[..., None]))
    img = img * (1 - m[..., None]) + rgb * m[..., None]
    edge = np.clip(m - np.roll(m, 9, axis=0), 0, 1)
    return paint(img, edge, rim, 0.85), m


def burst(img, pos, seed, count, reach, spread=(0, 360), fall=0.3):
    rng = np.random.default_rng(seed)
    pos = (pos[0] * K, pos[1] * K)
    layer = Image.new("RGB", (BW, BH), 0)
    d = ImageDraw.Draw(layer)
    for _ in range(count):
        a = np.radians(rng.uniform(*spread))
        r0, ln = rng.uniform(0.2, 0.8) * reach, rng.uniform(0.15, 0.4) * reach
        p = lambda r: (pos[0] + np.cos(a) * r, pos[1] + np.sin(a) * r + fall * (r / reach) ** 2 * reach)
        f = rng.uniform(0.6, 1.0)
        d.line([p(r0), p(r0 + ln)], fill=(int(255 * f), int(180 * f), int(66 * f)), width=6)
    a = np.asarray(layer, np.float32)
    img = c.screen(c.screen(img, a), c.blur(a, 8) * 1.2)
    img = c.glow(img, pos, reach * 0.5, reach * 0.4, (255, 120, 30), 0.5)
    return c.glow(img, pos, 10, 10, (255, 244, 200), 1.0)


# ------------------------------------------------------------------ pictures
def pic_1a(p):
    (cx, cy), r = p["planet"]
    d = np.sqrt((XX - cx) ** 2 + (YY - cy) ** 2) / r
    # which side of the disc the sun lights: upper right
    side = np.clip(((XX - cx) * 0.85 - (YY - cy) * 0.5) / (r * 1.0), -1, 1)
    lit = np.clip(side * 0.8 + 0.45, 0.06, 1)
    img = solid(0, 0, 0)
    img = c.glow(img, (cx + r * 0.8, cy - r * 0.6), r * 1.7, r * 1.3, (16, 34, 82), 0.8)
    atmo = np.exp(-(np.maximum(d - 1.0, 0) / 0.085) ** 1.2) * (d > 0.97)
    img = c.screen(img, (atmo * lit)[..., None] * col(70, 160, 255))
    body = c.load("1a_bg")
    rgb = c.curve(body[0], 1.05, 1.08, 2)
    img = c.over(img, (rgb, body[1]))
    limb = np.clip((d - 0.8) / 0.2, 0, 1) ** 2 * (d < 1.03)
    img = c.screen(img, (limb * lit)[..., None] * col(60, 140, 235) * 0.85)
    img = c.screen(img, c.blur(np.clip(img - 120, 0, 255) * 2.0, 10) * 0.6)
    moon = c.load("1a_bg")[1][..., 0]
    small = c.finish(img)
    free = (np.asarray(Image.fromarray(((d < 1.12) | (moon > 0.1)).astype(np.uint8) * 255)
                       .resize((W, H), Image.BOX)) < 10).astype(np.float32)
    small = stars(small, free, 5, 190)
    for x, y in p["sites"]:
        small = dot(small, x / K, y / K, (255, 190, 90), 0.5, 3)
    return small


def pic_1b(p):
    body = c.load("1b_bg")
    alpha = body[1][..., 0]
    top = np.where((alpha > 0.5).any(0), (alpha > 0.5).argmax(0), BH).astype(np.float32)
    above = np.maximum(top[None, :] - YY, 0)
    img = solid(0, 0, 0)
    img = c.screen(img, np.exp(-above / 34)[..., None] * col(30, 96, 190))
    img = c.screen(img, np.exp(-above / 7)[..., None] * col(120, 200, 255))
    rgb = c.curve(body[0], 1.04, 1.08, 2)
    img = c.over(img, (rgb, body[1]))
    below = np.maximum(YY - top[None, :], 0)
    img = c.screen(img, (np.exp(-below / 22) * alpha * 0.55)[..., None] * col(70, 150, 235))
    pit = p["pit"]
    img = c.glow(img, pit, 150, 70, (20, 90, 200), 0.25)
    img = c.glow(img, (pit[0], pit[1] - 70), 70, 150, (40, 130, 240), 0.22)
    img = c.screen(img, c.blur(np.clip(img - 125, 0, 255) * 1.8, 14) * 0.5)
    img = c.vignette(img, 0.4, 0.0, 0.4)
    small = c.finish(img)
    free = (np.asarray(Image.fromarray((above > 70).astype(np.uint8) * 255).resize((W, H), Image.BOX)) > 250)
    return stars(small, free.astype(np.float32), 9, 260)


def pic_2a(p):
    img = solid(1, 2, 7)
    bg = c.load("2a_bg")
    img = c.over(img, (c.curve(bg[0], 1.08, 0.95, 2), bg[1]))
    img = c.glow(img, (BW * 0.52, BH * 0.5), 260, 200, (10, 28, 66), 0.6)
    d = ((XX - BW / 2) / (BW * 0.55)) ** 2 + ((YY - BH / 2) / (BH * 0.62)) ** 2
    img = img * (1 - 0.7 * np.clip(d - 0.25, 0, 1))[..., None]
    small = c.finish(img)
    for x, y, k, f in ((150, 66, "d", .55), (173, 58, "c", .5), (186, 77, "d", .45), (134, 80, "c", .4),
                       (163, 90, "d", .6), (196, 55, "c", .35), (121, 57, "d", .4), (148, 45, "c", .45),
                       (214, 86, "d", .5), (104, 88, "c", .45)):
        small = far_drone(small, x, y, k, f + 0.2)
    for k, x, y, s, light in (("c", 112, 37, 1, .34), ("d", 210, 33, 1, .36), ("c", 225, 108, 1, .4),
                              ("d", 101, 112, 1, .4), ("c", 167, 119, 1, .36)):
        small = drone(small, k, x, y, s, light, (0.7, 0.85, 1.25), rim_a=0.6, glow=0.55)
    for k, x, y, s, light in (("d", 63, 66, 2, .72), ("c", 262, 68, 2, .72)):
        small = drone(small, k, x, y, s, light, (0.8, 0.9, 1.15), glow=0.45)
    small = drone(small, "d", 297, 141, 2.5, .42, (0.75, 0.85, 1.2), glow=0.4)
    return small


def pic_2b(p):
    deep = p["deep"]
    img = solid(120, 205, 255)
    bg = c.load("2b_bg")
    img = c.over(img, (c.curve(bg[0], 1.15, 1.0, 4), bg[1]))
    img = c.glow(img, deep, 270, 200, (30, 120, 215), 0.62)
    img = c.glow(img, deep, 120, 90, (170, 232, 255), 0.9)
    img = c.rays(img, deep, 120, 0.8, (110, 200, 255))
    img = c.haze(img, deep, 420, 260, (60, 150, 220), 0.22, 9)
    img = c.vignette(img, 0.72, 0.5, 0.5)
    small = c.finish(img)
    dx, dy = deep[0] / K, deep[1] / K
    rng = np.random.default_rng(4)
    # the far swarm: a spiral climbing out of the light
    for i in range(30):
        t = i / 29
        a = t * 13.0 + 0.6 + rng.uniform(-0.9, 0.9)
        r = 6 + t * 56 + rng.uniform(-13, 13)
        x, y = dx + np.cos(a) * r * 1.35, dy + np.sin(a) * r * 0.72
        kind = "cd"[int(rng.integers(2))]
        if t < 0.55:
            small = drone(small, kind, x, y, 0.28 + t * 0.4, 0.22, air=(60, 140, 220), fade=0.4 - t * 0.4,
                          rim_a=0, glow=0.5)
        else:
            small = drone(small, kind, x, y, 0.5 + (t - 0.55) * 0.5, 0.25, (0.6, 0.8, 1.3), rim_a=0.4, glow=0.45)
    for k, x, y, s, light in (("c", 79, 44, 1, .45), ("d", 241, 97, 1, .45), ("d", 215, 24, 1, .42),
                              ("c", 101, 113, 1, .45)):
        small = drone(small, k, x, y, s, light, (0.75, 0.85, 1.2), glow=0.55)
    for k, x, y, s, light in (("d", 45, 101, 2, .55), ("c", 276, 50, 2, .55)):
        small = drone(small, k, x, y, s, light, (0.8, 0.88, 1.15), rim=(110, 200, 255), glow=0.55)
    return small


def jets(img, p, mod, radius, length, halo, back_in_front=False):
    for i, (p0, p1, r) in enumerate(p["jets"]):
        if r >= 1 and not back_in_front:
            img = c.flame(img, p0, p1, radius * r, length * r, i)
    img = c.over(img, mod)
    for i, (p0, p1, r) in enumerate(p["jets"]):
        if r < 1:
            img = c.flame(img, p0, p1, radius * r * 1.25, length * r * 1.4, i)
        img = c.glow(img, p0, halo * r, halo * r * 0.8, (255, 170, 70), 0.6)
    return img


def pic_3a(p):
    deep = p["deep"]
    img = solid(110, 180, 240)
    bg = c.load("3a_bg")
    img = c.over(img, (c.curve(bg[0], 1.2, 1.06, 5), bg[1]))
    img = c.glow(img, deep, 200, 150, (30, 110, 200), 0.4)
    img = c.glow(img, deep, 80, 60, (190, 232, 255), 0.75)
    img = c.rays(img, deep, 150, 0.6, (130, 210, 255))
    img = c.haze(img, deep, 420, 300, (80, 170, 230), 0.2, 9)
    mod = c.load("3a_mod")
    shade = c.blur(mod[1][..., 0] * 255, 22)[..., None] / 255
    img = img * (1 - 0.62 * shade)
    centre = p["centre"]
    # the exhaust it leaves behind on the way down
    for i, (p0, p1, r) in enumerate(p["jets"]):
        if r >= 1:
            up = (p0[0] - (deep[0] - p0[0]) * 1.2, p0[1] - (deep[1] - p0[1]) * 1.2 - 160)
            img = img * 0.45 + c.flame(img, p0, up, 9, 230, 20 + i) * 0.55
    img = jets(img, p, (c.curve(mod[0], 1.2, 1.08), mod[1]), 20, 130, 24)
    img = c.sparks(img, 8, 16, (centre[0] - 90, centre[1] - 230, centre[0] + 60, centre[1] - 100),
                   (-0.08, -1.0), 24, (230, 140, 60), 1.8)
    img = c.vignette(img, 0.66, 0.4, 0.45)
    small = c.finish(img)
    return c.eyes(small, p["lamps"], 1.3, 2.2)


def pic_3b(p):
    top = p["top"]
    img = solid(160, 215, 255)
    bg = c.load("3b_bg")
    img = c.over(img, (c.curve(bg[0], 1.25, 1.0, 5), bg[1]))
    img = c.glow(img, top, 150, 125, (40, 120, 210), 0.35)
    img = c.glow(img, top, 70, 58, (210, 236, 255), 0.6)
    img = c.rays(img, top, 160, 0.6, (150, 212, 255))
    mod = c.load("3b_mod")
    shade = c.blur(mod[1][..., 0] * 255, 18)[..., None] / 255
    img = img * (1 - 0.4 * shade)
    img = jets(img, p, (c.curve(mod[0], 1.55, 0.98), mod[1]), 17, 170, 22)
    a = mod[1][..., 0] * 255
    rim = np.clip(a - np.roll(a, 6, axis=0), 0, 255)[..., None] / 255
    img = c.screen(img, rim * col(110, 210, 255) * 0.5)
    img = c.sparks(img, 5, 22, (p["centre"][0] - 120, p["centre"][1] + 60, p["centre"][0] + 120, BH - 60),
                   (0.0, 1.0), 20, (235, 150, 60), 1.8)
    img = c.vignette(img, 0.62, 0.35, 0.4)
    small = c.finish(img)
    return c.eyes(small, p["lamps"], 1.4, 2.4)


def cave(name, p, air, bright):
    gx, gy = p["glow"]
    img = solid(*air)
    bg = c.load(f"{name}_bg")
    soft = np.asarray(Image.fromarray(bg[0].astype(np.uint8)).filter(ImageFilter.MedianFilter(9 if name == "4a" else 21)), np.float32)
    img = c.over(img, (c.curve(soft, 1.18, 1.04, 4), bg[1]))
    img = c.glow(img, (gx, gy), 300, 200, (30, 100, 200), 0.5)
    img = c.glow(img, (gx, gy), 120, 85, bright, 0.75)
    return c.haze(img, (gx, gy + 150), 560, 170, (50, 112, 190), 0.3, 13)


def mech_silhouette(img, name, strength):
    mod = c.load(f"{name}_mod")
    m = mod[1][..., 0]
    img = c.over(img, (mod[0] * col(0.42, 0.45, 0.6) * strength, mod[1]))
    rim = np.clip(m - np.roll(m, 7, axis=0), 0, 1)
    return paint(img, rim, (120, 205, 255), 0.75)


def swarm(small, seed, centre, spread, count, keep_out):
    """Voidborn hanging in the air, farthest first."""
    rng = np.random.default_rng(seed)
    flock = []
    while len(flock) < count:
        x = centre[0] + rng.normal(0, spread[0])
        y = centre[1] + rng.normal(0, spread[1])
        if 6 < x < W - 6 and 8 < y < H - 14 and not keep_out(x, y) \
                and all((x - u) ** 2 + ((y - v) * 1.3) ** 2 > 90 for u, v in flock):
            flock.append((x, y))
    for i, (x, y) in enumerate(flock):
        kind = "cd"[int(rng.integers(2))]
        t = i / count
        if t < 0.5:
            small = far_drone(small, x, y, kind, 0.55 + t * 0.6)
        else:
            small = drone(small, kind, x, y, 0.34 + (t - 0.5) * 0.6, 0.3, (0.6, 0.8, 1.35),
                          air=(40, 100, 180), fade=0.25, rim_a=0.3, glow=0.4)
    return small


def pic_4a(p):
    img = cave("4a", p, (20, 62, 120), (160, 225, 255))
    pieces, pal = wreck_pieces()
    img = mech_silhouette(img, "4a", 0.9)
    fg = c.load("4a_fg")
    img = c.over(img, (c.curve(fg[0], 1.1, 0.9, 3), fg[1]))
    rim = (80, 160, 240)
    img, _ = wreck(img, pieces["right"], pal, (285, 127), 1.15, 28, 0.75, rim, 3)
    img, _ = wreck(img, pieces["mid"], pal, (205, 124), 1.35, -24, 0.75, rim, 5)
    img, _ = wreck(img, pieces["left"], pal, (134, 140), 0.85, -14, 0.6, rim, 8)
    img = burst(img, (236, 124), 3, 12, 90, (-170, -20))
    img = burst(img, (180, 131), 6, 6, 60, (-150, -30))
    img = c.vignette(img, 0.5, 0.4, 0.2)
    small = c.finish(img)
    gx, gy = p["glow"][0] / K, p["glow"][1] / K
    small = swarm(small, 7, (gx, gy), (72, 26), 52, lambda x, y: y > 104 and (x < 84 or x > 110))
    for k, x, y in (("d", 40, 38), ("c", 274, 46), ("d", 232, 80)):
        small = drone(small, k, x, y, 1, .4, (0.65, 0.82, 1.3), glow=0.5)
    return small


def pic_4b(p):
    img = cave("4b", p, (16, 48, 100), (120, 170, 255))
    gx, gy = p["glow"]
    img = c.glow(img, (gx, gy + 10), 150, 190, (150, 70, 60), 0.35)
    img = c.screen(img, c.blur(np.clip(img - 140, 0, 255) * 2.2 * (img[..., :1] > 170), 10) * 0.7)
    img = c.glow(img, (p["mech"][0], p["mech"][1]), 110, 80, (130, 200, 255), 0.6)
    img = mech_silhouette(img, "4b", 0.8)
    fg = c.load("4b_fg")
    img = c.over(img, (c.curve(fg[0], 1.1, 0.85, 3), fg[1]))
    small = c.finish(img)
    small = swarm(small, 15, (gx / K, gy / K), (68, 30), 44,
                  lambda x, y: abs(x - gx / K) < 14 or (x < 160 and y > 80))
    # the broken gate in front of everything
    img = np.asarray(Image.fromarray(np.clip(small, 0, 255).astype(np.uint8)).resize((BW, BH), Image.NEAREST),
                     np.float32).copy()
    pieces, pal = wreck_pieces()
    rim = (90, 165, 245)
    img, m1 = wreck(img, pieces["left"], pal, (27, 62), 1.9, 72, 0.62, rim, 3)
    img, m2 = wreck(img, pieces["right"], pal, (298, 80), 1.9, -64, 0.62, rim, 5)
    img, m3 = wreck(img, pieces["mid"], pal, (222, 128), 1.25, 22, 0.7, rim, 8)
    img = burst(img, (56, 88), 3, 8, 110, (-70, 60))
    img = burst(img, (268, 52), 9, 7, 100, (110, 240))
    img = burst(img, (218, 128), 4, 7, 70, (-160, -30))
    return np.asarray(Image.fromarray(np.clip(img, 0, 255).astype(np.uint8)).resize((W, H), Image.BOX),
                      np.float32).copy()


# ------------------------------------------------------------------ Amiga conversion
WEIGHT = np.array((0.55, 0.75, 0.45), np.float32)
BAYER = np.array(((0, 8, 2, 10), (12, 4, 14, 6), (3, 11, 1, 9), (15, 7, 13, 5)), np.float32) / 16 - 0.47


def flatten(rgb, amount):
    """Remove render grain: take the 3x3 median where it differs little."""
    med = np.asarray(Image.fromarray(rgb.astype(np.uint8)).filter(ImageFilter.MedianFilter(3)), np.float32)
    near = np.abs(med - rgb).max(axis=2, keepdims=True) < amount
    return np.where(near, med, rgb)


def palette(rgb, colours=32):
    """Black (colour 0) plus k-means; warm lamps and rare bright colours count for more."""
    pix = rgb.reshape(-1, 3) * WEIGHT
    sat = rgb.max(2) - rgb.min(2)
    warm = rgb[..., 0] > rgb[..., 2] + 40
    w = (1.0 + 7.0 * (warm & (sat > 80)) + 2.0 * warm + 1.5 * (rgb.max(2) > 190)).reshape(-1)
    seed = Image.fromarray(rgb.astype(np.uint8)).quantize(colours - 1, method=Image.Quantize.MEDIANCUT)
    pal = np.array(seed.getpalette()[:(colours - 1) * 3], np.float32).reshape(-1, 3) * WEIGHT
    rng = np.random.default_rng(1)
    if len(pal) < colours - 1:
        pal = np.concatenate([pal, pix[rng.choice(len(pix), colours - 1 - len(pal))]])
    for _ in range(40):
        full = np.concatenate([np.zeros((1, 3), np.float32), pal])
        d = (pix ** 2).sum(1)[:, None] - 2 * pix @ full.T + (full ** 2).sum(1)[None, :]
        lab = d.argmin(1)
        cnt = np.bincount(lab, w, colours)[1:]
        for ch in range(3):
            s = np.bincount(lab, pix[:, ch] * w, colours)[1:]
            pal[cnt > 0, ch] = s[cnt > 0] / cnt[cnt > 0]
        err = np.maximum(d[np.arange(len(pix)), lab], 0) * w
        for i in np.where(cnt == 0)[0]:
            pal[i] = pix[rng.choice(len(pix), p=err / err.sum())]
    pal = np.clip(np.round(pal / WEIGHT), 0, 255)
    # by luminance: neighbouring shades differ in few bitplanes
    pal = pal[np.argsort(pal @ np.array((0.3, 0.55, 0.15)))]
    return np.concatenate([np.zeros((1, 3)), pal]).astype(np.float32)


def remap(rgb, pal, amount):
    """Nearest colour with a small ordered dither: its 4 pixel period packs well."""
    b = np.tile(BAYER, (H // 4, W // 4))
    v = np.clip(rgb + (b * amount)[..., None], 0, 255) * WEIGHT
    d = ((v[:, :, None, :] - (pal * WEIGHT)[None, None]) ** 2).sum(3)
    return d.argmin(2).astype(np.uint8)


def despeckle(idx, pal, limit):
    """Lone pixels close in colour to a neighbour take that colour."""
    out = idx.copy()
    for y in range(H):
        for x in range(W):
            near = [out[v, u] for u, v in ((x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1))
                    if 0 <= u < W and 0 <= v < H]
            if out[y, x] in near:
                continue
            best = max(set(near), key=near.count)
            if np.abs(pal[best] - pal[out[y, x]]).max() < limit:
                out[y, x] = best
    return out


def planar(idx):
    """5 bitplanes, interleaved: for every row the 40 bytes of planes 0 to 4."""
    bits = (idx[:, None, :] >> np.arange(5)[None, :, None]) & 1
    return np.packbits(bits.astype(np.uint8), axis=2).tobytes()


def packed(idx, level=9):
    return len(zlib.compress(planar(idx), level))


def reorder(idx, pal, swaps):
    """Renumber the colours (0 stays): shades by luminance on a Gray code, so that
    neighbouring shades differ in one bitplane, then keep the swaps which pack better."""
    order = np.zeros(32, int)                       # old index -> new index
    codes = [i ^ (i >> 1) for i in range(1, 32)]    # 31 codes in Gray sequence
    order[1:] = codes
    best = packed(order[idx].astype(np.uint8), 6)
    plain = packed(idx, 6)
    if plain < best:
        order, best = np.arange(32), plain
    rng = np.random.default_rng(2)
    for _ in range(swaps):
        a, b = rng.choice(np.arange(1, 32), 2, replace=False)
        trial = order.copy()
        trial[a], trial[b] = order[b], order[a]
        size = packed(trial[idx].astype(np.uint8), 6)
        if size < best:
            order, best = trial, size
    new = np.zeros_like(pal)
    new[order] = pal
    idx = order[idx].astype(np.uint8)
    return idx, new, packed(idx)


def convert(rgb):
    # from the best looking settings towards the smoothest, until the data fits
    for grain, amount, limit in ((5, 16, 10), (6, 13, 12), (9, 10, 16), (12, 8, 20), (14, 6, 24), (16, 5, 28),
                                 (20, 3, 34), (26, 0, 40), (34, 0, 52)):
        flat = flatten(rgb, grain)
        pal = palette(flat)
        idx = despeckle(remap(flat, pal, amount), pal, limit)
        idx, pal, size = reorder(idx, pal, 0)
        if size < LIMIT * 1.07:
            idx, pal, size = reorder(idx, pal, 1200)
            if size < LIMIT - 100:
                break
    return idx, pal, size, amount


CAPTIONS = {
    "1": "2347. KEPLER-186. THE MINES OF VERIDIA HAVE GONE SILENT.",
    "2": "SOMETHING IS MOVING BELOW. THEY CALL IT THE VOIDBORN.",
    "3": "ONE MECH. ONE WAY DOWN. THIS IS THE FIRST DESCENT.",
    "4": "THIS WAS ONLY THE GATE. GO DEEPER.",
}


def sheet():
    pad, cap = 12, 30
    cw, ch = W * 2, H * 2
    out = Image.new("RGB", (2 * cw + 3 * pad, 4 * (ch + cap) + 5 * pad), (34, 34, 40))
    d = ImageDraw.Draw(out)
    font = ImageFont.load_default(13)
    for i, n in enumerate(NAMES):
        x, y = pad + (i % 2) * (cw + pad), pad + (i // 2) * (ch + cap + pad)
        out.paste(Image.open(f"{OUT}/{n}.png").convert("RGB").resize((cw, ch), Image.NEAREST), (x, y))
        d.text((x, y + ch + 2), n.upper(), fill=(255, 200, 90), font=font)
        d.text((x + 28, y + ch + 2), CAPTIONS[n[0]], fill=(225, 232, 245), font=font)
    out.save(f"{OUT}/sheet.png", optimize=True)


if __name__ == "__main__":
    for n in sys.argv[3:] or NAMES:
        c.SRC = f"{RENDER}/{n}"
        with open(f"{c.SRC}/{n}_points.json") as f:
            pts = json.load(f)
        rgb = np.clip(globals()["pic_" + n](pts), 0, 255).astype(np.float32)
        idx, pal, size, amount = convert(rgb)
        im = Image.fromarray(idx, "P")
        im.putpalette(pal.astype(np.uint8).tobytes())
        im.save(f"{OUT}/{n}.png", optimize=True)
        im.resize((W * 3, H * 3), Image.NEAREST).save(f"{OUT}/{n}_3x.png", optimize=True)
        print(n, im.size, "colours:", len(np.unique(idx)), "zlib:", size, "dither:", amount)
    if all(os.path.exists(f"{OUT}/{n}.png") for n in NAMES):
        sheet()
