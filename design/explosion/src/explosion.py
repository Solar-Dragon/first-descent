"""
The small and the large explosion of issue #9, drawn by code: a white core, then
a ring breaking into shards. Colours are indices of the drones' palette, 0 is
see-through; the medium explosion is that of design/enemies. No yellow and no
light blue: those are the enemy shots and the capsule.
"""
import math
import random

FRAME_W, FRAME_H = 32, 28
LARGE_W, LARGE_H = 64, 56
WHITE, STEEL, RED, ORANGE = 4, 8, 9, 15
DEEP_GREEN, GREEN, PALE_GREEN = 1, 2, 3
PINK = 7


def blank(width, height):
    return [[0] * width for _ in range(height)]


def put(pixels, x, y, color):
    if 0 <= y < len(pixels) and 0 <= x < len(pixels[0]):
        pixels[y][x] = color


def disc(pixels, cx, cy, inner, outer, color, keep=None):
    """A ring between the radii; keep(angle) breaks it into shards."""
    for y in range(len(pixels)):
        for x in range(len(pixels[0])):
            dx, dy = x + 0.5 - cx, y + 0.5 - cy
            if inner <= math.hypot(dx, dy) < outer:
                if keep is None or keep(math.atan2(dy, dx)):
                    pixels[y][x] = color


def shards(pixels, cx, cy, rng, count, near, far, length, colors):
    """Short streaks flying outwards."""
    for i in range(count):
        angle = (i + rng.random() * 0.6) * 2 * math.pi / count
        start = near + rng.random() * (far - near)
        color = colors[i % len(colors)]
        for step in range(length):
            x = int(cx + math.cos(angle) * (start + step))
            y = int(cy + math.sin(angle) * (start + step))
            put(pixels, x, y, color)
            put(pixels, x + 1, y, color)


def small():
    """About 16 pixels, hollow from the second frame on: a Collector popping."""
    rng = random.Random(91)
    cx, cy = FRAME_W / 2, FRAME_H / 2
    frames = []

    first = blank(FRAME_W, FRAME_H)
    disc(first, cx, cy, 0, 6, PALE_GREEN, lambda a: True)
    disc(first, cx, cy, 0, 3.5, WHITE)
    shards(first, cx, cy, rng, 6, 5, 6, 3, (GREEN, PALE_GREEN))
    frames.append(first)

    second = blank(FRAME_W, FRAME_H)
    disc(second, cx, cy, 5, 7.5, GREEN, lambda a: math.sin(a * 5) > -0.3)
    shards(second, cx, cy, rng, 7, 6, 8, 2, (PALE_GREEN, STEEL, WHITE))
    frames.append(second)

    third = blank(FRAME_W, FRAME_H)
    shards(third, cx, cy, rng, 7, 8, 10, 1, (GREEN, STEEL, DEEP_GREEN))
    frames.append(third)
    return frames


def large():
    """64x56: a gate, a boss or the mech going up."""
    rng = random.Random(92)
    cx, cy = LARGE_W / 2, LARGE_H / 2
    frames = []

    first = blank(LARGE_W, LARGE_H)
    shards(first, cx, cy, rng, 14, 14, 20, 8, (ORANGE, RED, PINK))
    disc(first, cx, cy, 0, 18, RED, lambda a: math.sin(a * 9) > -0.5)
    disc(first, cx, cy, 0, 15, ORANGE)
    disc(first, cx, cy, 0, 10, WHITE)
    frames.append(first)

    second = blank(LARGE_W, LARGE_H)
    disc(second, cx, cy, 21, 26, ORANGE, lambda a: math.sin(a * 7) > -0.4)
    disc(second, cx, cy, 24, 26, RED, lambda a: math.sin(a * 7) > -0.4)
    disc(second, cx, cy, 12, 15, WHITE, lambda a: math.sin(a * 5 + 1) > 0)
    disc(second, cx, cy, 0, 7, ORANGE, lambda a: math.sin(a * 3) > -0.6)
    disc(second, cx, cy, 0, 4, WHITE)
    shards(second, cx, cy, rng, 11, 14, 19, 4, (PINK, ORANGE))
    frames.append(second)

    third = blank(LARGE_W, LARGE_H)
    disc(third, cx, cy, 25.5, 27.5, RED, lambda a: math.sin(a * 11) > 0.3)
    shards(third, cx, cy, rng, 16, 19, 27, 4, (STEEL, ORANGE, RED, STEEL))
    shards(third, cx, cy, rng, 7, 8, 15, 2, (PINK, STEEL))
    frames.append(third)
    return frames


def sheet_rows():
    """The small ones, for the drones' sheet, one frame below another."""
    return [row for frame in small() for row in frame]


def large_rows():
    """The large ones, a sheet of their own, one below another."""
    return [row for frame in large() for row in frame]
