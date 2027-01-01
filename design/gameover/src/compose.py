"""Composite the rendered layers, paint smoke/sparks/damage, add GAME OVER and write the
320x256 indexed PNGs, the 3x previews with sample texts and the sheet.

Usage (after src/render.sh): python3 -B src/compose.py <render_dir> <out_dir> [abc]
"""
import json
import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
TITLE = os.path.join(HERE, "..", "..", "title")
# appended, so that "compose" stays this file and the title's compositor is loaded by path
sys.path.append(os.path.join(TITLE, "src"))
import importlib.util

spec = importlib.util.spec_from_file_location("title_compose", os.path.join(TITLE, "src", "compose.py"))
c = importlib.util.module_from_spec(spec)
spec.loader.exec_module(c)
import text as T

W, H, K, BW, BH = c.W, c.H, c.K, c.BW, c.BH
XX, YY = c.XX, c.YY
RENDER, OUT = sys.argv[1], sys.argv[2]
TITLE_Y = 8

# where the game's two lines go (top row of the 7 px glyphs), and the sample values
LINES = {"a": (193, 206), "b": (194, 207), "c": (196, 209)}
SAMPLE = ("004250", "012800")


def col(*v):
    return np.array(v, np.float32)


def paint(img, mask, colour, alpha=1.0):
    a = (np.clip(mask, 0, 1) * alpha)[..., None]
    return img * (1 - a) + col(*colour) * a


def puffs(img, path, r0, r1, colour, alpha, seed):
    """Smoke: ragged blobs that grow and fade along a polyline."""
    rng = np.random.default_rng(seed)
    n = 0.55 * c.value_noise(seed, 40) + 0.45 * c.value_noise(seed + 1, 15)
    acc = np.zeros((BH, BW), np.float32)
    pts = np.array(path, float)
    seg = np.linalg.norm(np.diff(pts, axis=0), axis=1)
    cum = np.concatenate([[0], np.cumsum(seg)])
    for i in range(30):
        t = i / 29
        p = np.array([np.interp(t * cum[-1], cum, pts[:, k]) for k in (0, 1)])
        r = r0 + (r1 - r0) * t
        p = p + rng.normal(0, r * 0.45, 2)
        d = ((XX - p[0]) ** 2 + (YY - p[1]) ** 2) / r ** 2
        acc = np.maximum(acc, np.exp(-d * d) * (1 - 0.8 * t))
    acc = np.clip(acc * np.clip((n - 0.28) * 2.6, 0, 1.3), 0, 1)
    return paint(img, acc, colour, alpha)


def burst(img, pos, seed, count, reach, spread=(0, 360), fall=0.0, size=1.0):
    """Short-circuit sparks: bright streaks flying out of one point, with a hot core."""
    rng = np.random.default_rng(seed)
    layer = Image.new("RGB", (BW, BH), 0)
    d = ImageDraw.Draw(layer)
    for _ in range(count):
        a = np.radians(rng.uniform(*spread))
        r0, ln = rng.uniform(0.15, 0.8) * reach, rng.uniform(0.15, 0.45) * reach
        p = lambda r: (pos[0] + np.cos(a) * r, pos[1] + np.sin(a) * r + fall * (r / reach) ** 2 * reach)
        f = rng.uniform(0.55, 1.0)
        d.line([p(r0), p(r0 + ln * 0.5), p(r0 + ln)], fill=(int(255 * f), int(176 * f), int(62 * f)),
               width=int(rng.uniform(4, 7) * size))
    a = np.asarray(layer, np.float32)
    img = c.screen(img, a)
    img = c.screen(img, c.blur(a, 8) * 1.3)
    img = c.glow(img, pos, reach * 0.55, reach * 0.5, (255, 120, 30), 0.55)
    return c.glow(img, pos, 11 * size, 11 * size, (255, 244, 200), 1.0)


def embers(img, seed, count, box, size=(3, 7)):
    rng = np.random.default_rng(seed)
    layer = Image.new("RGB", (BW, BH), 0)
    d = ImageDraw.Draw(layer)
    for _ in range(count):
        x, y = rng.uniform(box[0], box[2]), rng.uniform(box[1], box[3])
        r = rng.uniform(*size) * 0.75
        f = rng.uniform(0.5, 1.0)
        fill = (int(255 * f), int(rng.uniform(90, 190) * f), int(30 * f))
        d.ellipse([x - r, y - r, x + r, y + r], fill=fill)
    a = np.asarray(layer, np.float32)
    return c.screen(c.screen(img, a), c.blur(a, 9) * 1.6)


def calm(img, y0, y1, strength, rx=130):
    """Darken a soft patch behind the score lines (coordinates in 320x256)."""
    cy, ry = (y0 + y1) / 2 * K, (y1 - y0) / 2 * K + 8 * K
    d = ((XX - BW / 2) / (rx * K)) ** 4 + ((YY - cy) / ry) ** 4
    f = np.exp(-d)[..., None] * strength
    return img * (1 - f) + col(5, 8, 22) * f


def dead_lamps(small, lamps, min_r=3.0, max_r=20, which=(0, 1), seed=3):
    """Dead lamps at final resolution: dark glass in a steel ring, a crack, a cold reflection."""
    yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
    rng = np.random.default_rng(seed)
    for i in which:
        (x, y), size, facing = lamps[i]
        if facing < 0.12:
            continue
        x, y = x / K, y / K
        r = min(max_r, max(min_r, size / K * 0.8))
        rx = r * max(0.7, min(1.0, facing + 0.25))
        d = np.sqrt(((xx - x) / rx) ** 2 + ((yy - y) / r) ** 2)
        small = paint(small, (1.3 - d) * r, (8, 10, 22))
        ring = np.clip((0.2 - np.abs(d - 1.0)) * r, 0, 1)
        lit = np.clip(0.55 - (xx - x + yy - y) / (2.2 * r), 0.1, 1)[..., None]
        small = small * (1 - ring[..., None]) + (col(50, 62, 96) + col(130, 170, 200) * lit) * ring[..., None]
        t = np.clip((yy - y) / r * 0.5 + 0.5, 0, 1)[..., None]
        glass = col(34, 40, 66) * (1 - t) + col(10, 12, 26) * t
        inside = np.clip((0.86 - d) * r, 0, 1)[..., None]
        small = small * (1 - inside) + glass * inside
        hx, hy = int(round(x - rx * 0.38)), int(round(y - r * 0.4))
        small[hy, hx] = (190, 226, 255)
        if r >= 6:
            small[hy, hx + 1] = small[hy + 1, hx] = (110, 150, 200)
            im = Image.new("L", (W * 8, H * 8), 0)
            dr = ImageDraw.Draw(im)
            hub = (x + r * 0.2, y + r * 0.1)
            for a in rng.uniform(0, 6.28, 6):
                p = [hub]
                for k in (0.35, 0.7, 1.05):
                    a += rng.uniform(-0.5, 0.5)
                    p.append((hub[0] + np.cos(a) * r * k, hub[1] + np.sin(a) * r * k))
                dr.line([(u * 8, v * 8) for u, v in p], fill=255, width=6)
            m = np.asarray(im.resize((W, H), Image.BOX), np.float32) / 255 * np.clip((0.9 - d) * r, 0, 1)
            small = paint(small, m * 1.5, (120, 150, 190))
    return small


def quantise(rgb, weight=np.array((0.55, 0.75, 0.45), np.float32), amount=0.5):
    """256 colours: fixed entries, then k-means; the picture uses 0, 1 and 13-255 only."""
    fixed = np.array(T.FIXED, np.float32)
    free = 256 - len(fixed)
    pix = rgb.reshape(-1, 3) * weight
    seed = Image.fromarray(rgb.astype(np.uint8)).quantize(free, method=Image.Quantize.MEDIANCUT)
    pal = np.array(seed.getpalette()[:free * 3], np.float32).reshape(-1, 3) * weight
    if len(pal) < free:
        pal = np.concatenate([pal, pix[:free - len(pal)]])
    keep = fixed[:2] * weight
    w = np.where(rgb[..., 0] > rgb[..., 2] + 50, 3.0, 1.0).reshape(-1).astype(np.float32)
    rng = np.random.default_rng(1)
    for _ in range(26):
        full = np.concatenate([keep, pal])
        d = (pix ** 2).sum(1)[:, None] - 2 * pix @ full.T + (full ** 2).sum(1)[None, :]
        lab = d.argmin(1)
        cnt = np.bincount(lab, w, len(full))[2:]
        for ch in range(3):
            s = np.bincount(lab, pix[:, ch] * w, len(full))[2:]
            pal[cnt > 0, ch] = s[cnt > 0] / cnt[cnt > 0]
        err = np.maximum(d[np.arange(len(pix)), lab], 0) * w
        for i in np.where(cnt == 0)[0]:
            pal[i] = pix[rng.choice(len(pix), p=err / err.sum())]
    pal8 = np.concatenate([fixed, np.clip(np.round(pal / weight), 0, 255)]).astype(np.float32)
    usable = np.array([0, 1] + list(range(len(fixed), 256)))
    pw = pal8[usable] * weight
    buf = rgb.copy()
    out = np.zeros((H, W), np.uint8)
    for y in range(H):
        step = 1 if y % 2 == 0 else -1
        for x in range(W)[::step]:
            v = np.clip(buf[y, x], 0, 255)
            i = usable[((pw - v * weight) ** 2).sum(1).argmin()]
            out[y, x] = i
            e = np.clip((v - pal8[i]) * amount, -16, 16)
            if 0 <= x + step < W:
                buf[y, x + step] += e * 7 / 16
            if y + 1 < H:
                if 0 <= x - step < W:
                    buf[y + 1, x - step] += e * 3 / 16
                buf[y + 1, x] += e * 5 / 16
                if 0 <= x + step < W:
                    buf[y + 1, x + step] += e * 1 / 16
    return out, pal8


# ------------------------------------------------------------------ pictures
def pic_a(p):
    mouth = (168 * K, 56 * K)
    joint = p["joint"]
    img = np.zeros((BH, BW, 3), np.float32)
    img[:] = (30, 64, 120)
    img = c.over(img, c.load("a_bg"))
    img = c.curve(img, 1.34, 0.98, 4)
    # the far mouth of the shaft and the light falling from it
    img = c.glow(img, mouth, 190, 150, (60, 130, 220), 0.8)
    img = c.glow(img, mouth, 70, 52, (225, 245, 255), 0.95)
    t = np.clip((YY - mouth[1]) / (185 * K - mouth[1]), 0, 1)
    half = 50 + 330 * t
    beam = np.exp(-(np.abs(XX - mouth[0] + 30 * t) / half) ** 4) * (YY > mouth[1] - 40) * np.clip(1.15 - t, 0, 1)
    streak = 0.65 + 0.7 * np.asarray(Image.fromarray(
        (c.value_noise(5, 30)[0:1] * 255).astype(np.uint8)).resize((BW, 1)), np.float32)[0] / 255
    ang = np.clip((XX - mouth[0]) / np.maximum(YY - mouth[1] + 260, 60) * 900 + BW / 2, 0, BW - 1).astype(int)
    img = c.screen(img, (beam * streak[ang] * 0.34)[..., None] * col(150, 205, 255))
    img = c.haze(img, (mouth[0], 130 * K), 520, 220, (60, 108, 176), 0.28, 3)
    mod = c.load("a_mod")
    shade = c.blur(mod[1][..., 0] * 255, 26)[..., None] / 255
    img = img * (1 - 0.45 * shade)
    img = c.over(img, (c.curve(mod[0], 1.02, 1.16), mod[1]))
    # smoke rising from the broken shoulder and knee
    img = puffs(img, [joint, (joint[0] + 30, joint[1] - 120), (joint[0] - 20, joint[1] - 250),
                      (joint[0] + 40, joint[1] - 380)], 20, 95, (96, 104, 138), 0.85, 11)
    k = p["knee"]
    img = puffs(img, [k, (k[0] + 40, k[1] - 90), (k[0] + 20, k[1] - 220)], 14, 60, (70, 78, 112), 0.8, 23)
    g = p["torn_gun"]
    img = puffs(img, [g, (g[0] + 10, g[1] - 80), (g[0] + 50, g[1] - 170)], 12, 46, (66, 74, 108), 0.65, 31)
    img = burst(img, joint, 4, 20, 130, (-170, 40), 0.35)
    img = burst(img, k, 8, 9, 70, (-160, -20), 0.6, 0.7)
    # dust in the beam
    img = c.sparks(img, 6, 34, (480, 230, 880, 620), (0.02, 1.0), 5, (130, 190, 240), 2.2)
    img = c.vignette(img, 0.55, 0.3, 0.45)
    img = calm(img, LINES["a"][0] - 2, LINES["a"][1] + 9, 0.6)
    small = c.finish(img)
    return dead_lamps(small, p["lamps"], 3.6, 7)


def pic_b(p):
    deep, centre = p["deep"], np.array(p["centre"])
    img = np.zeros((BH, BW, 3), np.float32)
    img[:] = (96, 200, 250)
    img = c.over(img, c.load("b_bg"))
    img = c.curve(img, 1.2, 1.08, 4)
    img = c.glow(img, deep, 250, 200, (40, 140, 220), 0.6)
    img = c.glow(img, deep, 105, 86, (200, 246, 255), 0.95)
    img = c.rays(img, deep, 135, 1.0, (130, 220, 255))
    img = c.haze(img, deep, 420, 330, (90, 190, 235), 0.22, 9)
    img = c.screen(img, c.blur(np.clip(img - 160, 0, 255) * 1.6, 20) * 0.55)
    # smoke trail: from the body back up the shaft, the way it fell
    away = centre - np.array(deep)
    away = away / np.linalg.norm(away)
    side = np.array((-away[1], away[0]))
    path = [centre + away * d + side * s for d, s in ((60, 0), (190, -34), (330, 16), (480, -40), (640, 0))]
    img = puffs(img, path, 24, 88, (22, 28, 58), 0.8, 17)
    mod = c.load("b_mod")
    shade = c.blur(mod[1][..., 0] * 255, 22)[..., None] / 255
    img = img * (1 - 0.2 * shade)
    img = c.over(img, (c.curve(mod[0], 1.0, 1.15), mod[1]))
    a = mod[1][..., 0] * 255
    rim = np.clip(a - np.roll(np.roll(a, -7, axis=0), -6, axis=1), 0, 255)[..., None] / 255
    img = c.screen(img, rim * col(120, 225, 255) * 0.9)
    # sparks streaming from the dead thrusters and the torn joints, up the trail
    for i, (dist, spread_side, n) in enumerate(((150, 10, 18), (290, -22, 10), (420, 10, 7))):
        q = centre + away * dist + side * spread_side
        ang = np.degrees(np.arctan2(away[1], away[0]))
        img = burst(img, q, 40 + i, n, 150 - 30 * i, (ang - 40, ang + 40), 0.0, 1.0 - 0.2 * i)
    for k, n in (("gunR", 6), ("footL", 5)):
        q = np.array(p["torn"][k])
        img = burst(img, q + away * 46, 60 + n, n, 80, (ang - 55, ang + 55), 0.0, 0.7)
    img = embers(img, 2, 26, (centre[0] - 420, centre[1] - 330, centre[0] + 20, centre[1] - 40), (2, 5))
    img = c.vignette(img, 0.55, 0.45, 0.55)
    img = calm(img, LINES["b"][0] - 2, LINES["b"][1] + 9, 0.62)
    return dead_lamps(c.finish(img), p["lamps"], 2.6, 6)


def crack(img, mask, start, angle, length, seed, width=7):
    """A jagged split in the armour with a lit lower lip, clipped to the mech."""
    rng = np.random.default_rng(seed)
    im = Image.new("L", (BW, BH), 0)
    d = ImageDraw.Draw(im)

    def walk(p, a, ln, w):
        while ln > 0:
            a += rng.uniform(-0.8, 0.8)
            step = rng.uniform(14, 30)
            q = (p[0] + np.cos(a) * step, p[1] + np.sin(a) * step)
            d.line([p, q], fill=255, width=max(3, int(w)))
            if rng.random() < 0.22 and w > 5:
                walk(q, a + rng.choice((-1.1, 1.1)), ln * 0.35, w * 0.55)
            p, ln, w = q, ln - step, w * 0.93
            a = a * 0.6 + angle * 0.4

    walk(tuple(start), angle, length, width)
    m = np.asarray(im, np.float32) / 255
    lip = np.clip(np.roll(m, 6, axis=0) - m, 0, 1)
    img = paint(img, lip * mask, (110, 170, 220), 0.75)
    return paint(img, m * mask, (3, 4, 10), 0.95)


def pic_c(p):
    torn = p["torn"]
    img = np.zeros((BH, BW, 3), np.float32)
    img[:] = (8, 18, 46)
    img = c.over(img, c.load("c_bg"))
    img = c.curve(img, 1.15, 0.9, 3)
    img = c.glow(img, (BW * 0.82, BH * 0.45), 420, 420, (30, 96, 176), 0.55)
    img = c.haze(img, (BW / 2, BH * 0.62), 560, 300, (38, 82, 150), 0.4, 31)
    img = np.asarray(Image.fromarray(img.astype(np.uint8)).filter(ImageFilter.GaussianBlur(5)), np.float32)
    mod = c.load("c_mod")
    mask = mod[1][..., 0]
    img = c.over(img, (c.curve(mod[0], 1.05, 1.12), mod[1]))
    lamps = p["lamps"]
    (ex, ey), es, _ = lamps[1]
    top = p["top"]
    img = crack(img, mask, (ex - es * 0.9, ey - es * 0.2), np.radians(200), 190, 4, 10)
    img = crack(img, mask, (top[0] - 30, top[1] + 30), np.radians(105), 230, 9, 9)
    img = crack(img, mask, (top[0] + 70, top[1] + 220), np.radians(35), 130, 12, 7)
    img = puffs(img, [torn, (torn[0] + 50, torn[1] - 130), (torn[0] - 20, torn[1] - 280),
                      (torn[0] + 30, torn[1] - 420)], 26, 110, (78, 88, 128), 0.75, 7)
    img = burst(img, (torn[0] - 10, torn[1] + 55), 5, 22, 140, (-60, 110), 0.5)
    img = embers(img, 3, 26, (90, 240, 1200, 830))
    img = c.vignette(img, 0.5, 0.35, 0.3)
    img = calm(img, LINES["c"][0] - 3, LINES["c"][1] + 10, 0.8)
    small = c.finish(img)
    # one eye still glows, dimly; the other is broken
    small = dead_lamps(small, lamps, 6, 17, which=(1,))
    (x, y), size, _ = lamps[0]
    x, y, r = x / K, y / K, min(17, max(6, size / K * 0.8))
    yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
    d = np.sqrt((xx - x) ** 2 + (yy - y) ** 2) / r
    small = c.screen(small, np.exp(-(np.maximum(d - 0.9, 0) / 0.9) ** 2)[..., None] * col(120, 70, 4))
    small = paint(small, (1.3 - d) * r, (44, 26, 14))
    rim = np.clip((0.2 - np.abs(d - 1.08)) * r, 0, 1)
    small = paint(small, rim * np.clip(0.55 - (xx - x + yy - y) / (2.2 * r), 0.15, 1), (150, 168, 196))
    hot = np.sqrt((xx - x - 0.12 * r) ** 2 + (yy - y - 0.14 * r) ** 2) / r
    glass = col(112, 58, 10) * np.clip(hot, 0, 1)[..., None] + col(255, 222, 70) * np.clip(1 - hot, 0, 1)[..., None]
    small = small * (1 - np.clip((0.95 - d) * r, 0, 1)[..., None]) + glass * np.clip((0.95 - d) * r, 0, 1)[..., None]
    core = np.clip((0.3 - hot) * r, 0, 1)
    small = paint(small, core, (255, 240, 150))
    hx, hy = int(round(x - r * 0.42)), int(round(y - r * 0.45))
    small[hy, hx:hx + 2] = (255, 250, 214)
    small[hy + 1, hx] = (255, 224, 130)
    return small


# ------------------------------------------------------------------ output
def indexed(a, pal):
    im = Image.fromarray(a, "P")
    im.putpalette(pal.astype(np.uint8).tobytes())
    return im


def press_fire(idx):
    src = Image.open(os.path.join(TITLE, "press_fire.png"))
    stamp = np.asarray(src)
    x, y = int(src.text["x"]), int(src.text["y"])
    area = idx[y:y + stamp.shape[0], x:x + stamp.shape[1]]
    area[stamp > 0] = stamp[stamp > 0]


if __name__ == "__main__":
    names = sys.argv[3] if len(sys.argv) > 3 else "abc"
    for n in names:
        c.SRC = f"{RENDER}/{n}"
        with open(f"{c.SRC}/{n}_points.json") as f:
            pts = json.load(f)
        small = np.clip({"a": pic_a, "b": pic_b, "c": pic_c}[n](pts), 0, 255).astype(np.float32)
        T.draw_game_over(small, TITLE_Y)
        idx, pal = quantise(np.clip(small, 0, 255))
        indexed(idx, pal).save(f"{OUT}/{n}.png")
        full = idx.copy()
        r1 = T.stamp_line(full, LINES[n][0], "SCORE", SAMPLE[0], (T.CYAN, T.WHITE))
        r2 = T.stamp_line(full, LINES[n][1], "BEST", SAMPLE[1], (T.AMBER, T.GOLD))
        press_fire(full)
        indexed(full, pal).resize((W * 3, H * 3), Image.NEAREST).save(f"{OUT}/{n}_3x.png")
        print(n, "colours:", len(np.unique(idx)), "with text:", len(np.unique(full)), "lines:", r1, r2)

    if all(os.path.exists(f"{OUT}/{n}_3x.png") for n in "abc"):
        pad, label = 8, 24
        sheet = Image.new("RGB", (3 * W * 2 + 4 * pad, H * 2 + label + pad), (16, 16, 20))
        d = ImageDraw.Draw(sheet)
        for i, n in enumerate("abc"):
            x = pad + i * (W * 2 + pad)
            one = Image.open(f"{OUT}/{n}_3x.png").convert("RGB").resize((W, H), Image.NEAREST)
            sheet.paste(one.resize((W * 2, H * 2), Image.NEAREST), (x, label))
            tag = Image.new("RGB", (8, 11), (16, 16, 20))
            ImageDraw.Draw(tag).text((1, 0), n.upper(), fill=(235, 235, 240))
            sheet.paste(tag.resize((16, 22), Image.NEAREST), (x + W - 8, 1))
        sheet.save(f"{OUT}/sheet.png")
