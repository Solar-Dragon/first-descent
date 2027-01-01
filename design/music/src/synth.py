"""
Instrument synthesis for the First Descent music demos. Everything is computed
here with fixed seeds; no samples from anywhere. All samples are 8 bit mono.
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


def midi(name):
    """'E2' or 'F#4' (scientific pitch, A4 = 440 Hz) -> MIDI number."""
    name = name.replace("Bb", "A#").replace("Eb", "D#")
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

    def __init__(self, name, data, volume=64, base=None, loop=None, at=C2,
                 nominal=None):
        self.name, self.data, self.volume = name, data, volume
        self.base, self.loop, self.at = base, loop, at
        self.nominal = nominal  # Hz expected when played at `at`, for the checks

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


def noise(seed, n):
    return np.random.RandomState(seed).uniform(-1.0, 1.0, n)


def filt(x, rate, cutoff, kind="low", order=2):
    cutoff = min(cutoff, rate * 0.45) if np.isscalar(cutoff) else cutoff
    sos = signal.butter(order, cutoff, kind, fs=rate, output="sos")
    return signal.sosfilt(sos, x)


# --- baked drum + bass --------------------------------------------------------

def bass_wave(t, f, bright):
    """A saw-like bass: band limited, the upper harmonics dying away first."""
    x = 0.0
    for k in range(1, 9):
        amp = 1.0 / k ** 1.1
        env = 1.0 if k == 1 else np.exp(-t * (k * bright))
        x = x + amp * env * np.sin(2 * np.pi * f * k * t)
    return x


def combo(name, kind, root, seconds, seed=1, kick_top=165.0, kick_tau=0.075,
          drive=1.4, bright=4.0, snare_tone=190.0, at=19):
    """One channel plays drums and bass: the drum with the bass note under it."""
    rate = rate_of(at)
    t = np.arange(int(rate * seconds)) / rate
    f = freq(midi(root))
    bass = bass_wave(t, f, bright) * np.exp(-t / 0.5)
    if kind == "kick":
        sweep = np.cumsum(46 + (kick_top - 46) * np.exp(-t / 0.022)) / rate
        drum = np.sin(2 * np.pi * sweep) * np.exp(-t / kick_tau)
        drum += 0.35 * filt(noise(seed, len(t)), rate, 2500) * np.exp(-t / 0.004)
        # The bass comes up as the kick falls away
        x = 1.5 * drum + 0.75 * bass * (1 - np.exp(-t / 0.055))
    elif kind == "snare":
        # the body of the snare on a harmonic of the bass, so they agree
        snare_tone = f * max(2, round(snare_tone / f))
        body = np.sin(2 * np.pi * np.cumsum(snare_tone * (1 + np.exp(-t / 0.01))) / rate)
        hiss = filt(noise(seed, len(t)), rate, [900, 5200], "bandpass")
        drum = 0.8 * body * np.exp(-t / 0.035) + 1.5 * hiss * np.exp(-t / 0.06)
        x = drum + 0.6 * bass * (1 - 0.6 * np.exp(-t / 0.06))
    else:  # hat
        hiss = filt(noise(seed, len(t)), rate, 4200, "high", 3)
        x = 0.75 * hiss * np.exp(-t / 0.018) + 0.8 * bass * (1 - np.exp(-t / 0.004))
    x = np.tanh(drive * x)
    ramp = int(rate * 0.0015)
    x[:ramp] *= np.linspace(0, 1, ramp)
    return Sample(name, quantise(x, fade_out=int(rate * 0.03)), at=at)


# --- looped tones -------------------------------------------------------------

def loop_length(rate, f, cycles):
    """Even number of samples which holds `cycles` periods of f."""
    return 2 * int(round(cycles * rate / f / 2))


def looped(name, base, partial_sets, cycles, volume=64, attack=0.0,
           attack_env=None, peak=120.0):
    """
    A looped tone for tracker note C-2 = base. partial_sets is a list of
    (cycles in the loop relative to `cycles` as ratio or offset, amplitude,
    phase): each entry is (n, amp, phase) with n whole periods per loop.
    An attack (seconds) in front of the loop is the same wave, shaped by
    attack_env(t).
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
    return Sample(name, data, volume, midi(base), (a, len(data) - a),
                  nominal=rate * cycles / n)


def saw_partials(cycles, count, tilt=1.0, detune=()):
    out = []
    for voice, amp in ((0, 1.0),) + tuple(detune):
        for k in range(1, count + 1):
            # zero phase sine series: starts at zero, smooth
            out.append(((cycles + voice) * k, amp / k ** tilt, 0.0 if voice == 0 else voice * k * 1.7))
    return out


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

def stab(name, base, semitones, seconds, tau, cutoff, seed=3, volume=64):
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
    x *= np.minimum(1, t / 0.004) * np.exp(-t / tau)
    return Sample(name, quantise(x, fade_out=int(rate * 0.04)), volume, midi(base),
                  nominal=f0)


def bell(name, base, seconds, partials, tau, volume=64, at=C2):
    """A glassy crystal bell with an exactly tuned fundamental."""
    rate = rate_of(C2)
    t = np.arange(int(rate * seconds)) / rate
    f = freq(midi(base))
    x = np.zeros(len(t))
    for ratio, amp, decay in partials:
        if f * ratio < rate * 0.45:
            x += amp * np.sin(2 * np.pi * f * ratio * t) * np.exp(-t / (tau * decay))
    x *= np.minimum(1, t / 0.002)
    return Sample(name, quantise(x, fade_out=int(rate * 0.08)), volume, midi(base),
                  nominal=f)


def riser(name, seconds, f0, f1, seed=9, volume=40):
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
    s = Sample(name, quantise(y, fade_out=int(rate * 0.02)), volume, midi("C4"))
    return s


def crash(name, seconds, seed=11, volume=40):
    rate = rate_of(19)
    t = np.arange(int(rate * seconds)) / rate
    x = filt(noise(seed, len(t)), rate, 3200, "high") * np.exp(-t / (seconds / 3.5))
    x += 0.8 * np.sin(2 * np.pi * np.cumsum(40 + 80 * np.exp(-t / 0.08)) / rate) * np.exp(-t / 0.25)
    return Sample(name, quantise(x, fade_out=int(rate * 0.1)), volume, at=19)


def snare_roll_hit(name, seed=13, volume=48):
    rate = rate_of(19)
    t = np.arange(int(rate * 0.09)) / rate
    x = filt(noise(seed, len(t)), rate, [1000, 5000], "bandpass") * np.exp(-t / 0.03)
    x += 0.5 * np.sin(2 * np.pi * 200 * t) * np.exp(-t / 0.025)
    return Sample(name, quantise(x, fade_out=60), volume, at=19)
