#!/usr/bin/env python3
"""
Synthesises the sound effects into res/sfx/ as 8 bit mono WAV (needs numpy).
Everything is computed here with fixed seeds, no samples from anywhere. Each
file uses nearly the full 8 bits; how loud it plays is set in src/sfx.c.
"""
import pathlib
import wave

import numpy as np

OUT = pathlib.Path(__file__).resolve().parent.parent / "res" / "sfx"
PEAK = 120  # of 127


def time(rate, seconds):
    return np.arange(int(rate * seconds)) / rate


def sweep(rate, t, f0, f1, curve=1.0):
    """Phase in cycles of a tone which glides from f0 to f1 over t."""
    x = (t / t[-1]) ** curve
    return np.cumsum(f0 * (f1 / f0) ** x) / rate


def sine(phase):
    return np.sin(2 * np.pi * phase)


def square(phase, harmonics=5):
    """A soft square wave: only the first odd harmonics, so it is not shrill."""
    return sum(sine(phase * k) / k for k in range(1, 2 * harmonics, 2))


def decay(t, tau):
    return np.exp(-t / tau)


def noise(seed, n):
    return np.random.RandomState(seed).uniform(-1.0, 1.0, n)


def lowpass(x, rate, cutoff):
    """One pole, cutoff in Hz, a number or one per sample."""
    a = 1.0 - np.exp(-2 * np.pi * np.broadcast_to(cutoff, x.shape) / rate)
    y = np.empty_like(x)
    state = 0.0
    for i in range(len(x)):
        state += a[i] * (x[i] - state)
        y[i] = state
    return y


def highpass(x, rate, cutoff):
    return x - lowpass(x, rate, cutoff)


def note(rate, out, start, freq, length, tau, partials, gain=1.0):
    """Adds a struck tone of the partials (ratio, gain) to out."""
    i = int(start * rate)
    t = time(rate, length)[: len(out) - i]
    tone = sum(g * sine(freq * r * t) * decay(t, tau / np.sqrt(r)) for r, g in partials)
    out[i:i + len(t)] += gain * tone * np.minimum(1.0, t / 0.003)


# A glassy bell for the crystals
BELL = ((1.0, 1.0), (2.0, 0.25), (2.76, 0.18))


def shot1():
    rate = 16000
    t = time(rate, 0.085)
    x = square(sweep(rate, t, 1150, 420, 0.6), 3) * decay(t, 0.028)
    return rate, lowpass(x, rate, 3200)


def shot2():
    rate = 16000
    t = time(rate, 0.105)
    x = square(sweep(rate, t, 850, 300, 0.6), 4)
    x += 0.8 * square(sweep(rate, t, 1280, 450, 0.6), 2)
    x += 0.5 * noise(2, len(t)) * decay(t, 0.008)
    return rate, lowpass(x * decay(t, 0.035), rate, 3400)


def shot3():
    rate = 16000
    t = time(rate, 0.13)
    mod = sine(sweep(rate, t, 190, 90))
    x = sine(sweep(rate, t, 640, 150, 0.5) + 0.35 * mod)
    x += 0.5 * square(sweep(rate, t, 320, 75, 0.5), 4)
    x += 0.8 * lowpass(noise(3, len(t)), rate, 2500) * decay(t, 0.012)
    return rate, lowpass(x * decay(t, 0.05), rate, 2800)


def hit():
    rate = 11025
    t = time(rate, 0.045)
    x = sine(1100 * t) + 0.7 * sine(1730 * t) + 0.6 * noise(4, len(t))
    return rate, lowpass(x * decay(t, 0.01), rate, 3500)


def boom(seed, length, f0, f1, cut, shards):
    rate = 14000
    t = time(rate, length)
    crack = lowpass(noise(seed, len(t)), rate, 200 + cut * decay(t, length / 5))
    crack = lowpass(crack, rate, 200 + cut * decay(t, length / 4))
    body = sine(sweep(rate, t, f0, f1, 0.4))
    x = 2.4 * crack * decay(t, length / 3.2) + 0.9 * body * decay(t, length / 4)
    # A few splinters of crystal
    rng = np.random.RandomState(seed + 100)
    for _ in range(shards):
        note(rate, x, rng.uniform(0.01, length * 0.35), rng.uniform(1300, 2600),
             0.09, 0.022, ((1.0, 1.0),), 0.13)
    return rate, np.tanh(1.3 * x)


def boom1():
    return boom(5, 0.36, 210, 55, 3800, 4)


def boom2():
    return boom(6, 0.42, 160, 45, 2900, 6)


def mech_boom():
    rate = 11025
    t = time(rate, 1.2)
    crack = lowpass(noise(7, len(t)), rate, 150 + 3500 * decay(t, 0.18))
    rumble = lowpass(lowpass(noise(8, len(t)), rate, 260), rate, 260)
    x = 2.0 * crack * decay(t, 0.3) + 4.0 * rumble * decay(t, 0.45)
    x += 1.1 * sine(sweep(rate, t, 150, 32, 0.3)) * decay(t, 0.35)
    # Plates of the hull coming apart
    for start, freq in ((0.02, 310.0), (0.17, 230.0), (0.36, 180.0)):
        note(rate, x, start, freq, 0.35, 0.09, ((1.0, 1.0), (1.47, 0.8), (2.31, 0.5)), 0.35)
    # A second blast
    late = np.maximum(t - 0.22, 0)
    x += 1.5 * crack * decay(late, 0.14) * (t >= 0.22)
    return rate, np.tanh(1.2 * x)


def cell():
    rate = 16000
    x = np.zeros(int(rate * 0.2))
    note(rate, x, 0.0, 784.0, 0.07, 0.05, BELL, 0.8)
    note(rate, x, 0.055, 1175.0, 0.145, 0.06, BELL)
    return rate, x


def capsule():
    """Rising: a glide with a ladder of notes on top."""
    rate = 16000
    t = time(rate, 0.5)
    glide = sweep(rate, t, 220, 880, 0.9) + 0.4 * sine(11 * t)
    x = 0.45 * square(glide, 3) * np.minimum(1.0, t / 0.05) * np.minimum(1.0, (0.5 - t) / 0.12)
    x = lowpass(x, rate, 2600)
    for i, freq in enumerate((440.0, 554.4, 659.3, 880.0, 1108.7)):
        note(rate, x, 0.06 * i, freq, 0.2, 0.07, BELL, 0.5)
    return rate, x


def bonus():
    """A bright major chord climbing, ringing on after the last explosion."""
    rate = 16000
    x = np.zeros(int(rate * 0.75))
    for i, freq in enumerate((523.3, 659.3, 784.0)):
        note(rate, x, 0.075 * i, freq, 0.22, 0.09, BELL, 0.7)
    for freq, gain in ((1046.5, 1.0), (784.0, 0.5), (1318.5, 0.35), (523.3, 0.4)):
        note(rate, x, 0.23, freq, 0.52, 0.2, BELL, gain)
    return rate, x


def charge():
    """The Dark Drone's warning: a rising buzz, pulsing faster; 0.6 s."""
    rate = 11025
    t = time(rate, 0.6)
    phase = sweep(rate, t, 140, 560, 1.4)
    x = square(phase, 4) + 0.7 * square(phase * 1.012, 4)
    pulse = 0.55 + 0.45 * sine(sweep(rate, t, 9, 30) - 0.25)
    x *= pulse * (0.35 + 0.65 * t / t[-1]) * np.minimum(1.0, t / 0.02)
    return rate, lowpass(x, rate, 2400)


def dark_shot():
    rate = 14000
    t = time(rate, 0.26)
    mod = sine(sweep(rate, t, 90, 45))
    x = square(sweep(rate, t, 520, 85, 0.7) + 0.7 * mod, 4)
    x += 1.2 * lowpass(noise(9, len(t)), rate, 1500) * decay(t, 0.03)
    return rate, lowpass(x * decay(t, 0.09), rate, 2200)


def low_energy():
    """Two soft falling tones, fit to be repeated every second."""
    rate = 11025
    x = np.zeros(int(rate * 0.3))
    for start, freq in ((0.0, 660.0), (0.14, 495.0)):
        t = time(rate, 0.13)
        env = np.minimum(1.0, t / 0.012) * np.minimum(1.0, (0.13 - t) / 0.05)
        i = int(start * rate)
        x[i:i + len(t)] += (sine(freq * t) + 0.25 * sine(3 * freq * t)) * env
    return rate, x


def start():
    """The mech's jets light up, two notes of the game on top."""
    rate = 14000
    t = time(rate, 0.7)
    jets = lowpass(noise(10, len(t)), rate, 250 + 2600 * (t / 0.7) ** 2)
    rise = lowpass(square(sweep(rate, t, 110, 440, 0.8), 4), rate, 1800)
    env = np.minimum(1.0, t / 0.04) * np.minimum(1.0, (0.7 - t) / 0.25)
    x = (1.1 * jets + 0.45 * rise) * env
    note(rate, x, 0.22, 659.3, 0.2, 0.09, BELL, 0.5)
    note(rate, x, 0.34, 987.8, 0.36, 0.16, BELL, 0.65)
    return rate, x


def game_over():
    """A slow falling minor phrase over a low chord."""
    rate = 11025
    x = np.zeros(int(rate * 1.7))
    for i, freq in enumerate((440.0, 349.2, 293.7)):
        note(rate, x, 0.24 * i, freq, 0.42, 0.18, BELL, 0.8)
    for freq, gain in ((220.0, 1.0), (146.8, 0.8), (174.6, 0.5), (73.4, 0.6)):
        note(rate, x, 0.72, freq, 0.98, 0.45, ((1.0, 1.0), (2.0, 0.3), (3.0, 0.12)), gain)
    return rate, x


def boss_warning():
    """Three calls of a two-tone klaxon."""
    rate = 8000
    x = np.zeros(int(rate * 1.2))
    for i in range(3):
        t = time(rate, 0.3)
        env = np.minimum(1.0, t / 0.01) * np.minimum(1.0, (0.3 - t) / 0.06)
        freq = np.where(t < 0.15, 392.0, 311.0)
        phase = np.cumsum(freq) / rate
        tone = square(phase, 4) + 0.6 * square(phase * 0.5, 3)
        start = int(i * 0.4 * rate)
        x[start:start + len(t)] += tone * env
    return rate, lowpass(x, rate, 2400)


def bounce():
    """A dull knock on armour."""
    rate = 11025
    t = time(rate, 0.07)
    x = sine(sweep(rate, t, 320, 210)) + 0.5 * sine(517 * t)
    x += 0.7 * lowpass(noise(11, len(t)), rate, 900) * decay(t, 0.008)
    return rate, lowpass(x * decay(t, 0.016), rate, 1400)


def core_hit():
    """Bright and ringing: the core is hurt."""
    rate = 11025
    t = time(rate, 0.12)
    x = square(sweep(rate, t, 940, 620, 0.5), 3) * decay(t, 0.025)
    x += 0.8 * sine(1480 * t) * decay(t, 0.045)
    x += 0.9 * lowpass(noise(12, len(t)), rate, 3500) * decay(t, 0.008)
    return rate, lowpass(x, rate, 4000)


def flame():
    """A roaring jet which swells and dies, as long as the flame."""
    rate = 8000
    t = time(rate, 1.4)
    roar = lowpass(noise(13, len(t)), rate, 500 + 1300 * np.minimum(1.0, t / 0.25))
    roar *= 0.75 + 0.25 * sine(23 * t) * sine(3.1 * t)
    rumble = lowpass(lowpass(noise(14, len(t)), rate, 180), rate, 180)
    env = np.minimum(1.0, t / 0.08) * np.minimum(1.0, (1.4 - t) / 0.3)
    return rate, np.tanh(1.6 * (roar + 3.0 * rumble)) * env


def boss_boom():
    """The ship breaks up: a long blast with crystals ringing after."""
    rate = 8000
    t = time(rate, 1.9)
    crack = lowpass(noise(15, len(t)), rate, 120 + 2800 * decay(t, 0.3))
    rumble = lowpass(lowpass(noise(16, len(t)), rate, 200), rate, 200)
    x = 2.0 * crack * decay(t, 0.5) + 4.0 * rumble * decay(t, 0.7)
    x += 1.2 * sine(sweep(rate, t, 120, 28, 0.3)) * decay(t, 0.6)
    for start, freq in ((0.05, 240.0), (0.3, 180.0), (0.62, 140.0)):
        late = np.maximum(t - start, 0)
        x += 1.2 * crack * decay(late, 0.16) * (t >= start)
        note(rate, x, start, freq, 0.5, 0.12, ((1.0, 1.0), (1.47, 0.7), (2.31, 0.4)), 0.4)
    for i, freq in enumerate((1318.5, 988.0, 1568.0, 1175.0)):
        note(rate, x, 0.5 + 0.17 * i, freq, 0.5, 0.12, BELL, 0.14)
    return rate, np.tanh(1.2 * x)


def checkpoint():
    """A gate is down: a short fifth and octave of bells, held a little."""
    rate = 11025
    x = np.zeros(int(rate * 0.55))
    note(rate, x, 0.0, 587.3, 0.16, 0.08, BELL, 0.7)
    note(rate, x, 0.1, 880.0, 0.2, 0.09, BELL, 0.8)
    note(rate, x, 0.2, 1174.7, 0.35, 0.16, BELL)
    note(rate, x, 0.2, 587.3, 0.35, 0.14, BELL, 0.4)
    return rate, x


# The order of tSfxId in src/sfx.h
SOUNDS = (
    ("shot1", shot1), ("shot2", shot2), ("shot3", shot3), ("hit", hit),
    ("boom1", boom1), ("boom2", boom2), ("mech_boom", mech_boom), ("cell", cell),
    ("capsule", capsule), ("bonus", bonus), ("charge", charge),
    ("dark_shot", dark_shot), ("low_energy", low_energy), ("start", start),
    ("game_over", game_over), ("boss_warning", boss_warning),
    ("bounce", bounce), ("core_hit", core_hit), ("flame", flame),
    ("boss_boom", boss_boom), ("checkpoint", checkpoint),
)


def finish(rate, x):
    """No DC, nearly full scale, silent at both ends, an even number of bytes."""
    x = highpass(x, rate, 40)
    n = len(x)
    fade_in, fade_out = int(rate * 0.002), int(rate * min(0.02, n / rate / 5))
    env = np.ones(n)
    env[:fade_in] = np.linspace(0, 1, fade_in)
    env[-fade_out:] = np.linspace(1, 0, fade_out)
    # What offset is left is taken out under the envelope, so the ends stay zero
    x = x * env
    x -= env * (x.sum() / env.sum())
    data = np.round(x * (PEAK / np.abs(x).max())).astype(np.int16)
    if n & 1:
        data = np.append(data, 0)
    return (data + 128).astype(np.uint8)


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    for name, make in SOUNDS:
        rate, x = make()
        with wave.open(str(OUT / (name + ".wav")), "wb") as f:
            f.setnchannels(1)
            f.setsampwidth(1)
            f.setframerate(rate)
            f.writeframes(finish(rate, x).tobytes())


if __name__ == "__main__":
    main()
