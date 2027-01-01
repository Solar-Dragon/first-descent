#!/usr/bin/env python3
"""
Writes the game's two songs into res/music/ (needs numpy and scipy): the title
song on all four channels, the flight song on channels 0 and 1 only, which
leaves 2 and 3 to the sound effects, and the instruments both of them use.
Own composition and synthesis; dark synthwave in E minor.

Time is counted in bars of 16 steps (sixteenths); a ProTracker pattern holds
four bars. Melodies are strings of "step:note:length" per bar. Channel 0 plays
drums and bass (baked together), channel 1 chords, lead and echo; the title
adds a pad on 2 and an arpeggio and echoes on 3.
"""
import pathlib

import synth as s
from mod import Song, ROWS, sample_pack
from synth import midi

OUT = pathlib.Path(__file__).resolve().parents[2] / "res" / "music"
DRUMS, LEAD = 0, 1
PAD, ECHO = 2, 3  # title only


class Writer(Song):
    # lifts everything which is not drums and bass
    gain = 1.45

    def __init__(self, title, bpm, bank):
        super().__init__(title, bpm, bank)
        self.held = set()

    def busy(self, ch, bar, step):
        """Is a melody note still held there?"""
        return (ch, bar * 16 + step) in self.held

    def bars(self, count):
        for _ in range(count // 4):
            self.pattern()

    def cell(self, ch, bar, step):
        row = bar * 16 + step
        if row >= len(self.order) * ROWS:
            return None
        return self.patterns[self.order[row // ROWS]][row % ROWS][ch]

    def put(self, ch, bar, step, sample, note=None, vol=None, force=False):
        c = self.cell(ch, bar, step)
        if c is None or (c.sample and not force):
            return False
        c.sample = sample
        c.note = sample.at if note is None else sample.index(midi(note) if isinstance(note, str) else note)
        if vol is not None and ch != DRUMS:
            vol = min(64, round(vol * self.gain))
        c.fx, c.arg = (0xC, vol) if vol is not None else (0, 0)
        return True

    def release(self, ch, bar, step, fx=0xC, arg=0):
        """Ends a looped note, unless another one starts there."""
        c = self.cell(ch, bar, step)
        if c is not None and not c.sample and not c.fx and not c.arg:
            c.fx, c.arg = fx, arg

    def melody(self, ch, bar, text, sample, vol):
        out = []
        for item in text.split():
            step, note, length = item.split(":")
            step, length = int(step), int(length)
            m = midi(note)
            self.put(ch, bar, step, sample, m, vol, force=True)
            self.held.update((ch, bar * 16 + step + k) for k in range(length))
            if sample.loop:
                # a short fade over the tail of the note, then silence
                for k in range(max(1, length - 2), length):
                    self.release(ch, bar, step + k, 0xA, 0x01 if length > 6 else 0x02)
                self.release(ch, bar, step + length)
            out.append((step, m))
        return out

    def echo(self, ch, bar, notes, sample, vol, delay):
        """Repeats the notes later and quieter wherever the channel is free."""
        for step, m in notes:
            row = bar * 16 + step + delay
            if not self.busy(ch, row // 16, row % 16) and self.put(
                    ch, row // 16, row % 16, sample, m, vol):
                if sample.loop:
                    self.release(ch, (row + 2) // 16, (row + 2) % 16)

    def drums(self, bar, pattern, root, kit, level=64):
        """
        K kick, S snare, H hat (all with the bass note under them), b bass,
        o bass an octave up, - cut, . let ring.
        """
        assert len(pattern) == 16, pattern
        for step, k in enumerate(pattern):
            if k in "KSH":
                volume = {"K": 54, "S": 52, "H": 39}[k] * level // 64
                self.put(DRUMS, bar, step, kit[k][root], vol=volume, force=True)
            elif k in "bo":
                m = midi(root) + (12 if k == "o" else 0)
                # quieter right after a kick: the pumping
                volume = 24 if step % 4 == 1 else 32
                self.put(DRUMS, bar, step, kit["bass"], m, volume * level // 64, force=True)
            elif k == "-":
                self.release(DRUMS, bar, step)


ROOTS = {"Em": "E2", "C": "C2", "D": "D2", "Bm": "B1", "B": "B1"}
STAB = {"Em": ("E3", "m"), "C": ("C3", "M"), "D": ("D3", "M"),
        "Bm": ("B2", "m"), "B": ("B2", "M")}
# the hook: B - E up a fourth, D, back to B
HOOK = ("0:B4:3 3:E5:3 6:D5:2 8:B4:5 14:G4:2",
        "0:C5:3 3:E5:3 6:G4:6 14:G4:2",
        "0:A4:3 3:D5:3 6:F#5:2 8:E5:4 12:D5:2 14:A4:2",
        "0:B4:6 8:F#4:4 12:A4:4")
HOOK_END = "0:D5:3 3:F#5:3 6:B5:6 12:F#5:2 14:D5:2"
VERSE = ("0:E4:4 4:G4:4 10:C5:6",
         "0:F#4:4 4:A4:4 10:D5:6",
         "0:B4:10 12:A4:2 14:G4:2",
         "0:E4:6 8:G4:2 10:A4:2 12:B4:4")


class Instruments:
    """One bank for both songs, in the order of the sample numbers."""

    def __init__(self):
        self.bank = []
        kinds = (("K", "kick", 0.2), ("S", "snare", 0.2), ("H", "hat", 0.12))
        self.kit = {letter: {r: self.add(s.combo("%s %s" % (kind, r), kind, r, seconds))
                             for r in sorted(set(ROOTS.values()))}
                    for letter, kind, seconds in kinds}
        self.kit["bass"] = self.add(s.looped(
            "bass", "C2", s.saw_partials(3, (0.65, 0.75, 0.5, 0.3, 0.2, 0.14, 0.1, 0.07, 0.05)), 3))
        # 96 periods in the loop: one more or less is a detune of 18 cents
        swell = lambda t: 1.0 + 0.5 * (1 - t / t[-1])
        pulse = s.pulse_partials(96, 8, 0.32, 0.45) + s.pulse_partials(96, 3, 0.5, 0.6, voice=1, amp=0.3)
        self.lead = self.add(s.looped("lead", "C4", pulse, 96, attack=0.05,
                                      attack_env=swell, drive=1.6))
        # The same with the octave above, for where the song is to open up
        self.wide = self.add(s.looped(
            "lead wide", "C4", pulse + s.pulse_partials(192, 6, 0.25, 0.3, amp=0.7)
            + s.pulse_partials(95, 4, 0.5, 0.6, amp=0.35),
            96, attack=0.05, attack_env=swell, drive=2.8, peak=127.0))
        self.stabs = {q: self.add(s.stab("stab " + q, "C3", (0, 3 if q == "m" else 4, 7, 12),
                                         0.34, 0.12, 2400))
                      for q in "mM"}
        self.pads = {q: self.add(s.looped(
            "pad " + q, "C3", s.chord_partials(96, (0, 3 if q == "m" else 4, 7), 7, 1.5),
            96, attack=0.25, attack_env=lambda t: t / t[-1])) for q in "mM"}
        self.crash = self.add(s.crash("crash", 0.5))
        self.rise = self.add(s.riser("riser", 0.87, 300, 1500))

    def add(self, sample):
        self.bank.append(sample)
        return sample


def stab(song, ch, bar, step, chord, ins, vol):
    root, q = STAB[chord]
    if not song.busy(ch, bar, step):
        song.put(ch, bar, step, ins.stabs[q], root, vol)


def flight(ins):
    song = Writer("first descent", 138, ins.bank)
    kit, lead, wide = ins.kit, ins.lead, ins.wide
    song.bars(32)
    main = "KbHoSbHoKbHoSbHo"
    fill = "KbHoSbHoKbSbSbSS"
    prog = ["Em", "C", "D", "Bm"]

    # 0-3: groove with stabs, hint of the hook in the last bar
    for i, ch in enumerate(prog):
        song.drums(i, main if i < 3 else fill, ROOTS[ch], kit)
        for step, v in ((0, 36), (3, 27), (6, 31), (10, 24)):
            stab(song, LEAD, i, step, ch, ins, v)
    song.melody(LEAD, 3, "12:G4:2 14:A4:2", lead, 38)
    # 4-11: the hook, then its variation
    for n, base in enumerate((4, 8)):
        for i, ch in enumerate(prog):
            bar = base + i
            song.drums(bar, main if i < 3 else fill, ROOTS[ch], kit, level=58)
            text = HOOK_END if (n == 1 and i == 3) else HOOK[i]
            notes = song.melody(LEAD, bar, text, lead, 37)
            stab(song, LEAD, bar, 13 if i < 2 else 2, ch, ins, 24)
            song.echo(LEAD, bar, notes, lead, 12, 2)
    # 12-19: the second theme, stabs on the off beats
    verse = "KbbHSbHbKbbHSbHo"
    for n, base in enumerate((12, 16)):
        for i, ch in enumerate(["C", "D", "Em", "Em"]):
            bar = base + i
            song.drums(bar, verse if not (n == 1 and i == 3) else fill, ROOTS[ch], kit)
            notes = song.melody(LEAD, bar, VERSE[i], lead, 39)
            for step in (2, 8) if n == 0 else (2, 6, 8):
                stab(song, LEAD, bar, step, ch, ins, 28)
            song.echo(LEAD, bar, notes, lead, 13, 3 if n == 0 else 2)
    # 20-23: break, the hook thins out over a half time pulse
    for i, ch in enumerate(prog):
        bar = 20 + i
        song.drums(bar, "K..b..b.H..b..b." if i < 3 else "K..b..b.S..bS.SS",
                   ROOTS[ch], kit)
        stab(song, LEAD, bar, 0, ch, ins, 38)
        stab(song, LEAD, bar, 6, ch, ins, 17)
        if i in (1, 3):
            notes = song.melody(LEAD, bar, "8:B4:2 11:E5:2 14:D5:2", lead, 30)
            song.echo(LEAD, bar, notes, lead, 11, 2)
    # 24-27: build, chord tones climbing, louder and denser with every bar
    climb = (("C", "G4 C5 E5 G5"), ("C", "C5 E5 G5 C5"), ("D", "A4 D5 F#5 A5"),
             ("B", "B4 D#5 F#5 B5"))
    for i, (ch, tones) in enumerate(climb):
        bar = 24 + i
        song.drums(bar, ("KbbbKbbbKbbbKbbb", "KbbbKbbbKbbbKbbb",
                         "KbHbKbHbKbHbKbHb", "KHKHKHKHSSSSSSSS")[i], ROOTS[ch], kit,
                   level=(48, 54, 60, 64)[i])
        tones = tones.split()
        steps = (range(0, 16, 2), range(0, 16, 2), range(16), range(8))[i]
        for k, step in enumerate(steps):
            song.put(LEAD, bar, step, lead if i < 2 else wide, tones[k % 4],
                     24 + i * 6 + k // 2)
        if i < 2:
            stab(song, LEAD, bar, 15, ch, ins, 36)
    song.put(LEAD, 27, 8, ins.rise, "C4", 44, force=True)
    # 28-31: the hook once more, fuller, and the way back
    for i, ch in enumerate(prog):
        bar = 28 + i
        song.drums(bar, "KHHoSHHoKHHoSHHo" if i < 3 else "KHHoSHHoKHKHSHSS", ROOTS[ch], kit)
        text = "0:B4:6 8:F#4:3 11:A4:3" if i == 3 else HOOK[i]
        notes = song.melody(LEAD, bar, text, wide, 44)
        stab(song, LEAD, bar, 13 if i < 2 else 2, ch, ins, 36)
        song.echo(LEAD, bar, notes, wide, 24, 2)
    # a crash opens it, ringing over the first beat
    song.put(DRUMS, 28, 0, ins.crash, vol=50, force=True)
    for step in (1, 2, 3):
        c = song.cell(DRUMS, 28, step)
        c.sample, c.note, c.fx, c.arg = None, None, 0, 0
    stab(song, LEAD, 31, 14, "Bm", ins, 38)
    song.set_tempo()
    return song


def title(ins):
    song = Writer("first descent title", 112, ins.bank)
    kit, lead, wide = ins.kit, ins.lead, ins.wide
    song.bars(16)
    prog = ["Em", "C", "D", "Bm"] * 3 + ["C", "D", "Em", "B"]
    for bar, ch in enumerate(prog):
        root, q = STAB[ch]
        song.put(PAD, bar, 0, ins.pads[q], root, 30 if bar < 4 else 27)
        # slow arpeggio of the chord on the fourth voice
        m = midi(root) + 12
        third = 3 if q == "m" else 4
        for k, off in enumerate((0, 7, 12, 12 + third, 19, 12 + third, 12, 7)):
            if bar >= 8 or (bar >= 2 and bar < 4):
                song.put(ECHO, bar, k * 2, lead, m + off, 9 if bar < 4 else 11)
                song.release(ECHO, bar, k * 2 + 1, 0xA, 0x03)
    # intro: low pulse only, the hook's first notes far away
    for bar, ch in enumerate(prog[:4]):
        song.drums(bar, "K.......b......." if bar < 3 else "K...b...S.S.SSSS",
                   ROOTS[ch], kit, level=52)
    for bar in (1, 3):
        notes = song.melody(LEAD, bar, "0:B4:3 3:E5:3 6:D5:8", lead, 24)
        song.echo(ECHO, bar, notes, lead, 11, 3)
    # the hook in half time, twice, the second time fuller, with the other ending
    for base in (4, 8):
        for i, ch in enumerate(prog[:4]):
            bar = base + i
            if base == 4:
                pattern = "K..b..b.S..b..b." if i < 3 else "K..b..b.S..bS.SS"
            else:
                pattern = "K.HbH.bHS.HbH.bH" if i < 3 else "K.HbH.bHS.HbSHSS"
            song.drums(bar, pattern, ROOTS[ch], kit, level=56 if base == 4 else 64)
            voice = lead if base == 4 else wide
            text = HOOK_END if (base == 8 and i == 3) else HOOK[i]
            notes = song.melody(LEAD, bar, text, voice, 36 if base == 4 else 44)
            song.echo(ECHO, bar, notes, voice, 12 if base == 4 else 22, 3)
    # grand close and back to the start
    closing = ("0:E5:6 6:G5:6 12:E5:4", "0:F#5:6 6:A5:6 12:F#5:4",
               "0:B5:8 8:G5:4 12:E5:4", "0:F#5:8 8:D#5:4 12:B4:3")
    for i, ch in enumerate(["C", "D", "Em", "B"]):
        bar = 12 + i
        song.drums(bar, "K.HbK.HbS.HbK.bH" if i < 3 else "K..b..b.SSSSSSSS",
                   ROOTS[ch], kit)
        song.melody(LEAD, bar, closing[i], wide, 44)
        for step in (0, 6):
            stab(song, PAD if step else ECHO, bar, step + 3, ch, ins, 20)
    for bar in (4, 8, 12):
        song.put(ECHO, bar, 0, ins.crash, vol=30, force=True)
    song.set_tempo()
    return song


def songs():
    ins = Instruments()
    return ins.bank, {"title": title(ins), "flight": flight(ins)}


def main():
    OUT.mkdir(exist_ok=True)
    bank, made = songs()
    (OUT / "music.samplepack").write_bytes(sample_pack(bank))
    for name, song in made.items():
        (OUT / (name + ".mod")).write_bytes(song.tobytes())
        print(name, "%.1f s, %d bytes" % (song.seconds(), len(song.tobytes())))
    print("%d samples, %d bytes" % (len(bank), sum(len(s.data) for s in bank)))


if __name__ == "__main__":
    main()
