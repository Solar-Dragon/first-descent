"""The chosen title picture (scene A, polished) in its game-ready form.

Usage: blender -b --factory-startup -P src/scene.py -- final <render_dir>
       python3 -B src/final.py <render_dir> <title_dir>

Writes final.png and final_eyes.png (without PRESS FIRE), press_fire.png (the
blinking text; index 0 is transparent, position stored in the PNG text chunks
"x" and "y") and the 3x previews with the text on. All share one palette:
index 0 black, then the PRESS FIRE and Voidborn eye colours, then the picture.
"""
import json
import sys

import numpy as np
from PIL import Image, PngImagePlugin

import compose as c
from lettering import dilate, draw_small, draw_title, ramp, small_mask

W, H, K = c.W, c.H, c.K
TEXT, TEXT_Y = "PRESS FIRE", 229
OUTLINE = (6, 8, 22)
TEXT_RAMP = [tuple(int(v) for v in np.round(row)) for row in ramp([(0, (170, 196, 232)), (6, (96, 122, 170))], 7)]
GREEN = [(196, 255, 188), (78, 214, 122), (30, 112, 86), (18, 62, 62)]
FIXED = [(0, 0, 0), OUTLINE] + TEXT_RAMP + GREEN
I_OUTLINE, I_RAMP, I_GREEN = 1, 2, 2 + len(TEXT_RAMP)

# Voidborn eye pairs: left eye x, y, pixel width of one eye, gap between eyes, brightness
WATCHERS = [(13, 66, 2, 2, 0), (25, 143, 2, 2, 1), (296, 58, 1, 2, 1), (303, 134, 2, 2, 0),
            (36, 203, 1, 2, 1), (283, 196, 1, 2, 1)]


def picture(pts):
    """Scene A without any PRESS FIRE; flames and sparks stop above the text rows."""
    mouth = pts["mouth"][0]
    img = np.zeros((c.BH, c.BW, 3), np.float32)
    img[:] = (120, 184, 240)
    img = c.glow(img, mouth, 150, 130, (255, 255, 255))
    img = c.over(img, c.load("final_bg"))
    # the boulders on the right caught a purple and warm cast: pull them back to the blue of the rest
    right = np.clip((c.XX - c.BW * 0.66) / (c.BW * 0.1), 0, 1) * np.clip((c.YY - c.BH * 0.3) / (c.BH * 0.12), 0, 1)
    img[..., 0] -= np.maximum(img[..., 0] - img[..., 1] * 0.68, 0) * right
    img[..., 1] += np.maximum(img[..., 2] * 0.58 - img[..., 1], 0) * right
    img = c.curve(img, 1.18, 1.06, 4)
    img = c.glow(img, mouth, 210, 175, (90, 160, 230), 0.75)
    img = c.glow(img, mouth, 85, 75, (225, 245, 255), 0.9)
    img = c.rays(img, mouth, 150, 0.85, (150, 205, 255))
    img = c.haze(img, (mouth[0], mouth[1] + 190), 520, 300, (70, 120, 190), 0.35, 3)
    img = c.screen(img, c.blur(np.clip(img - 150, 0, 255) * 1.6, 22) * 0.6)
    mod = c.load("final_mod")
    shade = c.blur(mod[1][..., 0] * 255, 34)[..., None] / 255
    img = img * (1 - 0.34 * shade)
    body = c.curve(mod[0], 1.28, 1.03)
    for i, (p0, p1, r) in enumerate(pts["jets"]):
        if r >= 1:
            img = c.flame(img, p0, p1, 60 * r, 330 * r, i)
    img = c.over(img, (body, mod[1]))
    for i, (p0, p1, r) in enumerate(pts["jets"]):
        if r < 1:       # sole jets: short enough to end above the text
            length = min(330 * r * 1.1, (TEXT_Y - 3) * K - p0[1])
            img = c.flame(img, p0, p1, 60 * r * 1.05, length, i)
        img = c.glow(img, p0, 46 * r, 32 * r, (255, 170, 70), 0.55)
    img = c.screen(img, c.blur(np.clip(body * mod[1] - 185, 0, 255) * 2.5, 9) * 0.5)
    img = c.sparks(img, 4, 40, (250, 520, 1030, 820), (0.12, 1.0), 34, (255, 170, 70))
    img = c.vignette(img, 0.55, 0.5, 0.6)
    small = c.eyes(c.finish(img), pts["lamps"])
    draw_title(small, 7)
    draw_small(small, 242, "SOLAR DRAGON", (255, 236, 190), (214, 140, 62), bold=True, tracking=3)
    return np.clip(small, 0, 255)


def palette(rgb, colours=256, weight=np.array((0.55, 0.75, 0.45), np.float32)):
    """Fixed entries plus k-means over the picture in a luminance-weighted space."""
    free = colours - len(FIXED)
    pix = rgb.reshape(-1, 3) * weight
    seed = Image.fromarray(rgb.astype(np.uint8)).quantize(free, method=Image.Quantize.MEDIANCUT)
    pal = np.array(seed.getpalette()[:free * 3], np.float32).reshape(-1, 3) * weight
    fixed = np.array(FIXED, np.float32) * weight
    w = np.where(rgb[..., 0] > rgb[..., 2] + 50, 3.0, 1.0).reshape(-1).astype(np.float32)
    rng = np.random.default_rng(1)
    for _ in range(28):
        full = np.concatenate([fixed[:I_GREEN], pal])
        d = (pix ** 2).sum(1)[:, None] - 2 * pix @ full.T + (full ** 2).sum(1)[None, :]
        lab = d.argmin(1)
        cnt = np.bincount(lab, w, len(full))[I_GREEN:]
        for ch in range(3):
            s = np.bincount(lab, pix[:, ch] * w, len(full))[I_GREEN:]
            pal[cnt > 0, ch] = s[cnt > 0] / cnt[cnt > 0]
        err = np.maximum(d[np.arange(len(pix)), lab], 0) * w
        for i in np.where(cnt == 0)[0]:
            pal[i] = pix[rng.choice(len(pix), p=err / err.sum())]
    return np.concatenate([np.array(FIXED, np.float32), np.clip(np.round(pal / weight), 0, 255)]).astype(np.float32)


def dither(rgb, pal, amount=0.55, weight=np.array((0.55, 0.75, 0.45), np.float32)):
    usable = np.array([i for i in range(len(pal)) if not I_GREEN <= i < I_GREEN + len(GREEN)])
    pw = pal[usable] * weight
    buf = rgb.copy()
    out = np.zeros((H, W), np.uint8)
    for y in range(H):
        step = 1 if y % 2 == 0 else -1
        for x in range(W)[::step]:
            v = np.clip(buf[y, x], 0, 255)
            i = usable[((pw - v * weight) ** 2).sum(1).argmin()]
            out[y, x] = i
            e = np.clip((v - pal[i]) * amount, -20, 20)
            if 0 <= x + step < W:
                buf[y, x + step] += e * 7 / 16
            if y + 1 < H:
                if 0 <= x - step < W:
                    buf[y + 1, x - step] += e * 3 / 16
                buf[y + 1, x] += e * 5 / 16
                if 0 <= x + step < W:
                    buf[y + 1, x + step] += e * 1 / 16
    return out


def watchers(idx, pal):
    """Paint the eye pairs straight into the indexed picture: nothing else changes."""
    out = idx.copy()
    rgb = pal[idx]
    for x, y, wide, gap, level in WATCHERS:
        for ex in (x, x + wide + gap):
            # faint one pixel glow around each eye, then the eye itself
            for py, px, f in [(y - 1, ex + i, 0.3) for i in range(wide)] + [(y + 1, ex + i, 0.3) for i in range(wide)] \
                    + [(y, ex - 1, 0.42), (y, ex + wide, 0.42)]:
                v = rgb[py, px] * (1 - f) + np.array((40, 200, 120), np.float32) * f
                out[py, px] = ((pal - v) ** 2 * (0.3, 0.55, 0.15)).sum(1).argmin()
            out[y, ex:ex + wide] = I_GREEN + level
    return out


def text_stamp():
    """PRESS FIRE with its outline as indices; x and width are multiples of 16 for the blitter."""
    mask = small_mask(TEXT, False, 2)
    x = (W - mask.shape[1]) // 2
    x0 = (x - 1) // 16 * 16
    width = -(-(x + mask.shape[1] + 1 - x0) // 16) * 16
    face = np.zeros((9, width), bool)
    face[1:8, x - x0:x - x0 + mask.shape[1]] = mask
    stamp = np.where(dilate(face), I_OUTLINE, 0).astype(np.uint8)
    for row in range(7):
        stamp[row + 1][face[row + 1]] = I_RAMP + row
    return stamp, x0, TEXT_Y - 1


def indexed(a, pal):
    im = Image.fromarray(a, "P")
    im.putpalette(pal.astype(np.uint8).tobytes())
    return im


if __name__ == "__main__":
    with open(f"{c.SRC}/final_points.json") as f:
        rgb = picture(json.load(f))
    pal = palette(rgb)
    base = dither(rgb, pal)
    stamp, sx, sy = text_stamp()
    info = PngImagePlugin.PngInfo()
    info.add_text("x", str(sx))
    info.add_text("y", str(sy))
    indexed(stamp, pal).save(f"{c.DST}/press_fire.png", transparency=0, pnginfo=info)
    for name, a in (("final", base), ("final_eyes", watchers(base, pal))):
        indexed(a, pal).save(f"{c.DST}/{name}.png")
        full = a.copy()
        area = full[sy:sy + stamp.shape[0], sx:sx + stamp.shape[1]]
        area[stamp > 0] = stamp[stamp > 0]
        indexed(full, pal).resize((W * 3, H * 3), Image.NEAREST).save(f"{c.DST}/{name}_3x.png")
        print(name, (W, H), "colours used:", len(np.unique(a)), "with text:", len(np.unique(full)))
    print("press_fire", stamp.shape[::-1], "at", (sx, sy), "colour 0:", tuple(int(v) for v in pal[0]))
