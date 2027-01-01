#!/usr/bin/env python3
"""Builds the demo MODs and the MP3 previews into design/music/."""
import pathlib
import subprocess
import sys
import tempfile
import wave

import numpy as np

import mod
from songs import SONGS

HERE = pathlib.Path(__file__).resolve().parent
OUT = HERE.parent
SFX = HERE.parents[2] / "res" / "sfx"
WORK = None  # for the intermediate WAVs, set in main()
# ptplayerSetMasterVolume assumed for the game mix; effects are not scaled by it
MASTER = 34
SEPARATION = 0.55
RATE = mod.RATE


def mix(stems):
    """Amiga wiring: channels 0 and 3 left, 1 and 2 right."""
    return np.stack((stems[0] + stems[3], stems[1] + stems[2]))


def narrow(x, separation=SEPARATION):
    mid = (x[0] + x[1]) / 2
    return np.stack((mid + separation * (x[0] - mid), mid + separation * (x[1] - mid)))


def loudness(x):
    return np.sqrt(np.mean(x ** 2))


def write_wav(path, x):
    data = np.round(np.clip(x, -1, 1).T * 32767).astype("<i2")
    with wave.open(str(path), "wb") as f:
        f.setnchannels(2)
        f.setsampwidth(2)
        f.setframerate(RATE)
        f.writeframes(data.tobytes())


def mp3(name, x):
    path = WORK / (name + ".wav")
    write_wav(path, x)
    subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-i", str(path), "-b:a", "192k",
                    str(OUT / (name + ".mp3"))], check=True)


def level(x, rms=0.14, peak=0.95):
    """Same loudness for all styles, as far as the peaks allow."""
    return x * min(rms / loudness(x), peak / np.abs(x).max())


def load_sfx(name):
    with wave.open(str(SFX / (name + ".wav"))) as f:
        rate = f.getframerate()
        data = (np.frombuffer(f.readframes(f.getnframes()), np.uint8).astype(np.float32) - 128) / 128
    # Paula holds each value: the period ACE would use
    period = round(mod.PAL / rate)
    n = int(len(data) * period / mod.PAL * RATE * 4)
    where = (np.arange(n) * mod.PAL / period / (RATE * 4)).astype(int)
    from scipy import signal
    return signal.resample_poly(data[np.minimum(where, len(data) - 1)], 1, 4)


VOLUME = {"shot1": 14, "shot2": 18, "shot3": 20, "boom1": 44, "boom2": 44, "capsule": 40,
          "cell": 28, "charge": 40, "dark_shot": 42, "hit": 20, "low_energy": 20}
PRIORITY = {"shot1": 1, "shot2": 1, "shot3": 1, "hit": 2, "cell": 3, "low_energy": 4,
            "boom1": 5, "boom2": 5, "dark_shot": 5, "capsule": 6, "charge": 7}


def flight_effects(seconds, seed=5):
    """A simulated flight with the voice policy of src/sfx.c: (left, right)."""
    rng = np.random.RandomState(seed)
    events = []
    t = 0.4
    while t < seconds:
        events.append((t, "shot1", None))
        t += 1 / 3
    t = 1.2
    while t < seconds:
        events.append((t, ("boom1", "boom2")[rng.randint(2)], rng.randint(2)))
        events.append((t - 0.12, "hit", rng.randint(2)))
        t += rng.uniform(1.0, 2.0)
    for t in np.arange(3.0, seconds, 5.0):
        events.append((t, "capsule", rng.randint(2)))
    events.append((11.0, "charge", 1))
    events.append((11.65, "dark_shot", 1))
    for k in range(5):
        events.append((22.0 + k, "low_energy", None))
    n = int(seconds * RATE)
    out = np.zeros((2, n), np.float32)
    until, prio = [0, 0], [0, 0]
    cache = {}
    for t, name, side in sorted(events, key=lambda e: e[0]):
        start = int(t * RATE)
        if start >= n or start < 0:
            continue
        x = cache.setdefault(name, load_sfx(name)) * VOLUME[name] / 64
        live = [prio[i] if start < until[i] else 0 for i in range(2)]
        if side is None:
            voices = [i for i in range(2) if live[i] <= PRIORITY[name]]
        else:
            v = side
            if live[v ^ 1] < live[v]:
                v ^= 1
            voices = [v] if live[v] <= PRIORITY[name] else []
        for v in voices:
            # a new sound cuts whatever plays on the voice
            out[v, start:] = 0
            end = min(n, start + len(x))
            out[v, start:end] = x[:end - start]
            until[v], prio[v] = end, PRIORITY[name]
    return out


def excerpt(x, start, length):
    a = int(start * RATE)
    y = x[:, a:a + int(length * RATE)].copy()
    ramp = int(0.25 * RATE)
    y[:, :ramp] *= np.linspace(0, 1, ramp)
    y[:, -ramp * 2:] *= np.linspace(1, 0, ramp * 2)
    return y


def main():
    global WORK
    WORK = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else tempfile.mkdtemp())
    WORK.mkdir(parents=True, exist_ok=True)
    songs, audio = {}, {}
    for name, make in SONGS.items():
        song = make()
        raw = song.tobytes()
        (OUT / (name + ".mod")).write_bytes(raw)
        songs[name] = song
    parts = []
    for style in "abc":
        flight, title = songs[style + "_flight"], songs[style + "_title"]
        raw = (OUT / (style + "_flight.mod")).read_bytes()
        two = narrow(mix(mod.render(raw, loops=2)))
        mp3(style + "_flight", level(two))
        ttl = narrow(mix(mod.render((OUT / (style + "_title.mod")).read_bytes(), tail=0.3)))
        mp3(style + "_title", level(ttl))
        # the game: music on 0 and 1 turned down, effects on 3 (left) and 2
        stems = mod.render(raw, master=MASTER)
        game_len = 30
        music = stems[:2, :game_len * RATE]
        game = narrow(music + flight_effects(game_len))
        game *= min(2.2, 0.95 / np.abs(game).max())
        mp3(style + "_game", game)
        audio[style] = (level(two), level(ttl), flight, title)
    # best part of each: the first statement of the hook
    for style in "abc":
        two, ttl, flight, title = audio[style]
        bar_f = 16 * 6 * 2.5 / flight.bpm
        bar_t = 16 * 6 * 2.5 / title.bpm
        parts.append(excerpt(two, 4 * bar_f, 13.8))
        parts.append(excerpt(ttl, 4 * bar_t, 13.8))
    silence = np.zeros((2, RATE))
    mp3("preview_all", np.concatenate(sum(([p, silence] for p in parts), [])[:-1], axis=1))


if __name__ == "__main__":
    main()
