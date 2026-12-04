#!/usr/bin/env python3
"""Compose the title tune and write it as data for src/music.c.

    python3 tools/tune.py > src/music_data.c

The tune is original and is built on the callsign W3WIZ in Morse code.
With standard timing (dit 1, dah 3, gaps 1 / 3 / 7 units) the callsign and
its word gap come to exactly 64 units: four bars of sixteenth notes. Every
four-bar phrase of the tune is the callsign.

  A1  4 bars   the callsign alone, as high pings
  A2  4 bars   bass and kick join on the same rhythm
  B   8 bars   the band plays it as a riff (E minor, then C and D)
  C   8 bars   a slower melody on top; the callsign carries on underneath

Standard library only. Output format: see src/music_data.h.
"""
import sys

CALL = "W3WIZ"
MORSE = {"W": ".--", "3": "...--", "I": "..", "Z": "--.."}

BPM = 144
STEPS_PER_BEAT = 4            # a step is a sixteenth note = one Morse unit
TICK_HZ = 65536 / 66          # rate of the timer interrupt driving the player
BAR = 16
LOW_NOTE, HIGH_NOTE = 36, 95  # frequency table: C2 .. B6
PING = HIGH_NOTE              # the "key" sound of the intro

NAMES = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}
KICK, SNARE, TOM, CRASH, HAT, RIDE = 1, 2, 3, 4, 5, 6


def n(name):
    """'E4' or 'F#3' -> MIDI note number."""
    octave = int(name[-1])
    return 12 * (octave + 1) + NAMES[name[0]] + (1 if "#" in name else 0)


def call_rhythm():
    """[(start, length)] for every dit and dah of the callsign, in steps."""
    out, pos = [], 0
    for letter in CALL:
        for element in MORSE[letter]:
            length = 3 if element == "-" else 1
            out.append((pos, length))
            pos += length + 1
        pos += 2  # letter gap: 3 units in all
    assert pos - 3 + 7 == 4 * BAR, "callsign must fill four bars"
    return out


RHYTHM = call_rhythm()  # 17 elements


class Channel:
    def __init__(self):
        self.events = []  # (start step, length, value)

    def add(self, start, length, value):
        self.events.append((start, length, value))

    def call(self, start, pitches):
        """The callsign rhythm from `start`, one pitch per element (or one
        pitch for all of them)."""
        if isinstance(pitches, str):
            pitches = [pitches] * len(RHYTHM)
        assert len(pitches) == len(RHYTHM)
        for (pos, length), pitch in zip(RHYTHM, pitches):
            self.add(start + pos, length, n(pitch))

    def stream(self, total, encode):
        out, pos = [], 0

        def emit(value, count):
            while count > 0:
                out.extend((value, min(count, 255)))
                count -= min(count, 255)

        events = sorted(self.events)
        for i, (start, length, value) in enumerate(events):
            nxt = events[i + 1][0] if i + 1 < len(events) else total
            assert start >= pos, "overlapping notes"
            emit(0, start - pos)
            length = min(length, nxt - start)
            emit(encode(value), length)
            pos = start + length
        emit(0, total - pos)
        return out


def note_code(key):
    assert LOW_NOTE <= key <= HIGH_NOTE, key
    return key - LOW_NOTE + 1


def compose():
    pad, lead, bass, drums = Channel(), Channel(), Channel(), Channel()

    def bass_note(start, length, name):
        # the wave channel sounds an octave below the table entry
        bass.add(start, length, n(name) + 12)

    def beat(bar, fill=False):
        """One bar of rock drums; a snare fill on the last beat if asked."""
        s = bar * BAR
        for step, drum in ((0, KICK), (2, HAT), (4, SNARE), (6, HAT),
                           (8, KICK), (10, KICK), (12, SNARE), (14, HAT)):
            if not (fill and step >= 12):
                drums.add(s + step, 255, drum)
        if fill:
            for step, drum in ((12, SNARE), (13, SNARE), (14, TOM), (15, TOM)):
                drums.add(s + step, 255, drum)

    def eighths(bar, name):
        for step in range(0, BAR, 2):
            bass_note(bar * BAR + step, 2, name)

    # A1: the callsign alone
    lead.call(0, [f"{'B6'}"] * len(RHYTHM))
    for beat_no in range(0, 4 * BAR, 4):
        drums.add(beat_no, 255, RIDE)

    # A2: bass and kick join in on the same rhythm
    s = 4 * BAR
    lead.call(s, "B6")
    for pos, length in RHYTHM:
        bass_note(s + pos, length, "E2")
    for step in range(0, 4 * BAR, 4):
        drums.add(s + step, 255, KICK if step % 8 == 0 else HAT)
    for step, drum in ((60, SNARE), (61, SNARE), (62, TOM), (63, TOM)):
        drums.add(s + step, 255, drum)

    # B: the riff. One pitch per element:  W        3                 W        I     Z
    s = 8 * BAR
    lead.call(s, "E4 G4 A4   B4 A4 G4 E4 D4   E4 G4 A4   B4 B4   D5 B4 A4 G4".split())
    lead.call(s + 4 * BAR, "E4 G4 A4   B4 A4 G4 A4 B4   D5 B4 A4   G4 A4   B4 A4 G4 E4".split())
    for bar, root, fifth in ((0, "E2", "B4"), (1, "E2", "B4"), (2, "E2", "B4"), (3, "E2", "B4"),
                             (4, "C2", "G4"), (5, "C2", "G4"), (6, "D2", "A4"), (7, "D2", "A4")):
        eighths(8 + bar, root)
        pad.add((8 + bar) * BAR, BAR - 1, n(fifth))
        beat(8 + bar, fill=bar in (3, 7))
    drums.add(s, 255, CRASH)

    # C: a melody in long notes; the callsign moves to the quiet pad
    s = 16 * BAR
    chords = [("G2", "D4"), ("D2", "A3"), ("C2", "G3"), ("D2", "A3")] * 2
    for bar, (root, _) in enumerate(chords):
        eighths(16 + bar, root)
        beat(16 + bar, fill=bar in (3, 7))
    drums.add(s, 255, CRASH)
    for half in range(2):
        start = s + half * 4 * BAR
        pitches = []
        for pos, _ in RHYTHM:  # follow the chord of the bar each element is in
            pitches.append(chords[half * 4 + pos // BAR][1])
        pad.call(start, pitches)
    melody = [("B4", 8), ("D5", 8), ("A4", 12), ("F#4", 4),
              ("G4", 8), ("E4", 8), ("F#4", 8), ("A4", 8),
              ("B4", 8), ("D5", 8), ("E5", 12), ("D5", 4),
              ("C5", 8), ("E5", 8), ("D5", 12), (None, 4)]
    pos = s
    for name, length in melody:
        if name:
            lead.add(pos, length - 1, n(name))
        pos += length
    assert pos == 24 * BAR

    return pad, lead, bass, drums, 24 * BAR


def c_array(name, data, ctype="uint8_t", per_line=16):
    lines = [f"const {ctype} {name}[] = {{"]
    for i in range(0, len(data), per_line):
        lines.append("    " + ", ".join(str(v) for v in data[i:i + per_line]) + ",")
    lines.append("};")
    return "\n".join(lines)


def main():
    pad, lead, bass, drums, total = compose()
    freq = [round(2048 - 131072 / (440 * 2 ** ((k - 69) / 12)))
            for k in range(LOW_NOTE, HIGH_NOTE + 1)]
    period = round(60 / BPM / STEPS_PER_BEAT * TICK_HZ * 256)
    assert period < 65536

    print("/* Generated by tools/tune.py -- do not edit. */")
    print('#include "music_data.h"\n')
    print(c_array("music_freq", freq, "uint16_t", 10) + "\n")
    print(c_array("music_tempo", [0, period, 0xFFFF, 0], "uint16_t", 2) + "\n")
    print(c_array("music_pad", pad.stream(total, note_code)) + "\n")
    print(c_array("music_lead", lead.stream(total, note_code)) + "\n")
    print(c_array("music_bass", bass.stream(total, note_code)) + "\n")
    print(c_array("music_drums", drums.stream(total, lambda v: v)))
    print(f"\nconst uint16_t music_steps = {total};")
    print(f"const uint8_t music_ping = {note_code(PING)};")
    print(f"{total} steps, {total * 60 / BPM / STEPS_PER_BEAT:.1f} s loop", file=sys.stderr)


if __name__ == "__main__":
    main()
