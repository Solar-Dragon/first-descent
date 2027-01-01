"""
ProTracker "M.K." writer, a small parser, and a Paula renderer which follows
ACE's ptplayer for the few effects used here (0xy, Axy, Cxx, Fxx).
"""
import numpy as np
from scipy import signal

from synth import PAL, PERIODS

ROWS = 64


class Cell:
    __slots__ = ("sample", "note", "fx", "arg")

    def __init__(self, sample=None, note=None, fx=0, arg=0):
        self.sample, self.note, self.fx, self.arg = sample, note, fx, arg


class Song:
    def __init__(self, title, speed, bpm, channels=4):
        self.title, self.speed, self.bpm = title, speed, bpm
        self.samples = []  # synth.Sample, 1 based in the file
        self.patterns = []
        self.order = []

    def add(self, sample):
        self.samples.append(sample)
        return sample

    def pattern(self):
        p = [[Cell() for _ in range(4)] for _ in range(ROWS)]
        self.patterns.append(p)
        self.order.append(len(self.patterns) - 1)
        return p

    def set_tempo(self):
        """
        Fxx (BPM) on the first row. Speed 6 is what ptplayer starts with. The
        row's volume command may go when it only repeats the sample's volume.
        """
        assert self.speed == 6
        first = self.patterns[self.order[0]][0][:2]
        for slack in (-1, 0, 8, 16):
            for cell in first:
                free = not cell.fx and not cell.arg
                close = (cell.fx == 0xC and cell.sample
                         and abs(cell.arg - cell.sample.volume) <= slack)
                if free or close:
                    cell.fx, cell.arg = 0xF, self.bpm
                    return
        raise ValueError("no room for the tempo")

    def seconds(self):
        return len(self.order) * ROWS * self.speed * 2.5 / self.bpm

    def tobytes(self):
        used = {c.sample for p in self.patterns for r in p for c in r if c.sample}
        samples = [s for s in self.samples if s in used]
        assert len(samples) <= 31
        number = {s: i + 1 for i, s in enumerate(samples)}
        out = bytearray(self.title.encode()[:19].ljust(20, b"\0"))
        for i in range(31):
            if i < len(samples):
                s = samples[i]
                assert len(s.data) % 2 == 0 and len(s.data) < 131070
                start, length = s.loop if s.loop else (0, 2)
                assert start % 2 == 0 and length % 2 == 0
                out += s.name.encode()[:21].ljust(22, b"\0")
                out += (len(s.data) // 2).to_bytes(2, "big")
                out += bytes((0, s.volume))
                out += (start // 2).to_bytes(2, "big") + (length // 2).to_bytes(2, "big")
            else:
                out += bytes(22) + bytes((0, 0, 0, 0, 0, 0, 0, 1))
        out += bytes((len(self.order), 127))
        out += bytes(self.order).ljust(128, b"\0")
        out += b"M.K."
        for p in self.patterns:
            for row in p:
                for c in row:
                    n = number[c.sample] if c.sample else 0
                    period = PERIODS[c.note] if c.note is not None else 0
                    out += bytes(((n & 0xF0) | (period >> 8), period & 0xFF,
                                  ((n & 0x0F) << 4) | c.fx, c.arg))
        for s in samples:
            out += s.data.tobytes()
        return bytes(out)


def parse(raw):
    assert raw[1080:1084] == b"M.K."
    samples = []
    for i in range(31):
        h = raw[20 + i * 30:50 + i * 30]
        word = lambda a: int.from_bytes(h[a:a + 2], "big")
        samples.append(dict(name=h[:22].rstrip(b"\0").decode(), length=word(22) * 2,
                            finetune=h[24], volume=h[25], start=word(26) * 2,
                            loop=word(28) * 2))
    length = raw[950]
    order = list(raw[952:952 + length])
    count = max(raw[952:1080]) + 1
    patterns = []
    pos = 1084
    for _ in range(count):
        p = []
        for r in range(ROWS):
            row = []
            for c in range(4):
                a, b, cc, d = raw[pos:pos + 4]
                pos += 4
                row.append(((a & 0xF0) | (cc >> 4), ((a & 0x0F) << 8) | b, cc & 0x0F, d))
            p.append(row)
        patterns.append(p)
    for s in samples:
        s["offset"] = pos
        s["data"] = np.frombuffer(raw[pos:pos + s["length"]], np.int8)
        pos += s["length"]
    return dict(samples=samples, order=order, patterns=patterns, end=pos, size=len(raw))


OVERSAMPLE = 4
RATE = 44100


def render(raw, loops=1, master=64, tail=0.0):
    """
    Four channel stems at 44.1 kHz, scaled so that a full scale sample at volume
    64 is 1.0. Zero order hold, like Paula. Returns (4, n) array.
    """
    mod = parse(raw)
    hi = RATE * OVERSAMPLE
    speed, bpm = 6, 125
    ticks = []  # (start time, per channel (period, volume, trigger sample or None))
    state = [dict(sample=None, period=428, note=0, volume=0, out=428) for _ in range(4)]
    time = 0.0
    events = [[] for _ in range(4)]
    for _ in range(loops):
        for index in mod["order"]:
            for row in mod["patterns"][index]:
                for n, period, fx, arg in row:
                    if fx == 0xF:
                        if arg < 32:
                            speed = arg
                        else:
                            bpm = arg
                for tick in range(speed):
                    for ch, (n, period, fx, arg) in enumerate(row):
                        st = state[ch]
                        trigger = None
                        if tick == 0:
                            if n:
                                st["sample"] = n - 1
                                st["volume"] = mod["samples"][n - 1]["volume"]
                            if period:
                                st["period"] = period
                                st["note"] = PERIODS.index(period)
                                trigger = st["sample"]
                            if fx == 0xC:
                                st["volume"] = min(arg, 64)
                        elif fx == 0xA:
                            st["volume"] = max(0, min(64, st["volume"] + (arg >> 4) - (arg & 15)))
                        out = st["period"]
                        if fx == 0 and arg and tick:
                            # ptplayer's table: 1 and 0 take x, -1 takes y
                            step = arg >> 4 if (0, 1, -1)[tick % 3] >= 0 else arg & 15
                            if st["note"] + step < 36:
                                out = PERIODS[st["note"] + step]
                        events[ch].append((time, out, st["volume"], trigger))
                    time += 2.5 / bpm
    total = int((time + tail) * hi)
    stems = np.zeros((4, total), np.float32)
    for ch in range(4):
        data = None
        pos = 0.0
        ev = events[ch]
        for i, (start, period, volume, trigger) in enumerate(ev):
            a = int(start * hi)
            b = int(ev[i + 1][0] * hi) if i + 1 < len(ev) else total
            if trigger is not None:
                s = mod["samples"][trigger]
                data = s["data"].astype(np.float32) / 128.0
                looped = s["loop"] > 2
                begin, size = s["start"], s["loop"]
                pos = 0.0
            if data is None:
                continue
            step = PAL / period / hi
            where = pos + step * np.arange(b - a)
            pos += step * (b - a)
            if looped:
                over = where >= len(data)
                where[over] = begin + (where[over] - len(data)) % size
                if pos >= len(data):
                    pos = begin + (pos - len(data)) % size
                stems[ch, a:b] = data[where.astype(int)] * (volume * master // 64) / 64.0
            else:
                valid = where < len(data)
                seg = np.zeros(b - a, np.float32)
                seg[valid] = data[where[valid].astype(int)]
                stems[ch, a:b] = seg * (volume * master // 64) / 64.0
    return np.stack([signal.resample_poly(s, 1, OVERSAMPLE).astype(np.float32) for s in stems])
