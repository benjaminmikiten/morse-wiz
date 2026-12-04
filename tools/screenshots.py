#!/usr/bin/env python3
"""Make the README images from the ROM, in the headless emulator.

    python tools/screenshots.py build/morse-wiz.gbc docs/img

Writes title.gif (animated) and koch.png, send.png, settings.png.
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

    # title: 6 seconds at 20 frames per second, starting as the band comes in
    wait_for(12, "> KOCH TRAINER")
    pb.tick(60 * 12, True)
    frames = []
    for _ in range(120):
        pb.tick(3, True)
        frames.append(frame().quantize(colors=64))
    frames[0].save(os.path.join(out, "title.gif"), save_all=True,
                   append_images=frames[1:], duration=50, loop=0, optimize=True)

    # Koch: answer the first question
    tap("a", hold=2, wait=120)
    wait_for(7, "WHAT WAS THAT?")
    tap("a")
    wait_for(7, "A:NEXT")
    frame().save(os.path.join(out, "koch.png"))
    tap("start", wait=40)

    # send practice: key "CQ" on the buttons, catch the last dah with the lamp lit
    tap("down")
    tap("a", wait=30)

    def element(button, frames_held):
        pb.button_press(button)
        pb.tick(frames_held, True)
        pb.button_release(button)

    dit, dah, gap = 3, 11, 4          # 60 ms dit at 20 WPM, in frames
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
    print("wrote", ", ".join(sorted(os.listdir(out))))


if __name__ == "__main__":
    main()
