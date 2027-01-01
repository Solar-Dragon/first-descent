"""
ProTracker "M.K." writer and the sample pack of ACE's ptplayer, which lets both
songs share one copy of the instruments.
"""
from synth import PERIODS

ROWS = 64


class Cell:
    __slots__ = ("sample", "note", "fx", "arg")

    def __init__(self):
        self.sample, self.note, self.fx, self.arg = None, None, 0, 0


class Song:
    def __init__(self, title, bpm, bank):
        self.title, self.bpm = title, bpm
        self.bank = bank  # the samples of both songs, 1 based in the files
        self.patterns = []
        self.order = []

    def pattern(self):
        p = [[Cell() for _ in range(4)] for _ in range(ROWS)]
        self.patterns.append(p)
        self.order.append(len(self.patterns) - 1)

    def set_tempo(self):
        """
        Fxx (BPM) on the first row. Speed 6 is what ptplayer starts with. The
        row's volume command may go when it only repeats the sample's volume.
        """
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
        return len(self.order) * ROWS * 6 * 2.5 / self.bpm

    def tobytes(self, with_samples=False):
        """
        The module. Without samples, as the game loads it, they come from
        sample_pack(); with them it plays in any tracker.
        """
        assert len(self.bank) <= 31
        number = {s: i + 1 for i, s in enumerate(self.bank)}
        out = bytearray(self.title.encode()[:19].ljust(20, b"\0"))
        for i in range(31):
            if i < len(self.bank):
                s = self.bank[i]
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
        if with_samples:
            for s in self.bank:
                out += s.data.tobytes()
        return bytes(out)


def sample_pack(bank):
    """ACE's sample pack, version 2, uncompressed."""
    out = bytearray((2, len(bank)))
    for s in bank:
        out += (len(s.data) // 2).to_bytes(2, "big")
        out += bytes(4)  # not compressed
        out += s.data.tobytes()
    return bytes(out)
