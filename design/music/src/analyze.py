#!/usr/bin/env python3
"""Checks of the built demos by numbers (nobody listens here)."""
import pathlib
import subprocess
import sys

import numpy as np
from scipy import signal

import mod
import build
from songs import SONGS
from synth import PERIODS, PAL, midi, NAMES

OUT = pathlib.Path(__file__).resolve().parent.parent
RATE = 44100

PROG = {
    "a_flight": "Em C D Bm Em C D Bm Em C D Bm C D Em Em C D Em Em Em C D Bm C C D B Em C D Bm",
    "a_title": "Em C D Bm Em C D Bm Em C D Bm C D Em B",
    "b_flight": "Am F G E Am F G E Am F G E F G Am Am F G Am Am Am F G E F F G E Am F G E",
    "b_title": "Am F G E Am F G E Am F G E F G E E",
    "c_flight": "Dm Bb Gm A Dm Bb Gm A Dm Bb Gm A Dm Eb Dm Eb Dm Bb Gm A",
    "c_title": "Dm Bb Gm A Dm Bb Gm A Dm Bb Gm A",
}


def pcm(path):
    raw = subprocess.run(["ffmpeg", "-loglevel", "error", "-i", str(path), "-f", "f32le",
                          "-ac", "2", "-ar", str(RATE), "-"], capture_output=True, check=True)
    return np.frombuffer(raw.stdout, np.float32).reshape(-1, 2).T


def chord_pcs(name):
    root = name.rstrip("m").replace("Bb", "A#").replace("Eb", "D#")
    r = NAMES.index(root)
    third = 3 if name.endswith("m") and name != "m" else 4
    return {r, (r + third) % 12, (r + 7) % 12}


def chroma(x):
    """Energy per pitch class, 55 Hz .. 2 kHz, from the spectral peaks."""
    n = 1 << 16
    out = np.zeros(12)
    for a in range(0, max(1, len(x) - 16384), 4096):
        seg = x[a:a + 16384]
        spec = np.abs(np.fft.rfft(seg * np.hanning(len(seg)), n)) ** 2
        f = np.fft.rfftfreq(n, 1 / RATE)
        peaks, _ = signal.find_peaks(spec, height=spec.max() * 0.003)
        for p in peaks:
            if 100 <= f[p] <= 2000:
                m = 69 + 12 * np.log2(f[p] / 440)
                if abs(m - round(m)) < 0.4:
                    out[int(round(m)) % 12] += spec[p]
    return out / max(out.sum(), 1e-12)


def measure(x, rate, near):
    """Frequency of the strongest sine within 4 % of `near`."""
    fs = np.linspace(near * 0.96, near * 1.04, 801)
    t = np.arange(len(x)) / rate
    w = np.hanning(len(x))
    p = np.abs(np.exp(-2j * np.pi * np.outer(fs, t)) @ (x * w))
    return fs[np.argmax(p)]


def tuning(song):
    worst, loopclick, out = 0.0, 0.0, []
    spread = []
    used = {}
    for p in song.patterns:
        for row in p:
            for c in row:
                if c.sample and c.note is not None:
                    used.setdefault(c.sample, set()).add(c.note)
    for sample, notes in used.items():
        x = sample.data.astype(float)
        if sample.loop:
            a, n = sample.loop
            body = x[a:]
            seam = abs(body[0] - body[-1])
            step = np.abs(np.diff(body)).max()
            loopclick = max(loopclick, seam / max(step, 1))
            # every strong partial must be a whole multiple of the note, or a
            # detune of no more than a quarter of a semitone around one
            spec = np.abs(np.fft.rfft(body))
            strong = np.nonzero(spec > spec.max() * 0.15)[0]
            base = round(sample.nominal * len(body) * PERIODS[12] / PAL)
            if " pad " not in sample.name:
                off = max(abs(1200 * np.log2(k / (base * max(1, round(k / base)))))
                          for k in strong)
                assert strong[0] >= base - 1 and off < 25, (sample.name, off, strong[:8], base)
                spread.append(off)
            body = np.tile(body, max(1, 16000 // n))[:16000]
        else:
            body = x[:6000]
        if sample.name.split()[1] in ("kick", "snare", "hat"):
            root = sample.name.split()[-1]
            rate = PAL / PERIODS[sample.at]
            want = 440 * 2 ** ((midi(root) - 69) / 12)
            # the bass under the drum, its second harmonic for the resolution
            tail = x[int(rate * {"kick": 0.11, "snare": 0.07, "hat": 0.02}[sample.name.split()[1]]):]
            got = measure(tail, rate, want * 2) / 2
            if "hat" in sample.name:
                got = measure(tail, rate, want)
            out.append((sample.name, 1200 * np.log2(got / want)))
            continue
        if sample.base is None or sample.nominal is None:
            continue
        for note in notes:
            rate = PAL / PERIODS[note]
            m = sample.base + note - 12
            want = 440 * 2 ** ((m - 69) / 12)
            near = sample.nominal * PERIODS[12] / PERIODS[note]
            if " pad " in sample.name or " stab " in sample.name:
                # the mean of the two detuned voices of the root
                if " stab " in sample.name:
                    got = near * 2 ** (0 / 1200)
                    pk = [measure(body, rate, near * 2 ** (c / 1200)) for c in (-6, 6)]
                    got = near if not pk else measure(body[:1500], rate, near)
                else:
                    got = measure(body, rate, near)
            else:
                got = measure(body, rate, near)
            cents = 1200 * np.log2(got / want)
            out.append((sample.name + " @" + str(note), cents))
    return out, loopclick


def onsets(stem, row_seconds):
    env = np.abs(signal.sosfilt(signal.butter(2, 1500, "high", fs=RATE, output="sos"), stem))
    env = np.convolve(env, np.ones(220) / 220, "same")[::44]
    d = np.maximum(np.diff(env), 0)
    peaks, _ = signal.find_peaks(d, height=d.max() * 0.45, distance=60)
    times = peaks * 44 / RATE
    off = (times + row_seconds / 2) % row_seconds - row_seconds / 2
    return len(times), np.median(off) * 1000, np.percentile(np.abs(off - np.median(off)), 95) * 1000


def bands(x):
    f, p = signal.welch(x, RATE, nperseg=8192)
    total = p.sum()
    return [10 * np.log10(p[(f >= a) & (f < b)].sum() / total + 1e-12)
            for a, b in ((20, 150), (150, 1000), (1000, 3000), (3000, 8000), (8000, 22000))]


def db(x):
    return 20 * np.log10(np.sqrt(np.mean(x ** 2)) + 1e-9)


def main():
    for name, make in SONGS.items():
        song = make()
        path = OUT / (name + ".mod")
        raw = path.read_bytes()
        info = mod.parse(raw)
        print("\n==", name, "%.1f s" % song.seconds(), len(raw), "B, samples",
              sum(s["length"] for s in info["samples"]), "exact", info["end"] == info["size"])
        chans = {c for i in info["order"] for row in info["patterns"][i]
                 for c, cell in enumerate(row) if any(cell)}
        periods = [cell[1] for p in info["patterns"] for row in p for cell in row if cell[1]]
        fx = {cell[2] for p in info["patterns"] for row in p for cell in row if cell[2] or cell[3]}
        print("channels", sorted(chans), "periods", min(periods), max(periods), "fx",
              sorted("%X" % f for f in fx))
        assert all(s["loop"] <= 2 or s["start"] + s["loop"] == s["length"]
                   for s in info["samples"])
        tun, click = tuning(song)
        bad = sorted(tun, key=lambda t: -abs(t[1]))[:3]
        print("tuning: %d checked, worst" % len(tun),
              ", ".join("%s %+.1fc" % b for b in bad), "| loop seam/max step %.2f" % click)
        ref = pcm(path)
        stems = mod.render(raw)
        mine = build.mix(stems)
        n = min(ref.shape[1], mine.shape[1])
        hop = 2205
        e1 = np.sqrt([np.mean(ref[:, i:i + hop].mean(0) ** 2) for i in range(0, n - hop, hop)])
        e2 = np.sqrt([np.mean(mine[:, i:i + hop].mean(0) ** 2) for i in range(0, n - hop, hop)])
        print("libopenmpt %.1f s, peak %.2f; envelope correlation with own renderer %.3f"
              % (ref.shape[1] / RATE, np.abs(ref).max(), np.corrcoef(e1, e2)[0, 1]))
        bar = 16 * 6 * 2.5 / song.bpm
        mono = ref.mean(0)
        prog = PROG[name].split()
        shares, weak = [], []
        for i, ch in enumerate(prog):
            c = chroma(mono[int(i * bar * RATE):int((i + 1) * bar * RATE)])
            share = sum(c[k] for k in chord_pcs(ch))
            shares.append(share)
            if share < 0.55:
                weak.append("%d %s %.2f (top %s)" % (i, ch, share, " ".join(
                    NAMES[k] for k in np.argsort(c)[::-1][:3])))
        print("chord tone share of chroma: median %.2f, min %.2f; weak bars:" %
              (np.median(shares), min(shares)), weak or "none")
        print("onsets (drum ch): n=%d offset %.1f ms, jitter p95 %.1f ms"
              % onsets(stems[0], 6 * 2.5 / song.bpm))
        used = [c for c in range(4) if c in chans]
        print("per channel rms dB:", {c: round(db(stems[c]), 1) for c in used},
              "channel peaks", [round(float(np.abs(stems[c]).max()), 2) for c in used],
              "mix peak %.2f" % np.abs(mine).max())
        print("bands <150/1k/3k/8k/up dB:", ["%.1f" % b for b in bands(mono)],
              "DC %.4f" % mono.mean())
        print("energy per 4 bars dB:", [round(db(mine[:, int(i * bar * RATE):
                                                    int((i + 4) * bar * RATE)]), 1)
                                        for i in range(0, len(prog), 4)])
        two = build.mix(mod.render(raw, loops=2))
        seam = int(song.seconds() * RATE)
        w = int(0.05 * RATE)
        jump = np.abs(np.diff(two.mean(0)))
        print("loop seam: rms before %.1f after %.1f dB, max jump there %.3f (anywhere %.3f)"
              % (db(two[:, seam - w:seam]), db(two[:, seam:seam + w]),
                 jump[seam - 200:seam + 200].max(), jump.max()))
        if name.endswith("flight"):
            st = mod.render(raw, master=build.MASTER)
            L = int(30 * RATE)
            music = st[:2, :L]
            sfx = build.flight_effects(30)
            sos = signal.butter(2, [800, 3000], "bandpass", fs=RATE, output="sos")
            for label, side in (("left", 0), ("right", 1)):
                m, e = music[side], sfx[side]
                # 50 ms windows where an effect sounds
                w = 2205
                r = [(db(e[i:i + w]) - db(m[i:i + w]),
                      db(signal.sosfilt(sos, e[i:i + w])) - db(signal.sosfilt(sos, m[i:i + w])))
                     for i in range(0, L - w, w) if np.abs(e[i:i + w]).max() > 0.08]
                r = np.array(r)
                print("game %s: music %.1f dB, effects active %.1f dB; effect over music "
                      "median %.1f dB, in 0.8-3 kHz %.1f dB" %
                      (label, db(m), db(e[np.abs(e) > 0.01]), np.median(r[:, 0]), np.median(r[:, 1])))


if __name__ == "__main__":
    main()
