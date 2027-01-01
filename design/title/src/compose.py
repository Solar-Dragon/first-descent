"""Composite the rendered layers, paint light effects, add lettering and convert to
320x256 indexed PNGs (<= 256 colours, 24-bit palette).

Usage: python3 compose.py <render_dir> <title_dir>
"""
import json
import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

from lettering import draw_small, draw_title

W, H, K = 320, 256, 4
BW, BH = W * K, H * K
SRC, DST = sys.argv[1], sys.argv[2]
YY, XX = np.mgrid[0:BH, 0:BW].astype(np.float32)


def blur(a, r):
    im = Image.fromarray(np.clip(a, 0, 255).astype(np.uint8))
    return np.asarray(im.filter(ImageFilter.GaussianBlur(r)), np.float32)


def screen(base, add):
    return 255 - (255 - base) * (255 - np.clip(add, 0, 255)) / 255


def load(name):
    p = f"{SRC}/{name}.png"
    if not os.path.exists(p):
        return None
    a = np.asarray(Image.open(p).convert("RGBA"), np.float32)
    return a[..., :3], a[..., 3:] / 255


def over(base, layer):
    if layer is None:
        return base
    rgb, a = layer
    return base * (1 - a) + rgb * a


def glow(img, pos, rx, ry, color, strength=1.0, power=1.0):
    d = ((XX - pos[0]) / rx) ** 2 + ((YY - pos[1]) / ry) ** 2
    f = np.exp(-d ** power)[..., None] * strength
    return screen(img, f * np.array(color, np.float32))


def curve(img, gamma=1.0, gain=1.0, black=0.0):
    return np.clip((np.clip(img / 255, 0, 1) ** gamma) * gain * 255 - black, 0, 255)


def value_noise(seed, cell):
    rng = np.random.default_rng(seed)
    small = Image.fromarray((rng.random((BH // cell + 2, BW // cell + 2)) * 255).astype(np.uint8))
    return np.asarray(small.resize((BW, BH), Image.BICUBIC), np.float32) / 255


def haze(img, pos, rx, ry, color, strength, seed):
    n = 0.6 * value_noise(seed, 120) + 0.4 * value_noise(seed + 1, 46)
    n = np.clip((n - 0.32) * 2.0, 0, 1)
    d = ((XX - pos[0]) / rx) ** 2 + ((YY - pos[1]) / ry) ** 2
    f = (np.exp(-d) * n * strength)[..., None]
    return img * (1 - f) + np.array(color, np.float32) * f


def rays(img, centre, threshold, strength, tint):
    """Volumetric shafts: smear the bright pixels away from the light."""
    lum = img @ np.array((0.3, 0.55, 0.15), np.float32)
    src = np.clip((lum - threshold) * 2.2, 0, 255)
    d = np.sqrt((XX - centre[0]) ** 2 + (YY - centre[1]) ** 2)
    src *= np.exp(-(d / 330) ** 2)
    base = Image.fromarray(src.astype(np.uint8)).resize((W * 2, H * 2), Image.BILINEAR)
    cx, cy = centre[0] / 2, centre[1] / 2
    acc = np.zeros((H * 2, W * 2), np.float32)
    n = 48
    for i in range(n):
        s = 1 / (1 + i * 0.028)
        im = base.transform(base.size, Image.AFFINE, (s, 0, cx * (1 - s), 0, s, cy * (1 - s)), Image.BILINEAR)
        acc += np.asarray(im, np.float32) * (1 - i / n)
    acc /= n * 0.5
    big = np.asarray(Image.fromarray(np.clip(acc, 0, 255).astype(np.uint8)).resize((BW, BH), Image.BICUBIC), np.float32)
    return screen(img, big[..., None] / 255 * np.array(tint, np.float32) * strength)


def flame(img, p0, p1, radius, length, seed=0):
    """Rocket exhaust from nozzle p0 towards p1: white core, amber body, ember tail."""
    d = np.array(p1, float) - np.array(p0, float)
    n = np.linalg.norm(d)
    d = d / n if n > 1e-3 else np.array((0.0, 1.0))
    rx, ry = XX - p0[0], YY - p0[1]
    t = (rx * d[0] + ry * d[1]) / length
    s = rx * -d[1] + ry * d[0]
    turb = value_noise(seed + 5, 14) - 0.5
    s = s + turb * radius * 1.1 * np.clip(t, 0, 1)
    width = radius * np.clip(1.0 + 0.9 * t - 1.75 * t * t, 0.05, 2)
    inside = np.clip(1 - np.abs(s) / width, 0, 1)
    along = np.clip(1 - t, 0, 1) * np.clip((t + 0.06) / 0.06, 0, 1)
    body = np.clip(inside * 1.7, 0, 1) * along ** 0.7
    core = np.clip((inside - 0.35) * 2.2, 0, 1) * np.clip(1 - t * 1.9, 0, 1) * np.clip((t + 0.06) / 0.06, 0, 1)
    diamonds = 0.75 + 0.25 * np.cos(np.clip(t, 0, 1) * 30)
    cool = np.clip(t * 1.7, 0, 1)[..., None]
    colour = np.array((255, 176, 58), np.float32) * (1 - cool) + np.array((196, 84, 70), np.float32) * cool
    a = body[..., None]
    img = img * (1 - a * 0.88) + colour * a * 0.88
    img = screen(img, colour * a * 0.45)
    img = screen(img, np.array((255, 248, 214), np.float32) * (core * diamonds)[..., None] * 1.25)
    halo = blur(colour * body[..., None], radius * 1.3)
    return screen(img, halo * 0.7)


def sparks(img, seed, count, box, direction, length, color, size=2.6):
    rng = np.random.default_rng(seed)
    layer = Image.new("RGB", (BW, BH), 0)
    d = ImageDraw.Draw(layer)
    for _ in range(count):
        x, y = rng.uniform(box[0], box[2]), rng.uniform(box[1], box[3])
        f = rng.uniform(0.35, 1.0)
        ln = length * f
        d.line([(x, y), (x + direction[0] * ln, y + direction[1] * ln)],
               fill=tuple(int(c * f) for c in color), width=max(2, int(size * f * 1.6)))
    a = np.asarray(layer, np.float32)
    return screen(screen(img, a), blur(a, 6) * 1.4)


def vignette(img, strength, top=0.45, bottom=0.55):
    d = ((XX - BW / 2) / (BW * 0.66)) ** 2 + ((YY - BH / 2) / (BH * 0.68)) ** 2
    img = img * (1 - strength * np.clip(d - 0.15, 0, 1))[..., None]
    t = np.clip(1 - YY / (BH * 0.22), 0, 1) ** 1.3
    b = np.clip((YY - BH * 0.82) / (BH * 0.18), 0, 1) ** 1.1
    return img * (1 - top * t - bottom * b)[..., None]


def eyes(small, lamps, min_r=2.6, max_r=6.4):
    """Paint the mech's two amber lamps at final resolution so they always read."""
    yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
    for (x, y), size, facing in lamps:
        if facing < 0.12:
            continue
        x, y = x / K, y / K
        r = min(max_r, max(min_r, size / K * 0.62))
        rx = r * max(0.65, min(1.0, facing + 0.25))
        d = np.sqrt(((xx - x) / rx) ** 2 + ((yy - y) / r) ** 2)
        halo = np.exp(-(np.maximum(d - 0.8, 0) / 0.85) ** 2)[..., None]
        small = screen(small, halo * np.array((255, 150, 20), np.float32) * 0.8)
        rim = np.clip((1.45 - d) * 2.5, 0, 1)[..., None]
        small = small * (1 - rim) + np.array((40, 18, 8), np.float32) * rim
        a = np.clip((1.12 - d) * r, 0, 1)[..., None]
        t = np.clip(d, 0, 1)[..., None]
        col = np.array((255, 236, 92), np.float32) * (1 - t) + np.array((255, 156, 12), np.float32) * t
        small = small * (1 - a) + col * a
        hx, hy = int(round(x - rx * 0.3)), int(round(y - r * 0.3))
        small[hy, hx] = (255, 255, 232)
    return small


def finish(big):
    im = Image.fromarray(np.clip(big, 0, 255).astype(np.uint8)).resize((W, H), Image.BOX)
    im = im.filter(ImageFilter.UnsharpMask(radius=0.8, percent=75, threshold=2))
    return np.asarray(im, np.float32).copy()


def quantise(rgb, colours=256, dither=0.55):
    """k-means palette in a luminance-weighted space, then damped serpentine dithering."""
    weight = np.array((0.55, 0.75, 0.45), np.float32)
    pix = rgb.reshape(-1, 3) * weight
    # seed with median cut, which keeps small but important hues (eyes, lettering)
    im = Image.fromarray(rgb.astype(np.uint8))
    seed = im.quantize(colours, method=Image.Quantize.MEDIANCUT)
    pal = np.array(seed.getpalette()[:colours * 3], np.float32).reshape(-1, 3) * weight
    warm = (rgb[..., 0] > rgb[..., 2] + 50).reshape(-1)
    w = np.where(warm, 3.0, 1.0).astype(np.float32)
    rng = np.random.default_rng(1)
    for _ in range(24):
        d = (pix ** 2).sum(1)[:, None] - 2 * pix @ pal.T + (pal ** 2).sum(1)[None, :]
        lab = d.argmin(1)
        cnt = np.bincount(lab, w, len(pal))
        for c in range(3):
            s = np.bincount(lab, pix[:, c] * w, len(pal))
            pal[cnt > 0, c] = s[cnt > 0] / cnt[cnt > 0]
        err = d[np.arange(len(pix)), lab] * w
        for i in np.where(cnt == 0)[0]:
            j = rng.choice(len(pix), p=err / err.sum())
            pal[i] = pix[j]
    pal8 = np.clip(np.round(pal / weight), 0, 255).astype(np.float32)
    pw = pal8 * weight
    buf = rgb.copy()
    out = np.zeros((H, W), np.uint8)
    for y in range(H):
        step = 1 if y % 2 == 0 else -1
        for x in (range(W) if step == 1 else range(W - 1, -1, -1)):
            v = np.clip(buf[y, x], 0, 255)
            i = int(((pw - v * weight) ** 2).sum(1).argmin())
            out[y, x] = i
            e = np.clip((v - pal8[i]) * dither, -20, 20)
            if 0 <= x + step < W:
                buf[y, x + step] += e * 7 / 16
            if y + 1 < H:
                if 0 <= x - step < W:
                    buf[y + 1, x - step] += e * 3 / 16
                buf[y + 1, x] += e * 5 / 16
                if 0 <= x + step < W:
                    buf[y + 1, x + step] += e * 1 / 16
    res = Image.fromarray(out, "P")
    res.putpalette(pal8.astype(np.uint8).tobytes())
    return res


def lettering(small):
    draw_title(small, 7)
    draw_small(small, 229, "PRESS FIRE", (170, 196, 232), (96, 122, 170), tracking=2)
    draw_small(small, 242, "SOLAR DRAGON", (255, 236, 190), (214, 140, 62), bold=True, tracking=3)
    return small


# ------------------------------------------------------------------ pictures
def jets(img, pts, mod, radius, length, halo):
    """Back thrusters burn behind the mech, sole jets in front of the legs."""
    for i, (p0, p1, r) in enumerate(pts["jets"]):
        if r >= 1:
            img = flame(img, p0, p1, radius * r, length * r, i)
    img = over(img, mod)
    for i, (p0, p1, r) in enumerate(pts["jets"]):
        if r < 1:
            img = flame(img, p0, p1, radius * r * 1.15, length * r * 1.1, i)
        img = glow(img, p0, halo * r, halo * r * 0.7, (255, 170, 70), 0.55)
    return img


def pic_a(pts):
    mouth = pts["mouth"][0]
    img = np.zeros((BH, BW, 3), np.float32)
    img[:] = (120, 184, 240)
    img = glow(img, mouth, 150, 130, (255, 255, 255))
    img = over(img, load("a_bg"))
    img = curve(img, 1.18, 1.06, 4)
    img = glow(img, mouth, 210, 175, (90, 160, 230), 0.75)
    img = glow(img, mouth, 85, 75, (225, 245, 255), 0.9)
    img = rays(img, mouth, 150, 0.85, (150, 205, 255))
    img = haze(img, (mouth[0], mouth[1] + 190), 520, 300, (70, 120, 190), 0.35, 3)
    img = screen(img, blur(np.clip(img - 150, 0, 255) * 1.6, 22) * 0.6)
    # separate the mech from the glow
    mod = load("a_mod")
    shade = blur(mod[1][..., 0] * 255, 34)[..., None] / 255
    img = img * (1 - 0.34 * shade)
    body = curve(mod[0], 1.32, 1.02)
    img = jets(img, pts, (body, mod[1]), 60, 330, 46)
    img = screen(img, blur(np.clip(body * mod[1] - 185, 0, 255) * 2.5, 9) * 0.5)
    img = sparks(img, 4, 46, (250, 560, 1030, 960), (0.12, 1.0), 34, (255, 170, 70))
    img = vignette(img, 0.55, 0.5, 0.6)
    return lettering(eyes(finish(img), pts["lamps"]))


def critter(small, x, y, s, turn=0):
    """A distant drone: hooked dark silhouette with two green eyes."""
    k = 8
    a = 11 * s
    im = Image.new("L", (W * k, H * k), 0)
    d = ImageDraw.Draw(im)
    c, sn = np.cos(np.radians(turn)), np.sin(np.radians(turn))
    P = lambda dx, dy: ((x + (dx * c - dy * sn) * a) * k, (y + (dx * sn + dy * c) * a) * k)
    d.polygon([P(0.42 * np.cos(q), 0.32 * np.sin(q)) for q in np.linspace(0, 6.283, 20)], fill=255)
    for sg in (-1, 1):
        for knee, tip in (((0.75, -0.75), (1.25, -0.2)), ((0.95, -0.15), (1.3, 0.55)), ((0.6, 0.3), (0.8, 0.95))):
            d.line([P(0.2 * sg, 0), P(knee[0] * sg, knee[1])], fill=255, width=max(k, int(a * k * 0.17)))
            d.line([P(knee[0] * sg, knee[1]), P(tip[0] * sg, tip[1])], fill=255, width=max(k // 2, int(a * k * 0.1)))
    m = np.asarray(im.resize((W, H), Image.BOX), np.float32)[..., None] / 255
    small = small * (1 - m * 0.92) + np.array((16, 14, 40), np.float32) * m * 0.92
    yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
    for dx in (-1 if s < 0.7 else -2, 1):
        dist = (xx - x - dx) ** 2 + (yy - y) ** 2
        small = screen(small, np.exp(-dist / 2.5)[..., None] * np.array((30, 220, 110), np.float32) * 0.6)
        small[y, x + dx] = (185, 255, 180)
    return small


def pic_b(pts):
    deep = pts["deep"][0]
    centre = pts["centre"]
    img = np.zeros((BH, BW, 3), np.float32)
    img[:] = (120, 210, 250)
    img = over(img, load("b_bg"))
    img = curve(img, 1.28, 1.1, 5)
    img = glow(img, deep, 230, 180, (40, 150, 220), 0.62)
    img = glow(img, deep, 110, 90, (190, 245, 255), 0.95)
    img = rays(img, deep, 140, 1.0, (130, 220, 255))
    img = haze(img, deep, 420, 330, (90, 190, 235), 0.24, 9)
    img = haze(img, (deep[0] - 120, deep[1] + 60), 300, 220, (26, 60, 120), 0.45, 21)
    img = screen(img, blur(np.clip(img - 160, 0, 255) * 1.7, 20) * 0.6)
    mod = load("b_mod")
    shade = blur(mod[1][..., 0] * 255, 30)[..., None] / 255
    img = img * (1 - 0.42 * shade)
    img = jets(img, pts, (curve(mod[0], 1.22, 1.04), mod[1]), 34, 260, 28)
    # cyan rim from the light below
    a = mod[1][..., 0] * 255
    up = np.roll(a, -7, axis=0)
    rim = np.clip(a - up, 0, 255)[..., None] / 255
    img = screen(img, rim * np.array((110, 215, 255), np.float32) * 0.8)
    img = sparks(img, 8, 16, (centre[0] - 130, centre[1] - 270, centre[0] + 130, centre[1] - 120),
                 (0.02, -1.0), 18, (190, 110, 60), 1.6)
    img = vignette(img, 0.6, 0.55, 0.62)
    small = finish(img)
    # tiny Voidborn rising out of the glow give the shaft its scale
    for x, y, s, t in ((110, 170, 1.0, 24), (206, 186, 0.8, -17), (227, 143, 0.6, -38), (146, 200, 0.55, 9), (96, 125, 0.45, 42)):
        small = critter(small, x, y, s, t)
    return lettering(eyes(small, pts["lamps"], 3.3, 5.0))


def pic_c(pts):
    img = np.zeros((BH, BW, 3), np.float32)
    img[:] = (14, 34, 78)
    img = over(img, load("c_bg"))
    img = curve(img, 1.22, 1.0, 5)
    cx, cy = pts["centre"]
    img = glow(img, (BW / 2 - 20, BH + 40), 430, 430, (80, 190, 255), 0.85)
    img = glow(img, (cx - 20, cy - 20), 230, 330, (38, 112, 190), 0.75)
    img = rays(img, (BW / 2 - 20, BH + 20), 90, 0.9, (110, 200, 255))
    img = haze(img, (BW / 2, BH * 0.72), 420, 260, (58, 124, 200), 0.5, 31)
    for name in ("c_mid", "c_drone"):
        lay = load(name)
        img = over(img, (curve(lay[0], 0.95, 1.05), lay[1]))
    img = screen(img, blur(np.clip(img - 165, 0, 255) * 2.0, 16) * 0.65)
    mod = load("c_mod")
    shade = blur(mod[1][..., 0] * 255, 30)[..., None] / 255
    img = img * (1 - 0.3 * shade)
    img = jets(img, pts, (curve(mod[0], 1.25, 1.02), mod[1]), 48, 280, 36)
    img = glow(img, (cx, cy + 260), 210, 170, (120, 52, 8), 0.55)
    img = over(img, load("c_fg"))
    img = sparks(img, 12, 60, (300, 150, 980, 900), (0.0, -1.0), 9, (120, 200, 255), 2.0)
    img = vignette(img, 0.5, 0.5, 0.55)
    small = finish(img)
    # Voidborn eyes: acid green, clustered, unblinking in the dark
    yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
    for e1, e2, s in pts["eyes"]:
        for x, y in (e1, e2):
            x, y = int(x / K), int(y / K)
            d = (xx - x) ** 2 + (yy - y) ** 2
            small = screen(small, np.exp(-d / (7 + 10 * s))[..., None] * np.array((40, 255, 130), np.float32) * 0.62)
            n = 2 if s > 0.65 else 1
            small[y:y + 2, x:x + n] = (170, 255, 170)
            small[y, x] = (240, 255, 220)
    # a few more watchers far back
    for x, y in ((74, 190), (262, 72), (48, 66)):
        for dx in (0, 4):
            d = (xx - x - dx) ** 2 + (yy - y) ** 2
            small = screen(small, np.exp(-d / 3)[..., None] * np.array((30, 190, 110), np.float32) * 0.7)
            small[y, x + dx] = (130, 240, 160)
    return lettering(eyes(small, pts["lamps"]))


if __name__ == "__main__":
    names = sys.argv[3] if len(sys.argv) > 3 else "abc"
    for n in names:
        with open(f"{SRC}/{n}_points.json") as f:
            pts = json.load(f)
        out = quantise({"a": pic_a, "b": pic_b, "c": pic_c}[n](pts))
        out.save(f"{DST}/{n}.png", optimize=True)
        out.resize((W * 3, H * 3), Image.NEAREST).save(f"{DST}/{n}_3x.png", optimize=True)
        print(n, out.size, out.mode, "colours used:", len(out.convert("RGB").getcolors(100000)))

    if all(os.path.exists(f"{DST}/{n}.png") for n in "abc"):
        pad, label = 8, 22
        sheet = Image.new("RGB", (3 * W * 2 + 4 * pad, H * 2 + label + pad), (16, 16, 20))
        d = ImageDraw.Draw(sheet)
        for i, n in enumerate("abc"):
            x = pad + i * (W * 2 + pad)
            sheet.paste(Image.open(f"{DST}/{n}.png").convert("RGB").resize((W * 2, H * 2), Image.NEAREST), (x, label))
            # block letter for the label, drawn from the built-in bitmap font
            tag = Image.new("RGB", (8, 11), (16, 16, 20))
            ImageDraw.Draw(tag).text((1, 0), n.upper(), fill=(235, 235, 240))
            sheet.paste(tag.resize((16, 22), Image.NEAREST), (x + W - 8, 0))
        sheet.save(f"{DST}/sheet.png", optimize=True)
