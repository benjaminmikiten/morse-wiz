#!/usr/bin/env python3
"""Make the README images from the ROM, in the headless emulator.

    python tools/screenshots.py build/morse-wiz.gbc docs/img

Writes title.gif (animated) and koch.png, copy.png, sendback.png, send.png,
settings.png, operator.png.
Run it in the build container: `make docker-screenshots`.
"""
import os
import sys

from pyboy import PyBoy

SCALE = 3


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    rom, out = sys.argv[1], sys.argv[2]
    os.makedirs(out, exist_ok=True)
    if os.path.exists(rom + ".ram"):  # start from a blank cartridge
        os.remove(rom + ".ram")
    pb = PyBoy(rom, window="null", cgb=True, sound_emulated=True)
    tm = pb.tilemap_background

    def row(y):
        return "".join(chr((tm.tile_identifier(x, y) & 0xFF) + 0x20) for x in range(20))

    def frame():
        img = pb.screen.image.convert("RGB")
        return img.resize((img.width * SCALE, img.height * SCALE), 0)

    def tap(button, hold=4, wait=8):
        pb.button_press(button)
        pb.tick(hold, True)
        pb.button_release(button)
        pb.tick(wait, True)

    def wait_for(y, text, limit=400):
        while text not in row(y) and limit:
            pb.tick(1, True)
            limit -= 1
        if not limit:
            sys.exit(f"never saw {text!r} on row {y}")

    # sign in as W3WIZ so the title shows an operator
    charset = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789/-"
    wait_for(11, "> KOCH TRAINER")
    pb.tick(30, True)
    tap("up")                       # wraps round to the operator item
    tap("a", wait=30)
    tap("a", wait=30)               # slot 1 is empty: new operator
    for n, c in enumerate("W3WIZ"):
        steps = charset.index(c)
        button, count = ("up", steps) if steps <= len(charset) // 2 else ("down", len(charset) - steps)
        for _ in range(count):
            tap(button, hold=3, wait=3)
        if n < 4:
            tap("a")
    tap("start", wait=40)
    wait_for(17, "OP: W3WIZ")
    tap("a", wait=30)               # back into the operator list for a picture
    frame().save(os.path.join(out, "operator.png"))
    tap("start", wait=40)
    tap("down")                     # cursor back to the Koch trainer

    # raise the Koch level so the screens show a decent set of characters
    for _ in range(4):
        tap("down")
    tap("a", wait=30)
    for _ in range(6):
        tap("down")
    for _ in range(10):
        tap("right")
    tap("start", wait=40)
    for _ in range(4):
        tap("up")

    # title: 6 seconds at 20 frames per second, starting as the band comes in
    wait_for(11, "> KOCH TRAINER")
    pb.tick(60 * 12, True)
    frames = []
    for _ in range(120):
        pb.tick(3, True)
        frames.append(frame().quantize(colors=64))
    frames[0].save(os.path.join(out, "title.gif"), save_all=True,
                   append_images=frames[1:], duration=50, loop=0, optimize=True)

    # Koch: answer until one is right (the first choice is a guess)
    tap("a", hold=2, wait=120)
    for _ in range(20):
        wait_for(7, "WHAT WAS THAT?")
        pb.tick(90, True)
        tap("a")
        wait_for(7, "A:NEXT")
        if "CORRECT" in row(11):
            break
        tap("a")
    frame().save(os.path.join(out, "koch.png"))
    tap("start", wait=40)

    dit, dah, gap = 3, 11, 4          # 60 ms dit at 20 WPM, in frames

    # copy drill: two of the three characters entered
    tap("down")
    tap("a", hold=2, wait=30)
    wait_for(2, "COPY WHAT YOU HEAR")
    pb.tick(240, True)
    tap("a")
    for _ in range(4):
        tap("right")
    tap("a")
    tap("down")
    frame().save(os.path.join(out, "copy.png"))
    tap("start", wait=40)

    # send-back: the first character keyed back
    tap("down")
    tap("a", hold=2, wait=30)
    wait_for(4, "NOW SEND IT", limit=900)
    for e in "-.-":
        pb.button_press("a" if e == "-" else "b")
        pb.tick(dah - 1 if e == "-" else dit, True)
        pb.button_release("a" if e == "-" else "b")
        pb.tick(gap, True)
    pb.tick(14, True)
    frame().save(os.path.join(out, "sendback.png"))
    tap("start", wait=40)

    # send practice: key "CQ" on the buttons, catch the last dah with the lamp lit
    tap("down")
    tap("a", wait=30)
    for letter in ("-.-.", "--.-"):
        for n, e in enumerate(letter):
            last = letter == "--.-" and n == 3
            pb.button_press("a" if e == "-" else "b")
            pb.tick(6 if last else (dah if e == "-" else dit), True)
            if last:
                frame().save(os.path.join(out, "send.png"))
                pb.tick(6, True)
            pb.button_release("a" if e == "-" else "b")
            pb.tick(gap, True)
        pb.tick(10, True)
    pb.tick(30, True)
    tap("start", wait=40)

    # settings
    tap("down")
    tap("a", wait=30)
    tap("down")
    tap("down")
    frame().save(os.path.join(out, "settings.png"))
    pb.stop(save=False)
    if os.path.exists(rom + ".ram"):
        os.remove(rom + ".ram")
    print("wrote", ", ".join(sorted(os.listdir(out))))


if __name__ == "__main__":
    main()
