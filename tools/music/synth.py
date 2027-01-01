"""
The instruments of the game's music. Everything is computed here with fixed
seeds, no samples from anywhere. All samples are 8 bit mono.
"""
import numpy as np
from scipy import signal

PAL = 3546895.0
# ProTracker periods C-1..B-3, finetune 0 (the table ptplayer uses)
PERIODS = [
    856, 808, 762, 720, 678, 640, 604, 570, 538, 508, 480, 453,
    428, 404, 381, 360, 339, 320, 302, 285, 269, 254, 240, 226,
    214, 202, 190, 180, 170, 160, 151, 143, 135, 127, 120, 113]
NAMES = ("C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B")
C2 = 12  # tracker index of C-2
DRUM_NOTE = 19  # G-2, the rate of the drum samples


def midi(name):
    """'E2' or 'F#4' (scientific pitch, A4 = 440 Hz) -> MIDI number."""
    return NAMES.index(name[:-1]) + 12 * (int(name[-1]) + 1)


def freq(m):
    return 440.0 * 2 ** ((m - 69) / 12)


def rate_of(index):
    return PAL / PERIODS[index]


class Sample:
    """
    data: int8 array of even length. base: MIDI pitch heard when played at C-2.
    loop: (start, length) in bytes, always reaching the end of the data.
    """

    def __init__(self, name, data, volume=64, base=None, loop=None, at=C2):
        self.name, self.data, self.volume = name, data, volume
        self.base, self.loop, self.at = base, loop, at

    def index(self, m):
        i = m - self.base + C2
        if not 0 <= i < 36:
            raise ValueError("%s: note %d out of range (index %d)" % (self.name, m, i))
        return i


def quantise(x, peak=126.0, fade_out=0):
    """One-shot: nearly full scale, first word zero, silent end, even length."""
    x = np.asarray(x, float).copy()
    if len(x) & 1:
        x = np.append(x, 0.0)
    if fade_out:
        x[-fade_out:] *= np.linspace(1, 0, fade_out)
    x *= peak / np.abs(x).max()
    out = np.round(x).astype(np.int8)
    out[:2] = 0
    out[-2:] = 0
    return out


def saturate(x, drive):
    """Soft clipping: rounds the peaks off, so that the sound is louder."""
    return np.tanh(drive * x / np.abs(x).max())


def noise(seed, n):
    return np.random.RandomState(seed).uniform(-1.0, 1.0, n)


def filt(x, rate, cutoff, kind="low", order=2):
    cutoff = min(cutoff, rate * 0.45) if np.isscalar(cutoff) else cutoff
    sos = signal.butter(order, cutoff, kind, fs=rate, output="sos")
    return signal.sosfilt(sos, x)


# --- baked drum + bass --------------------------------------------------------

# Harmonics of the drum samples' bass: a weak fundamental and strong second and
# third ones, which a small speaker can still play
BASS_HARMONICS = (0.62, 0.72, 0.5, 0.3, 0.2, 0.15, 0.11, 0.08)


def bass_wave(t, f):
    """A saw-like bass: band limited, the upper harmonics dying away first."""
    x = 0.0
    for k, amp in enumerate(BASS_HARMONICS, 1):
        env = 1.0 if k == 1 else np.exp(-t * (k * 3.2))
        x = x + amp * env * np.sin(2 * np.pi * f * k * t)
    return x


def combo(name, kind, root, seconds, seed=1):
    """One channel plays drums and bass: the drum with the bass note under it."""
    rate = rate_of(DRUM_NOTE)
    t = np.arange(int(rate * seconds)) / rate
    f = freq(midi(root))
    bass = bass_wave(t, f) * np.exp(-t / 0.32)
    if kind == "kick":
        sweep = np.cumsum(58 + (190 - 58) * np.exp(-t / 0.022)) / rate
        drum = np.sin(2 * np.pi * sweep) * np.exp(-t / 0.055)
        drum += 0.55 * filt(noise(seed, len(t)), rate, 3000) * np.exp(-t / 0.004)
        # The bass comes up as the kick falls away
        x = 1.5 * drum + 0.7 * bass * (1 - np.exp(-t / 0.06))
    elif kind == "snare":
        # the body of the snare on a harmonic of the bass, so they agree
        tone = f * max(2, round(190.0 / f))
        body = np.sin(2 * np.pi * np.cumsum(tone * (1 + np.exp(-t / 0.01))) / rate)
        hiss = filt(noise(seed, len(t)), rate, [900, 5200], "bandpass")
        drum = 0.8 * body * np.exp(-t / 0.035) + 1.6 * hiss * np.exp(-t / 0.06)
        x = drum + 0.55 * bass * (1 - 0.6 * np.exp(-t / 0.06))
    else:  # hat
        hiss = filt(noise(seed, len(t)), rate, 4200, "high", 3)
        x = 0.85 * hiss * np.exp(-t / 0.018) + 0.7 * bass * (1 - np.exp(-t / 0.004))
    # nothing below the bass notes, which would only boom
    x = np.tanh(1.4 * filt(x, rate, 55, "high"))
    ramp = int(rate * 0.0015)
    x[:ramp] *= np.linspace(0, 1, ramp)
    return Sample(name, quantise(x, fade_out=int(rate * 0.03)), at=DRUM_NOTE)


# --- looped tones -------------------------------------------------------------

def loop_length(rate, f, cycles):
    """Even number of samples which holds `cycles` periods of f."""
    return 2 * int(round(cycles * rate / f / 2))


def looped(name, base, partial_sets, cycles, attack=0.0, attack_env=None,
           peak=120.0, drive=0.0):
    """
    A looped tone for tracker note C-2 = base. partial_sets is a list of
    (n, amplitude, phase) with n whole periods per loop, `cycles` periods being
    the note itself. An attack (seconds) in front of the loop is the same wave,
    shaped by attack_env(t).
    """
    rate = rate_of(C2)
    f = freq(midi(base))
    n = loop_length(rate, f, cycles)
    a = loop_length(rate, f, max(1, round(attack * f))) if attack else 0
    # The loop starts at phase 0 of the attack's end, so the joint is seamless
    i = np.arange(-a, n)
    x = np.zeros(len(i))
    for periods, amp, phase in partial_sets:
        if periods * rate / n < rate * 0.47:
            x += amp * np.sin(2 * np.pi * periods * i / n + phase)
    if drive:
        x = saturate(x, drive)
    x *= peak / np.abs(x[a:]).max()
    if a:
        env = attack_env(np.arange(a) / rate) if attack_env else np.ones(a)
        x[:a] *= env
        x *= min(1.0, 126.0 / np.abs(x).max())
    else:
        # A word of silence before the loop: ptplayer clears the first word
        a = 2
        x = np.concatenate(([0.0, 0.0], x))
    data = np.round(x).astype(np.int8)
    data[:2] = 0
    return Sample(name, data, 64, midi(base), (a, len(data) - a))


def saw_partials(cycles, amplitudes):
    return [(cycles * k, amp, 0.0) for k, amp in enumerate(amplitudes, 1)]


def pulse_partials(cycles, count, duty, tilt=0.0, voice=0, amp=1.0):
    out = []
    for k in range(1, count + 1):
        a = np.sin(np.pi * k * duty) / k ** (1 + tilt)
        if abs(a) > 1e-6:
            out.append(((cycles + voice) * k, amp * a, np.pi / 2 - np.pi * k * duty))
    return out


def chord_partials(cycles, semitones, count, tilt):
    out = []
    for j, s in enumerate(semitones):
        n = int(round(cycles * 2 ** (s / 12)))
        for k in range(1, count + 1):
            out.append((n * k, 1.0 / k ** tilt * (0.8 if j else 1.0), j * 2.1 * k))
        out.append(((n + 1), 0.45, 1.0 + j))  # slow beating, still loop exact
    return out


# --- one-shot tones -----------------------------------------------------------

def stab(name, base, semitones, seconds, tau, cutoff, seed=3):
    """A sampled chord: detuned saws through a closing low pass."""
    rate = rate_of(C2)
    t = np.arange(int(rate * seconds)) / rate
    f0 = freq(midi(base))
    rng = np.random.RandomState(seed)
    x = np.zeros(len(t))
    for s in semitones:
        f = f0 * 2 ** (s / 12)
        for cents in (-6, 6):
            fd = f * 2 ** (cents / 1200)
            ph = rng.uniform(0, 6.28)
            for k in range(1, 14):
                if fd * k < rate * 0.45:
                    env = np.exp(-t * (k - 1) * fd * k / cutoff / 1.5)
                    x += np.sin(2 * np.pi * fd * k * t + ph * k) / k * env
    x = saturate(x, 1.8) * np.minimum(1, t / 0.004) * np.exp(-t / tau)
    return Sample(name, quantise(x, fade_out=int(rate * 0.04)), 64, midi(base))


def riser(name, seconds, f0, f1, seed=9):
    """Filtered noise swelling into the next phrase."""
    rate = rate_of(C2)
    n = int(rate * seconds)
    src = noise(seed, n)
    y = np.zeros(n)
    low = band = 0.0
    cut = f0 * (f1 / f0) ** (np.arange(n) / n)
    g = 2 * np.sin(np.pi * cut / rate)
    for i in range(n):  # state variable filter, swept
        low += g[i] * band
        high = src[i] - low - 0.45 * band
        band += g[i] * high
        y[i] = band
    y *= (np.arange(n) / n) ** 2
    return Sample(name, quantise(y, fade_out=int(rate * 0.02)), 30, midi("C4"))


def crash(name, seconds, seed=11):
    rate = rate_of(DRUM_NOTE)
    t = np.arange(int(rate * seconds)) / rate
    x = filt(noise(seed, len(t)), rate, 3200, "high") * np.exp(-t / (seconds / 3.5))
    x += 0.8 * np.sin(2 * np.pi * np.cumsum(55 + 100 * np.exp(-t / 0.05)) / rate) * np.exp(-t / 0.15)
    return Sample(name, quantise(x, fade_out=int(rate * 0.1)), 40, at=DRUM_NOTE)
