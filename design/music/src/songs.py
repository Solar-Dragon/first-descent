"""
The three demo styles, written by hand as note data.

Time is counted in bars of 16 steps (sixteenths); a ProTracker pattern holds
four bars. Melodies are strings of "step:note:length" per bar. Flight songs use
channels 0 and 1 only: 0 = drums and bass (baked together), 1 = chords, lead and
echo. Titles use all four.
"""
import synth as s
from mod import Song, Cell, ROWS
from synth import midi

DRUMS, LEAD = 0, 1
PAD, ECHO = 2, 3  # title only


class Writer(Song):
    # lifts everything which is not drums and bass
    gain = 1.45

    def busy(self, ch, bar, step):
        """Is a melody note still held there?"""
        return (ch, bar * 16 + step) in self.__dict__.setdefault("held", set())

    def bars(self, count):
        for _ in range(count // 4):
            self.pattern()

    def cell(self, ch, bar, step):
        row = bar * 16 + step
        if row >= len(self.order) * ROWS:
            return None
        return self.patterns[self.order[row // ROWS]][row % ROWS][ch]

    def put(self, ch, bar, step, sample, note=None, vol=None, fx=0, arg=0, force=False):
        c = self.cell(ch, bar, step)
        if c is None or (c.sample and not force):
            return False
        c.sample = sample
        c.note = sample.at if note is None else sample.index(midi(note) if isinstance(note, str) else note)
        if vol is not None and ch != DRUMS:
            vol = min(64, round(vol * self.gain))
        c.fx, c.arg = (0xC, vol) if vol is not None else (fx, arg)
        return True

    def release(self, ch, bar, step, fx=0xC, arg=0):
        """Ends a looped note, unless another one starts there."""
        c = self.cell(ch, bar, step)
        if c is not None and not c.sample and not c.fx and not c.arg:
            c.fx, c.arg = fx, arg

    def melody(self, ch, bar, text, sample, vol, shift=0, gate=True):
        out = []
        for item in text.split():
            step, note, length = item.split(":")
            step, length = int(step), int(length)
            m = midi(note) + shift
            self.put(ch, bar, step, sample, m, vol, force=True)
            self.busy(ch, bar, step)
            self.held.update((ch, bar * 16 + step + k) for k in range(length))
            if sample.loop and gate:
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

    def drums(self, bar, pattern, root, kit, octave=12, fifth=7, ch=DRUMS, level=64):
        """
        K kick, S snare, H hat (all with the bass note under them), b bass,
        o bass an octave up, f bass a fifth up, - cut, . let ring.
        """
        assert len(pattern) == 16, pattern
        for step, k in enumerate(pattern):
            if k in "KSH":
                sample = kit[k][root]
                volume = {"K": 56, "S": 52, "H": 38}[k] * level // 64
                self.put(ch, bar, step, sample, vol=volume, force=True)
            elif k in "bof":
                m = midi(root) + {"b": 0, "o": octave, "f": fifth}[k]
                # quieter right after a kick: the pumping
                volume = 26 if step % 4 == 1 else 34
                self.put(ch, bar, step, kit["bass"], m, volume * level // 64, force=True)
            elif k == "-":
                self.release(ch, bar, step)

    def arp(self, ch, bar, step, length, sample, note, chord, vol, fade=3):
        """A chord as ProTracker arpeggio: note + 0xy for `length` steps."""
        self.put(ch, bar, step, sample, note, fx=0, arg=chord)
        c = self.cell(ch, bar, step)
        if c.sample is not sample or c.arg != chord or c.note != sample.index(midi(note)):
            return
        # the trigger row carries the arpeggio, so the volume comes from the
        # sample; later rows alternate arpeggio and volume steps
        for k in range(1, length):
            x = self.cell(ch, bar, step + k)
            if x is None or x.sample:
                break
            if k == length - 1:
                x.fx, x.arg = 0xA, fade
            else:
                x.fx, x.arg = 0, chord
        x = self.cell(ch, bar, step + length)
        if x is not None and not x.sample and not x.fx and not x.arg:
            x.fx, x.arg = 0xC, 0


def kit(prefix, roots, bass_base="C2", seconds=0.22, **kw):
    out = {}
    for letter, kind in (("K", "kick"), ("S", "snare"), ("H", "hat")):
        out[letter] = {r: s.combo("%s %s %s" % (prefix, kind, r), kind, r,
                                  seconds if kind != "hat" else seconds * 0.6, **kw)
                       for r in roots}
    return out


def add_kit(song, k, bass):
    k["bass"] = bass
    for letter in "KSH":
        for sample in k[letter].values():
            song.add(sample)
    song.add(bass)
    return k


# =============================================================================
# A: dark synthwave / arcade action, E minor, 138 BPM
# =============================================================================
A_ROOTS = {"Em": "E2", "C": "C2", "D": "D2", "Bm": "B1", "B": "B1"}
A_STAB = {"Em": ("E3", "m"), "C": ("C3", "M"), "D": ("D3", "M"),
          "Bm": ("B2", "m"), "B": ("B2", "M")}
# the hook: B - E up a fourth, D, back to B
A_HOOK = ("0:B4:3 3:E5:3 6:D5:2 8:B4:5 14:G4:2",
          "0:C5:3 3:E5:3 6:G4:6 14:G4:2",
          "0:A4:3 3:D5:3 6:F#5:2 8:E5:4 12:D5:2 14:A4:2",
          "0:B4:6 8:F#4:4 12:A4:4")
A_HOOK_END = "0:D5:3 3:F#5:3 6:B5:6 12:F#5:2 14:D5:2"
A_VERSE = ("0:E4:4 4:G4:4 10:C5:6",
           "0:F#4:4 4:A4:4 10:D5:6",
           "0:B4:10 12:A4:2 14:G4:2",
           "0:E4:6 8:G4:2 10:A4:2 12:B4:4")


def a_instruments(song):
    bass = s.looped("A bass", "C2", s.saw_partials(3, 9, 1.25), 3)
    drums = add_kit(song, kit("A", sorted(set(A_ROOTS.values()))), bass)
    # 96 periods in the loop: one more or less is a detune of 18 cents
    lead = s.looped("A lead", "C4", s.pulse_partials(96, 8, 0.32, 0.45)
                    + s.pulse_partials(96, 3, 0.5, 0.6, voice=1, amp=0.3),
                    96, attack=0.05,
                    attack_env=lambda t: 1.0 + 0.5 * (1 - t / t[-1]))
    song.add(lead)
    stabs = {q: song.add(s.stab("A stab " + q, "C3", (0, 3 if q == "m" else 4, 7, 12),
                                0.34, 0.12, 1800))
             for q in "mM"}
    return drums, lead, stabs


def a_stab(song, ch, bar, step, chord, stabs, vol):
    root, q = A_STAB[chord]
    if not song.busy(ch, bar, step):
        song.put(ch, bar, step, stabs[q], root, vol)


def a_flight():
    song = Writer("first descent A", 6, 138)
    drums, lead, stabs = a_instruments(song)
    roll = song.add(s.snare_roll_hit("A roll"))
    rise = song.add(s.riser("A riser", 0.87, 300, 1500, volume=30))
    song.bars(32)
    main = "KbHoSbHoKbHoSbHo"
    fill = "KbHoSbHoKbSbSbSS"
    prog = ["Em", "C", "D", "Bm"]

    # 0-3: groove with stabs, hint of the hook in the last bar
    for i, ch in enumerate(prog):
        song.drums(i, main if i < 3 else fill, A_ROOTS[ch], drums)
        for step, v in ((0, 30), (3, 22), (6, 26), (10, 20)):
            a_stab(song, LEAD, i, step, ch, stabs, v)
    song.melody(LEAD, 3, "12:G4:2 14:A4:2", lead, 30)
    # 4-11: the hook, then its variation
    for n, base in enumerate((4, 8)):
        for i, ch in enumerate(prog):
            bar = base + i
            song.drums(bar, main if i < 3 else fill, A_ROOTS[ch], drums)
            text = A_HOOK_END if (n == 1 and i == 3) else A_HOOK[i]
            notes = song.melody(LEAD, bar, text, lead, 34)
            a_stab(song, LEAD, bar, 13 if i < 2 else 2, ch, stabs, 20)
            song.echo(LEAD, bar, notes, lead, 11, 2)
    # 12-19: the second theme, stabs on the off beats
    verse = "KbbHSbHbKbbHSbHo"
    for n, base in enumerate((12, 16)):
        for i, ch in enumerate(["C", "D", "Em", "Em"]):
            bar = base + i
            song.drums(bar, verse if not (n == 1 and i == 3) else fill, A_ROOTS[ch], drums)
            notes = song.melody(LEAD, bar, A_VERSE[i], lead, 30)
            for step in (2, 8) if n == 0 else (2, 6, 8):
                a_stab(song, LEAD, bar, step, ch, stabs, 22)
            song.echo(LEAD, bar, notes, lead, 10, 3 if n == 0 else 2)
    # 20-23: break, the hook thins out over a half time pulse
    for i, ch in enumerate(prog):
        bar = 20 + i
        song.drums(bar, "K..b..b.H..b..b." if i < 3 else "K..b..b.S..bS.SS",
                   A_ROOTS[ch], drums)
        a_stab(song, LEAD, bar, 0, ch, stabs, 32)
        a_stab(song, LEAD, bar, 6, ch, stabs, 14)
        if i in (1, 3):
            notes = song.melody(LEAD, bar, "8:B4:2 11:E5:2 14:D5:2", lead, 24)
            song.echo(LEAD, bar, notes, lead, 9, 2)
    # 24-27: build, chord tones climbing
    climb = (("C", "G4 C5 E5 G5"), ("C", "C5 E5 G5 C5"), ("D", "A4 D5 F#5 A5"),
             ("B", "B4 D#5 F#5 B5"))
    for i, (ch, tones) in enumerate(climb):
        bar = 24 + i
        song.drums(bar, ("KbbbKbbbKbbbKbbb", "KbbbKbbbKbbbKbbb",
                         "KbHbKbHbKbHbKbHb", "KbKbKbKbSSSSSSSS")[i], A_ROOTS[ch], drums)
        tones = tones.split()
        steps = range(0, 16, 2) if i < 3 else range(0, 8)
        for k, step in enumerate(steps):
            song.put(LEAD, bar, step, lead, tones[k % 4], 14 + i * 5 + k)
        if i < 3:
            a_stab(song, LEAD, bar, 15, ch, stabs, 30)
    song.put(LEAD, 27, 8, rise, "C4", 30, force=True)
    # 28-31: the hook once more, fuller, and the way back
    for i, ch in enumerate(prog):
        bar = 28 + i
        song.drums(bar, main if i < 3 else "KbHoSbHoKbKbSbSS", A_ROOTS[ch], drums)
        text = A_HOOK_END if i == 3 else A_HOOK[i]
        if i == 3:
            text = "0:B4:6 8:F#4:3 11:A4:3"
        notes = song.melody(LEAD, bar, text, lead, 38)
        a_stab(song, LEAD, bar, 13 if i < 2 else 2, ch, stabs, 24)
        song.echo(LEAD, bar, notes, lead, 14, 2)
    a_stab(song, LEAD, 31, 14, "Bm", stabs, 30)
    song.set_tempo()
    return song


def a_title():
    song = Writer("first descent A ttl", 6, 112)
    drums, lead, stabs = a_instruments(song)
    pads = {q: song.add(s.looped("A pad " + q, "C3",
                                 s.chord_partials(96, (0, 3 if q == "m" else 4, 7), 7, 1.5),
                                 96, attack=0.25, attack_env=lambda t: t / t[-1]))
            for q in "mM"}
    boom = song.add(s.crash("A crash", 0.5, volume=40))
    roll = song.add(s.snare_roll_hit("A roll"))
    song.bars(16)
    prog = ["Em", "C", "D", "Bm"] * 3 + ["C", "D", "Em", "B"]
    for bar, ch in enumerate(prog):
        root, q = A_STAB[ch]
        song.put(PAD, bar, 0, pads[q], root, 30 if bar < 4 else 26)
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
                   A_ROOTS[ch], drums, level=52)
    for bar in (1, 3):
        notes = song.melody(LEAD, bar, "0:B4:3 3:E5:3 6:D5:8", lead, 18)
        song.echo(ECHO, bar, notes, lead, 9, 3)
    # the hook in half time, twice, the second time with the other ending
    for base in (4, 8):
        for i, ch in enumerate(prog[:4]):
            bar = base + i
            song.drums(bar, "K..b..b.S..b..b." if i < 3 else "K..b..b.S..bS.SS",
                       A_ROOTS[ch], drums)
            text = A_HOOK_END if (base == 8 and i == 3) else A_HOOK[i]
            notes = song.melody(LEAD, bar, text, lead, 38)
            song.echo(ECHO, bar, notes, lead, 13, 3)
    # grand close and back to the start
    closing = ("0:E5:6 6:G5:6 12:E5:4", "0:F#5:6 6:A5:6 12:F#5:4",
               "0:B5:8 8:G5:4 12:E5:4", "0:F#5:8 8:D#5:4 12:B4:3")
    for i, ch in enumerate(["C", "D", "Em", "B"]):
        bar = 12 + i
        song.drums(bar, "K..bK..bS..bK.b." if i < 3 else "K..b..b.SSSSSSSS",
                   A_ROOTS[ch], drums)
        notes = song.melody(LEAD, bar, closing[i], lead, 40)
        for step in (0, 6):
            a_stab(song, PAD if step else ECHO, bar, step + 3, ch, stabs, 16)
    for bar in (4, 12):
        song.put(ECHO, bar, 0, boom, vol=30, force=True)
    song.set_tempo()
    return song


# =============================================================================
# B: demo scene techno, A minor, 140 BPM
# =============================================================================
B_ROOTS = {"Am": "A1", "F": "F2", "G": "G2", "E": "E2"}
# arpeggio: (note, 0xy)
B_ARP = {"Am": ("A4", 0x37), "F": ("F4", 0x47), "G": ("G4", 0x47), "E": ("E4", 0x47)}
# the hook: a double knock on the root, then the leap
B_HOOK = ("0:A4:2 3:A4:1 4:C5:2 6:E5:4 12:D5:2 14:C5:2",
          "0:A4:2 3:A4:1 4:C5:2 6:F5:4 12:E5:2 14:C5:2",
          "0:B4:2 3:B4:1 4:D5:2 6:G5:4 12:F5:2 14:D5:2",
          "0:E5:3 3:D5:3 6:B4:2 8:G#4:6")
B_HOOK_END = "0:G#4:2 3:B4:2 6:E5:2 8:G#5:4 12:B5:4"
B_SECOND = ("0:C5:6 8:A4:2 11:F4:4", "0:D5:6 8:B4:2 11:G4:4",
            "0:E5:3 3:C5:3 6:A4:8", "8:A4:2 10:B4:2 12:C5:2 14:D5:2")


def b_instruments(song):
    song.gain = 1.3
    bass = s.looped("B bass", "C2", s.saw_partials(3, 14, 1.05), 3)
    drums = add_kit(song, kit("B", sorted(set(B_ROOTS.values())), seconds=0.21,
                              kick_top=190.0, drive=2.0, bright=2.0, snare_tone=230.0), bass)
    chip = song.add(s.looped("B chip", "C4", s.pulse_partials(6, 7, 0.25, 0.4), 6))
    chip.volume = 31
    lead = s.looped("B lead", "C4", s.saw_partials(96, 7, 1.25, ((1, 0.4),)), 96,
                    attack=0.04, attack_env=lambda t: 1.6 - 0.6 * t / t[-1])
    song.add(lead)
    return drums, chip, lead


def b_arps(song, ch, bar, chord, chip, steps=((0, 2), (3, 2), (6, 2), (8, 2), (11, 2), (14, 2))):
    note, xy = B_ARP[chord]
    for step, length in steps:
        if not song.busy(ch, bar, step):
            while any(song.busy(ch, bar, step + k) for k in range(length)):
                length -= 1
            song.arp(ch, bar, step, length, chip, note, xy, None, fade=4)


def b_flight():
    song = Writer("first descent B", 6, 140)
    drums, chip, lead = b_instruments(song)
    roll = song.add(s.snare_roll_hit("B roll"))
    rise = song.add(s.riser("B riser", 0.86, 250, 1700, volume=30))
    song.bars(32)
    main = "KboHSboHKbofSboH"
    fill = "KboHSboHKbKbSbSS"
    prog = ["Am", "F", "G", "E"]
    for i, ch in enumerate(prog):
        song.drums(i, main if i < 3 else fill, B_ROOTS[ch], drums)
        b_arps(song, LEAD, i, ch, chip)
    for n, base in enumerate((4, 8)):
        for i, ch in enumerate(prog):
            bar = base + i
            song.drums(bar, main if i < 3 else fill, B_ROOTS[ch], drums)
            text = B_HOOK_END if (n == 1 and i == 3) else B_HOOK[i]
            song.melody(LEAD, bar, text, lead, 30)
            # arpeggios answer in the holes of the hook
            b_arps(song, LEAD, bar, ch, chip, ((2, 1), (10, 2)) if i < 3 else ((14, 2),))
    for n, base in enumerate((12, 16)):
        for i, ch in enumerate(["F", "G", "Am", "Am"]):
            bar = base + i
            pattern = "K.obS.obK.obS.ob" if n == 0 else main
            song.drums(bar, pattern if not (n == 1 and i == 3) else fill, B_ROOTS[ch], drums)
            if n == 0:
                b_arps(song, LEAD, bar, ch, chip,
                       ((0, 3), (3, 3), (6, 2), (8, 3), (11, 3), (14, 2)))
            else:
                notes = song.melody(LEAD, bar, B_SECOND[i], lead, 30)
                song.echo(LEAD, bar, notes, lead, 10, 2)
                b_arps(song, LEAD, bar, ch, chip, ((4, 2), (6, 2), (14, 2)))
    # 20-23: break, bass alone under sparse chords
    for i, ch in enumerate(prog):
        bar = 20 + i
        song.drums(bar, "b..b..b.b..b..b." if i < 3 else "b..b..b.K.K.KKKK",
                   B_ROOTS[ch], drums)
        b_arps(song, LEAD, bar, ch, chip, ((0, 7), (8, 2), (11, 2)))
        if i in (1, 3):
            song.melody(LEAD, bar, "13:A4:1 14:C5:2", lead, 22)
    # 24-27: build
    for i, ch in enumerate(["F", "F", "G", "E"]):
        bar = 24 + i
        song.drums(bar, ("KbbbKbbbKbbbKbbb", "KbbbKbbbKbbbKbbb",
                         "KboHKboHKboHKboH", "KbKbKbKbSSSSSSSS")[i], B_ROOTS[ch], drums)
        note, xy = B_ARP[ch]
        octave = note[:-1] + str(int(note[-1]) + (1 if i in (1, 3) else 0))
        for k, step in enumerate(range(0, 16, 2) if i < 2 else range(0, 16 if i == 2 else 8)):
            if i < 2:
                song.arp(LEAD, bar, step, 2, chip, octave, xy, None, fade=2)
            else:
                song.put(LEAD, bar, step, lead,
                         midi(note) + (0, xy >> 4, xy & 15, 12)[k % 4], 10 + k + (i - 2) * 8)
    song.put(LEAD, 27, 8, rise, "C4", 30, force=True)
    for i, ch in enumerate(prog):
        bar = 28 + i
        song.drums(bar, main if i < 3 else "KboHSboHKbSbSbSS", B_ROOTS[ch], drums)
        song.melody(LEAD, bar, B_HOOK[i], lead, 36)
        b_arps(song, LEAD, bar, ch, chip, ((2, 1), (10, 2)) if i < 3 else ((14, 2),))
    song.set_tempo()
    return song


def b_title():
    song = Writer("first descent B ttl", 6, 125)
    drums, chip, lead = b_instruments(song)
    pads = {q: song.add(s.looped("B pad " + q, "C3",
                                 s.chord_partials(96, (0, 3 if q == "m" else 4, 7), 6, 1.4),
                                 96, attack=0.2, attack_env=lambda t: t / t[-1]))
            for q in "mM"}
    pad_of = {"Am": ("A2", "m"), "F": ("F3", "M"), "G": ("G3", "M"), "E": ("E3", "M")}
    boom = song.add(s.crash("B crash", 0.5, volume=40))
    roll = song.add(s.snare_roll_hit("B roll"))
    song.bars(16)
    prog = ["Am", "F", "G", "E"] * 3 + ["F", "G", "E", "E"]
    for bar, ch in enumerate(prog):
        root, q = pad_of[ch]
        song.put(PAD, bar, 0, pads[q], root, 24)
        if bar < 4:
            b_arps(song, ECHO, bar, ch, chip, ((0, 3), (3, 3), (6, 2), (8, 3), (11, 3), (14, 2)))
        elif bar >= 8:
            b_arps(song, ECHO, bar, ch, chip, ((2, 2), (6, 2), (10, 2), (14, 2)))
    for bar in range(4):
        song.drums(bar, ("b.......b.......", "b.......b.......",
                         "b...b...b...b...", "K.K.K.K.SSSSSSSS")[bar],
                   B_ROOTS[prog[bar]], drums, level=54)
    for bar in (1, 3):
        notes = song.melody(LEAD, bar, "0:A4:2 3:A4:1 4:C5:2 6:E5:8", lead, 18)
        song.echo(ECHO, bar, notes, lead, 8, 3)
    for base in (4, 8):
        for i, ch in enumerate(prog[:4]):
            bar = base + i
            song.drums(bar, "KboHSboHKbofSboH" if i < 3 else "KboHSboHKbKbSbSS",
                       B_ROOTS[ch], drums)
            text = B_HOOK_END if (base == 8 and i == 3) else B_HOOK[i]
            notes = song.melody(LEAD, bar, text, lead, 36)
            song.echo(ECHO, bar, notes, lead, 12, 3)
    closing = ("0:C5:6 6:F5:6 12:A5:4", "0:D5:6 6:G5:6 12:B5:4",
               "0:G#5:8 8:E5:8", "0:B4:3 3:D5:3 6:E5:2 8:G#5:7")
    for i, ch in enumerate(["F", "G", "E", "E"]):
        bar = 12 + i
        song.drums(bar, "K..bK..bK..bK.bb" if i < 3 else "K.K.K.K.SSSSSSSS",
                   B_ROOTS[ch], drums)
        notes = song.melody(LEAD, bar, closing[i], lead, 38)
    for bar in (4, 12):
        song.put(ECHO, bar, 0, boom, vol=28, force=True)
    song.set_tempo()
    return song


# =============================================================================
# C: cold crystal cave, D minor, 100 BPM
# =============================================================================
C_ROOTS = {"Dm": "D2", "Bb": "A#1", "Gm": "G2", "A": "A1", "Eb": "D#2"}
C_PAD = {"Dm": ("D3", "m"), "Bb": ("A#2", "M"), "Gm": ("G2", "m"), "A": ("A2", "M"),
         "Eb": ("D#3", "M")}
# the hook: a bell which leaps a fifth and settles by steps
C_HOOK = ("0:D5:6 6:A5:2 8:F5:4 12:E5:4",
          "0:D5:6 6:F5:2 8:A#4:8",
          "0:D5:6 6:A#5:2 8:G5:4 12:F5:4",
          "0:E5:6 6:C#5:2 8:A4:8")
C_HOOK_END = "0:E5:3 3:G5:3 6:A5:2 8:C#6:8"


def c_instruments(song):
    song.gain = 1.55
    bass = s.looped("C bass", "C2", s.saw_partials(3, 6, 1.7), 3)
    drums = kit("C", sorted(set(C_ROOTS.values())), seconds=0.27,
                kick_top=120.0, kick_tau=0.09, drive=1.1, bright=9.0, at=16)
    add_kit(song, drums, bass)
    bell = song.add(s.bell("C bell", "C5", 0.85,
                           ((1.0, 1.0, 1.0), (2.0, 0.22, 0.6), (2.76, 0.3, 0.35),
                            (4.07, 0.12, 0.2)), 0.34))
    pads = {q: song.add(s.looped("C pad " + q, "C3",
                                 s.chord_partials(96, (0, 3 if q == "m" else 4, 7), 5, 1.9),
                                 96, attack=0.45, attack_env=lambda t: (t / t[-1]) ** 1.5))
            for q in "mM"}
    return drums, bell, pads


def c_pad(song, ch, bar, step, chord, pads, vol, fade_from=None, length=16):
    root, q = C_PAD[chord]
    ok = not song.busy(ch, bar, step) and song.put(ch, bar, step, pads[q], root, vol)
    if ok and fade_from is not None:
        for k in range(fade_from, length):
            if (k & 1) == 0:
                song.release(ch, bar, k, 0xA, 0x01)
    return ok


def c_flight():
    song = Writer("first descent C", 6, 100)
    drums, bell, pads = c_instruments(song)
    rise = song.add(s.riser("C riser", 1.2, 200, 1300, volume=34))
    song.bars(20)
    prog = ["Dm", "Bb", "Gm", "A"]
    # 0-3: the pulse wakes, the hook half heard
    for i, ch in enumerate(prog):
        song.drums(i, "K..K....b.b.b.b.", C_ROOTS[ch], drums, level=58)
        c_pad(song, LEAD, i, 0, ch, pads, 20, fade_from=10)
        if i in (1, 3):
            song.put(LEAD, i, 10, bell, "D5" if i == 1 else "A4", 16)
            song.put(LEAD, i, 13, bell, "A5" if i == 1 else "E5", 9)
    # 4-7 and 8-11: the hook, then answered and with a tick
    for n, base in enumerate((4, 8)):
        for i, ch in enumerate(prog):
            bar = base + i
            pattern = "K..Kb.b.b.b.b.b." if n == 0 else "K.bKH.b.K.b.H.bb"
            song.drums(bar, pattern, C_ROOTS[ch], drums)
            text = C_HOOK_END if (n == 1 and i == 3) else C_HOOK[i]
            notes = song.melody(LEAD, bar, text, bell, 34)
            song.echo(LEAD, bar, notes, bell, 12, 3)
            c_pad(song, LEAD, bar, 14, ch, pads, 16)
    # 12-15: tension, no kick, the half step Dm - Eb
    for i, ch in enumerate(["Dm", "Eb", "Dm", "Eb"]):
        bar = 12 + i
        song.drums(bar, ("b.b.b.b.b.b.b.b.", "b.b.b.b.b.b.b.b.",
                         "bbbbbbbbbbbbbbbb", "bbbbbbbbK.K.KKKK")[i], C_ROOTS[ch], drums,
                   level=44 + 6 * i)
        c_pad(song, LEAD, bar, 0, ch, pads, 24 + 3 * i)
        high = ("A5", "A#5", "A5", "A#5")[i]
        for k, step in enumerate((8, 11, 14)[: 2 + (i > 1)]):
            song.put(LEAD, bar, step, bell, high, 18 - 5 * k)
    song.put(LEAD, 15, 8, rise, "C4", 34, force=True)
    # 16-19: the hook over a steady beat, and back into the pulse
    for i, ch in enumerate(prog):
        bar = 16 + i
        song.drums(bar, "K.bbS.bbK.bbS.bb" if i < 3 else "K.bbS.bbK...b.b.",
                   C_ROOTS[ch], drums)
        notes = song.melody(LEAD, bar, C_HOOK[i], bell, 40)
        song.echo(LEAD, bar, notes, bell, 16, 3)
        c_pad(song, LEAD, bar, 14, ch, pads, 20)
    song.set_tempo()
    return song


def c_title():
    song = Writer("first descent C ttl", 6, 84)
    drums, bell, pads = c_instruments(song)
    rise = song.add(s.riser("C riser", 1.2, 200, 1300, volume=34))
    ice = song.add(s.crash("C ice", 0.6, seed=21, volume=26))
    song.bars(12)
    prog = ["Dm", "Bb", "Gm", "A"] * 3
    for bar, ch in enumerate(prog):
        root, q = C_PAD[ch]
        song.put(PAD, bar, 0, pads[q], root, 30)
    for bar in range(4):
        song.drums(bar, "K..K............" if bar < 2 else "K..K....b...b...",
                   C_ROOTS[prog[bar]], drums, level=52)
    for bar, text in ((1, "0:D5:6 6:A5:8"), (3, "0:E5:6 6:C#5:8")):
        notes = song.melody(LEAD, bar, text, bell, 24)
        song.echo(ECHO, bar, notes, bell, 11, 3)
    for base in (4, 8):
        for i, ch in enumerate(prog[:4]):
            bar = base + i
            song.drums(bar, "K..Kb.b.b.b.b.b." if base == 4 else "K.bKS.bbK.bbS.bb",
                       C_ROOTS[ch], drums)
            text = C_HOOK_END if (base == 8 and i == 3) else C_HOOK[i]
            notes = song.melody(LEAD, bar, text, bell, 36)
            song.echo(ECHO, bar, notes, bell, 15, 3)
            if base == 8:
                # the hook again an octave lower, late: a canon in the ice
                song.echo(ECHO, bar, [(t, m - 12 if m >= 72 else m) for t, m in notes], bell, 12, 6)
    song.put(ECHO, 4, 0, ice, vol=24, force=True)
    song.put(ECHO, 8, 0, ice, vol=24, force=True)
    song.put(ECHO, 11, 9, rise, "C4", 28, force=True)
    song.set_tempo()
    return song


SONGS = {"a_flight": a_flight, "a_title": a_title, "b_flight": b_flight,
         "b_title": b_title, "c_flight": c_flight, "c_title": c_title}
