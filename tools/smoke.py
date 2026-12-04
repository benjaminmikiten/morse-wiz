#!/usr/bin/env python3
"""Headless smoke test: boots the ROM in PyBoy and drives every screen.

    python tools/smoke.py build/morse-wiz.gbc [screenshot-dir]

Drives the game as a Game Boy Color, then checks that an original Game Boy
gets the "needs a Game Boy Color" message. It reads
text straight from the background tile map and "listens" by sampling the
sound panning register (NR51), which the keyer uses to gate the sidetone.
One emulator frame is ~16.7 ms, so a 60 ms dit is 3-4 frames.
"""
import os
import sys
import wave

import numpy as np
from pyboy import PyBoy

NR51 = 0xFF25
FRAME_MS = 1000.0 / 59.73
MORSE = {"K": "-.-", "M": "--", "U": "..-"}
SET = "KMU"  # the Koch set at level 3, in grid order


class Rom:
    def __init__(self, path, cgb, shots):
        self.name = "cgb" if cgb else "dmg"
        self.shots = shots
        self.pb = PyBoy(path, window="null", cgb=cgb, sound_emulated=True)  # NR51 reads 0 without it
        self.tm = self.pb.tilemap_background

    # --- screen ---------------------------------------------------------

    def row(self, y):
        # GBDK's console font: tile = 0x100 + (ASCII - 0x20)
        return "".join(chr((self.tm.tile_identifier(x, y) & 0xFF) + 0x20) for x in range(20))

    def screen(self):
        return "\n".join(self.row(y) for y in range(18))

    def shot(self, label):
        if self.shots:
            img = self.pb.screen.image.convert("RGB")
            img.resize((img.width * 3, img.height * 3), 0).save(
                os.path.join(self.shots, f"{self.name}-{label}.png"))

    def expect(self, y, text, wait=30):
        """Row y must contain text within `wait` frames (drawing is slow)."""
        got = self.row(y)
        while text not in got and wait > 0:
            self.tick()
            wait -= 1
            got = self.row(y)
        if text not in got:
            self.shot("FAIL")
            raise AssertionError(
                f"[{self.name}] row {y}: expected {text!r}, got {got!r}\n{self.screen()}")

    # --- input ----------------------------------------------------------

    def tick(self, frames=1):
        self.pb.tick(frames, True)

    def tap(self, button):
        self.pb.button_press(button)
        self.tick(4)
        self.pb.button_release(button)
        self.tick(4)

    def hold(self, button, frames):
        """Hold a button; return the tone state sampled once per frame."""
        self.pb.button_press(button)
        tones = self.listen(frames)
        self.pb.button_release(button)
        return tones

    # --- sound ----------------------------------------------------------

    def tone(self):
        return 1 if self.pb.memory[NR51] else 0

    def listen(self, frames):
        out = []
        for _ in range(frames):
            self.tick()
            out.append(self.tone())
        return out

    def record(self, frames, path=None):
        """Run for `frames`; return the audio's peak-to-peak level. With a
        path, also save it as a WAV file."""
        chunks = []
        for _ in range(frames):
            self.pb.tick(1, True, True)
            chunks.append(self.pb.sound.ndarray.copy())
        audio = np.concatenate(chunks).astype(np.int16)
        if path:
            audio16 = ((audio - int(audio.mean())) * 256).astype("<i2")
            with wave.open(path, "wb") as w:
                w.setnchannels(2)
                w.setsampwidth(2)
                w.setframerate(self.pb.sound.sample_rate)
                w.writeframes(audio16.tobytes())
        return int(audio.max() - audio.min())

    def hear_char(self, dit_ms, timeout=240):
        """Wait for a character to play; return it as dots and dashes."""
        marks, run, silent = [], 0, 0
        for _ in range(timeout):
            self.tick()
            if self.tone():
                run += 1
                silent = 0
            else:
                if run:
                    marks.append(run)
                    run = 0
                silent += 1
                if marks and silent * FRAME_MS > 4 * dit_ms:
                    break
        return "".join("-" if m * FRAME_MS > 2 * dit_ms else "." for m in marks)


def marks(tones):
    """Lengths (frames) of the key-down runs in a tone sample list."""
    out, run = [], 0
    for t in tones + [0]:
        if t:
            run += 1
        elif run:
            out.append(run)
            run = 0
    return out


def check(cond, msg):
    if not cond:
        raise AssertionError(msg)


def run_dmg(path, shots):
    """The ROM is colour-only; an original Game Boy gets a message."""
    r = Rom(path, False, shots)
    r.expect(1, "MORSE WIZ NEEDS A", wait=300)
    r.expect(3, "GAME BOY COLOR")
    r.shot("1-needs-gbc")
    r.pb.stop(save=False)
    print(f"[{r.name}] ok")


def run(path, shots):
    # start from a blank cartridge: PyBoy keeps battery RAM beside the ROM
    if os.path.exists(path + ".ram"):
        os.remove(path + ".ram")
    r = Rom(path, True, shots)
    tag = r.name

    # --- title screen and menu (PyBoy plays a ~1.5 s boot animation first)
    r.expect(11, "> KOCH TRAINER", wait=300)
    r.expect(6, "DE W3WIZ")
    r.expect(12, "COPY DRILL")
    r.expect(13, "SEND BACK")
    r.expect(14, "SEND PRACTICE")
    r.expect(15, "SETTINGS")
    r.expect(17, "OP: NONE")  # blank cartridge RAM: nothing is saved yet
    r.tick(20)
    r.shot("1-title")
    colours = len(r.pb.screen.image.convert("RGB").getcolors(maxcolors=4096))
    check(colours >= 12, f"[{tag}] title screen shows only {colours} colours")

    # the paper tape scrolls
    before = [r.tm.tile_identifier(x, 9) for x in range(20)]
    r.tick(40)
    after = [r.tm.tile_identifier(x, 9) for x in range(20)]
    check(before != after, f"[{tag}] title tape is not moving")

    # title music: all channels routed, and something audible comes out
    wav = os.path.join(shots, "title-music.wav") if shots else None
    level = r.record(900, wav)  # 15 s: the Morse intro and the first riffs
    check(r.pb.memory[NR51] == 0xFF, f"[{tag}] title music not routed to the speakers")
    check(level > 10, f"[{tag}] title music is silent (level {level})")

    # --- Koch: answer a full window correctly, expect a level up --------
    r.pb.button_press("a")
    r.tick(2)
    r.pb.button_release("a")
    leveled = False
    for i in range(20):
        heard = r.hear_char(60)
        target = next((c for c, p in MORSE.items() if p == heard), None)
        check(target in ("K", "M"), f"[{tag}] round {i}: heard {heard!r}, expected K or M")
        r.expect(0, "KOCH LVL 2  20 WPM")
        r.expect(7, "WHAT WAS THAT?")
        choices = r.row(9)
        check(target in choices, f"[{tag}] {target} not offered in {choices!r}")
        if i == 0:
            r.shot("2-koch-question")
        if f"[{target}]" not in choices:
            r.tap("right")
        r.expect(9, f"[{target}]")
        r.tap("a")
        r.expect(11, "CORRECT!")
        r.expect(12, f"{target}  {MORSE[target]}")
        if i == 0:
            r.shot("3-koch-correct")
        if i < 19:
            r.expect(5, f"WINDOW {i + 1}/{i + 1}")
            r.pb.button_press("a")
            r.tick(2)
            r.pb.button_release("a")
        else:
            r.expect(13, "LEVEL UP! NEW: U")
            r.expect(0, "KOCH LVL 3")
            r.expect(2, "KMU")
            r.shot("4-koch-level-up")
            leveled = True
    check(leveled, f"[{tag}] no level up")

    # a wrong answer is reported as wrong
    r.pb.button_press("a")  # short press: playback starts right away
    r.tick(2)
    r.pb.button_release("a")
    heard = r.hear_char(60)
    target = next((c for c, p in MORSE.items() if p == heard), None)
    check(target is not None, f"[{tag}] heard {heard!r} at level 3")
    if f"[{target}]" in r.row(9):
        r.tap("right")
    r.tap("a")
    r.expect(11, f"NO, IT WAS {target}")
    r.tap("start")
    r.expect(11, "> KOCH TRAINER")
    r.tick(20)  # the menu takes input once the title is fully drawn

    # --- copy drill: hear a group of three, pick it from the grid -------
    def hear_group():
        out = ""
        for _ in range(3):
            heard = r.hear_char(60)
            c = next((c for c, p in MORSE.items() if p == heard), None)
            check(c is not None, f"[{tag}] group so far {out!r}, then heard {heard!r}")
            out += c
        return out

    def start():  # short press: playback starts as soon as the screen is up
        r.pb.button_press("a")
        r.tick(2)
        r.pb.button_release("a")

    cursor = 0

    def pick(c):
        nonlocal cursor
        while cursor != SET.index(c):
            step = "right" if SET.index(c) > cursor else "left"
            r.tap(step)
            cursor += 1 if step == "right" else -1
        r.tap("a")

    r.tap("down")
    r.expect(12, "> COPY DRILL")
    start()
    group = hear_group()
    r.expect(0, "COPY  LVL 3  20 WPM")
    r.expect(2, "COPY WHAT YOU HEAR")
    r.expect(4, "_ _ _")
    r.expect(9, ">K M U")
    r.shot("4b-copy-question")
    pick(group[0])
    pick(group[1])
    r.expect(4, f"{group[0]} {group[1]} _")
    r.tap("b")                        # rub out, then enter it again
    r.expect(4, f"{group[0]} _ _")
    pick(group[1])
    pick(group[2])
    r.expect(2, "CORRECT!  A:NEXT")
    r.expect(7, "SCORE 3/3")
    r.shot("4c-copy-correct")
    start()
    group = hear_group()
    wrong = next(c for c in SET if c != group[0])
    pick(wrong)
    pick(group[1])
    pick(group[2])
    r.expect(2, "2 OF 3 RIGHT")
    r.expect(4, f"{wrong} {group[1]} {group[2]}")
    r.expect(5, " ".join(group))      # the answer, under what was entered
    r.expect(7, "SCORE 5/6")
    r.shot("4d-copy-wrong")
    r.tap("start")
    r.expect(12, "> COPY DRILL")
    r.tick(20)

    # --- send-back: hear a group, key it back on the paddles -------------
    def key(text):
        """Iambic keying, one element per press (60 ms dit = 3.6 frames)."""
        for c in text:
            for e in MORSE.get(c, c):
                r.pb.button_press("a" if e == "-" else "b")
                r.tick(10 if e == "-" else 3)
                r.pb.button_release("a" if e == "-" else "b")
                r.tick(4)
            r.tick(12)

    r.tap("down")
    r.expect(13, "> SEND BACK")
    start()
    group = hear_group()
    r.expect(0, "SEND BACK")
    r.expect(4, "NOW SEND IT", wait=120)
    r.expect(6, "_ _ _")
    r.shot("4e-sendback-question")
    key(group)
    r.expect(4, "CORRECT!", wait=60)
    r.expect(6, " ".join(group))
    r.expect(11, "SCORE 1/1")
    r.shot("4f-sendback-correct")

    # a wrong attempt plays the same group again; the third shows the answer
    group = hear_group()
    for attempt in (1, 2, 3):
        r.expect(4, "NOW SEND IT", wait=120)
        key("...")                    # E E E: not in the set, always wrong
        if attempt < 3:
            r.expect(4, "NOT QUITE. AGAIN:", wait=60)
            r.expect(6, "E E E")
            again = hear_group()
            check(again == group, f"[{tag}] retry played {again!r}, not {group!r}")
        else:
            r.expect(4, "IT WAS:", wait=60)
            r.expect(8, " ".join(group))
    r.expect(11, f"SCORE 1/4")
    r.shot("4g-sendback-answer")

    # sending too few characters ends the attempt after a pause
    hear_group()
    r.expect(4, "NOW SEND IT", wait=120)
    key(".")
    r.expect(4, "NOT QUITE. AGAIN:", wait=240)
    r.expect(6, "E _ _")
    r.tap("start")
    r.expect(13, "> SEND BACK")
    r.tick(20)

    # --- send practice: key SOS on the buttons --------------------------
    r.tap("down")
    r.expect(14, "> SEND PRACTICE")
    r.tap("a")
    r.expect(0, "SEND  IAMBIC B")
    r.expect(1, "B=DIT  A=DAH")
    check(r.tone() == 0, f"[{tag}] tone on with no key down")
    check(r.record(30) <= 2, f"[{tag}] music still audible in send practice")

    def send(button, hold_frames):
        tones = r.hold(button, hold_frames)
        tones += r.listen(13)  # > 2 dits (char gap), < 5 dits (word gap)
        return marks(tones)

    s1 = send("b", 16)  # 267 ms: three 60 ms dits with 60 ms gaps
    o = send("a", 36)   # 600 ms: three 180 ms dahs with 60 ms gaps
    s2 = send("b", 16)
    r.tick(30)          # word gap
    check(len(s1) == 3 and max(s1) <= 5, f"[{tag}] dits: {s1}")
    check(len(o) == 3 and min(o) >= 9 and max(o) <= 12, f"[{tag}] dahs: {o}")
    check(len(s2) == 3, f"[{tag}] dits: {s2}")
    r.expect(3, "SOS")
    r.expect(14, "~20 WPM")
    r.shot("5-send-sos")
    r.tap("select")
    check(r.row(3).strip() == "", f"[{tag}] SELECT did not clear: {r.row(3)!r}")
    r.tap("start")
    r.expect(14, "> SEND PRACTICE")
    r.tick(20)  # the menu takes input once the title is fully drawn

    # --- settings -------------------------------------------------------
    r.tap("down")
    r.tap("a")
    r.expect(0, "SETTINGS")
    r.expect(2, ">WPM       15")
    r.expect(4, "CHAR WPM  20")
    r.expect(6, "TONE      700 HZ")
    r.expect(8, "KEYER     IAMBIC B")
    r.expect(10, "PADDLE    NORMAL")
    r.expect(12, "INPUT     BUTTONS")
    r.expect(14, "KOCH LVL  3")
    r.expect(16, "GROUP LEN 3")
    for _ in range(6):  # WPM 15 -> 21 drags CHAR WPM up with it
        r.tap("right")
    r.expect(2, "WPM       21")
    r.expect(4, "CHAR WPM  21")
    for _ in range(3):
        r.tap("down")
    r.tap("right")      # keyer -> straight
    r.expect(8, ">KEYER     STRAIGHT")
    r.shot("6-settings")
    r.tap("start")
    r.expect(15, "> SETTINGS")
    r.tick(20)  # the menu takes input once the title is fully drawn

    # --- straight key: tone follows the button --------------------------
    r.tap("up")
    r.tap("a")
    r.expect(0, "SEND  STRAIGHT")
    r.expect(1, "A OR B = KEY")
    tones = r.hold("a", 12) + r.listen(30)   # one 200 ms mark
    m = marks(tones)
    check(len(m) == 1 and 10 <= m[0] <= 13, f"[{tag}] straight key marks: {m}")
    check(r.row(3)[0] in "ET", f"[{tag}] straight key decoded {r.row(3)!r}")
    r.tap("start")
    r.expect(14, "> SEND PRACTICE")
    r.tick(20)

    # --- operator: sign in as K1; what was done so far becomes K1's ------
    def name_entry(ups, downs):
        """Type two characters: `ups` presses of up, then `downs` of down."""
        r.expect(0, "NEW OPERATOR")
        r.tick(15)
        for _ in range(ups):
            r.tap("up")
        r.tap("a")
        for _ in range(downs):
            r.tap("down")
        r.tap("start")

    r.tap("down")
    r.tap("down")
    r.expect(17, "> OP: NONE")
    r.tap("a")
    r.expect(0, "OPERATOR")
    r.tick(15)  # input is read once the screen is fully drawn
    for y in (4, 6, 8):
        r.expect(y, "(EMPTY)")
    r.shot("7-operators-empty")
    r.tap("a")
    r.expect(0, "NEW OPERATOR")
    r.tick(15)
    r.tap("start")                    # an empty name is refused
    r.expect(9, "ENTER A NAME FIRST")
    name_entry(11, 11)                # K is 11 up from blank, 1 is 11 down
    r.expect(17, "OP: K1", wait=120)
    r.tick(20)
    r.shot("8-title-signed-in")

    # --- power off and on: K1, their level and settings are still there --
    r.pb.stop(save=True)
    r = Rom(path, True, shots)
    r.expect(17, "OP: K1", wait=300)
    r.tick(20)
    for _ in range(4):
        r.tap("down")
    r.tap("a")
    r.expect(0, "SETTINGS")
    r.expect(2, "WPM       21")
    r.expect(8, "KEYER     STRAIGHT")
    r.expect(14, "KOCH LVL  3")
    r.tap("start")
    r.expect(15, "> SETTINGS")
    r.tick(20)

    # --- a second operator starts from the defaults, not K1's level ------
    r.tap("down")
    r.tap("a")
    r.expect(4, ">1 K1")
    r.expect(4, "LVL 3")
    r.tick(15)
    r.tap("down")
    r.tap("a")
    name_entry(1, 37)                 # "AB": the list has 39 characters, B is 37 back
    r.expect(17, "OP: AB", wait=120)
    r.tick(20)
    r.tap("a")
    r.expect(0, "OPERATOR")
    r.tick(15)  # input is read once the screen is fully drawn
    r.expect(4, "1 K1")
    r.expect(6, ">2 AB")
    r.expect(6, "LVL 2")
    r.shot("9-operators")

    # --- erase needs SELECT twice; the erased operator is signed out -----
    r.tap("select")
    r.expect(11, "SELECT AGAIN: ERASE")
    r.expect(6, ">2 AB")
    r.tap("select")
    r.expect(6, ">2 (EMPTY)")
    r.tap("start")
    r.expect(17, "OP: NONE", wait=120)
    r.tick(20)

    # --- switch back to K1 ----------------------------------------------
    r.tap("a")
    r.expect(4, ">1 K1")
    r.tick(15)
    r.tap("a")
    r.expect(17, "OP: K1", wait=120)

    r.pb.stop(save=False)
    print(f"[{tag}] ok")


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    shots = sys.argv[2] if len(sys.argv) > 2 else None
    if shots:
        os.makedirs(shots, exist_ok=True)
    run(sys.argv[1], shots)
    run_dmg(sys.argv[1], shots)
    if os.path.exists(sys.argv[1] + ".ram"):
        os.remove(sys.argv[1] + ".ram")
    print("smoke test passed")


if __name__ == "__main__":
    main()
