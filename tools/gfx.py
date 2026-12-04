#!/usr/bin/env python3
"""Generate the title-screen graphics as C data.

    python3 tools/gfx.py > src/gfx_data.c

Everything is drawn by this script (no image files): the big MORSE WIZ logo,
the scrolling paper-tape tiles, the star sprites and the palettes.
Standard library only.
"""

W, H = 160, 64          # logo canvas: 20 x 8 tiles, two lines of text
SCALE = 3               # each logo "block" is 3 x 3 pixels
SHADOW = 2              # drop shadow offset in pixels
PITCH = 7 * SCALE + 3   # letter spacing

# (text, x, y): MORSE top left, WIZ below it to the right
LINES = [("MORSE", 4, 0), ("WIZ", 160 - 4 - SHADOW - (3 * PITCH - 3), 32)]

LETTERS = {
    "M": ["X.....X", "XX...XX", "XXX.XXX", "XXXXXXX", "XX.X.XX",
          "XX...XX", "XX...XX", "XX...XX", "XX...XX", "XX...XX"],
    "O": [".XXXXX.", "XXXXXXX", "XX...XX", "XX...XX", "XX...XX",
          "XX...XX", "XX...XX", "XX...XX", "XXXXXXX", ".XXXXX."],
    "R": ["XXXXXX.", "XXXXXXX", "XX...XX", "XX...XX", "XXXXXXX",
          "XXXXXX.", "XX.XX..", "XX..XX.", "XX...XX", "XX...XX"],
    "S": [".XXXXXX", "XXXXXXX", "XX.....", "XX.....", "XXXXXX.",
          ".XXXXXX", ".....XX", ".....XX", "XXXXXXX", "XXXXXX."],
    "E": ["XXXXXXX", "XXXXXXX", "XX.....", "XX.....", "XXXXXX.",
          "XXXXXX.", "XX.....", "XX.....", "XXXXXXX", "XXXXXXX"],
    "W": ["XX...XX", "XX...XX", "XX...XX", "XX...XX", "XX...XX",
          "XX.X.XX", "XXXXXXX", "XXX.XXX", "XX...XX", "X.....X"],
    "I": ["XXXXXXX", "XXXXXXX", "..XXX..", "..XXX..", "..XXX..",
          "..XXX..", "..XXX..", "..XXX..", "XXXXXXX", "XXXXXXX"],
    "Z": ["XXXXXXX", "XXXXXXX", ".....XX", "....XX.", "...XX..",
          "..XX...", ".XX....", "XX.....", "XXXXXXX", "XXXXXXX"],
}


def rgb(r, g, b):
    return r | (g << 5) | (b << 10)


def blend(c, to, num, den):
    return tuple(a + (b - a) * num // den for a, b in zip(c, to))


# --- logo -------------------------------------------------------------------

def logo_pixels():
    body = [[False] * W for _ in range(H)]
    for text, left, y0 in LINES:
        for i, ch in enumerate(text):
            x0 = left + i * PITCH
            for r, row in enumerate(LETTERS[ch]):
                for c, cell in enumerate(row):
                    if cell == "X":
                        for y in range(y0 + r * SCALE, y0 + (r + 1) * SCALE):
                            for x in range(x0 + c * SCALE, x0 + (c + 1) * SCALE):
                                body[y][x] = True

    def is_body(x, y):
        return 0 <= x < W and 0 <= y < H and body[y][x]

    px = [[0] * W for _ in range(H)]
    for y in range(H):
        for x in range(W):
            if body[y][x]:
                # Each 8-pixel band has one body colour: colour 3 on even
                # tile rows, colour 2 on odd ones. The other colour of the
                # pair makes a one-pixel bevel.
                even = (y // 8) % 2 == 0
                lit = not is_body(x - 1, y) or not is_body(x, y - 1)
                dark = not is_body(x + 1, y) or not is_body(x, y + 1)
                if even:
                    px[y][x] = 2 if dark and not lit else 3
                else:
                    px[y][x] = 3 if lit and not dark else 2
            elif is_body(x - SHADOW, y - SHADOW):
                px[y][x] = 1
    return px


def tile_bytes(px, tx, ty):
    out = []
    for y in range(ty * 8, ty * 8 + 8):
        lo = hi = 0
        for x in range(tx * 8, tx * 8 + 8):
            lo = (lo << 1) | (px[y][x] & 1)
            hi = (hi << 1) | (px[y][x] >> 1)
        out += [lo, hi]
    return out


def art(rows):
    """8 strings of digits 0-3 -> one tile."""
    return tile_bytes([[int(c) for c in r.replace(".", "0")] for r in rows], 0, 0)


def logo():
    px = logo_pixels()
    tiles, index, tilemap = [], {}, []
    for ty in range(H // 8):
        for tx in range(W // 8):
            t = tuple(tile_bytes(px, tx, ty))
            if t not in index:
                index[t] = len(tiles)
                tiles.append(t)
            tilemap.append(index[t])
    return tiles, tilemap


# --- paper tape --------------------------------------------------------------

def tape_tiles():
    """Tile (offset * 4 + a * 2 + b) shows cell a scrolled left by `offset`
    pixels, with cell b coming in from the right. A cell is a blank or a
    punched mark."""
    tiles = []
    for offset in range(8):
        for a in (0, 1):
            for b in (0, 1):
                rows = []
                for y in range(8):
                    row = ""
                    for x in range(8):
                        mark = a if x + offset < 8 else b
                        if y in (0, 7):
                            row += "1"            # paper edge
                        elif mark and 2 <= y <= 5:
                            row += "3"            # ink
                        else:
                            row += "2"            # paper
                    rows.append(row)
                tiles.append(art(rows))
    return tiles


# --- small tiles -------------------------------------------------------------

STARS = [
    art(["........", "...1....", "...2....", ".12321..",
         "...2....", "...1....", "........", "........"]),
    art(["........", "........", "...1....", "..131...",
         "...1....", "........", "........", "........"]),
    art(["........", "........", "........", "...2....",
         "........", "........", "........", "........"]),
]

# Background tiles for the other screens: a block for the score bar.
UI_TILES = [
    art(["........", ".333333.", ".333333.", ".333333.",
         ".333333.", ".333333.", ".333333.", "........"]),
]


# --- palettes ----------------------------------------------------------------

WHITE = (31, 31, 31)
SKY = [(1, 1, 6), (2, 1, 7), (3, 1, 8), (4, 1, 9), (5, 1, 10), (7, 2, 11)]
GRADIENT = [(31, 31, 14), (31, 26, 4), (31, 19, 2), (31, 10, 6),    # MORSE
            (18, 31, 31), (8, 27, 31), (9, 19, 31), (17, 11, 30)]   # WIZ
LOGO_PALETTES = 4
SHADOW_RGB = (0, 0, 3)


def logo_palettes(level):
    """Palettes 1-4 with the logo colours blended `level`/8 toward white."""
    out = []
    for band in range(LOGO_PALETTES):
        top = blend(GRADIENT[band * 2], WHITE, level, 8)
        bottom = blend(GRADIENT[band * 2 + 1], WHITE, level, 8)
        out += [rgb(*SKY[band + 1]), rgb(*SHADOW_RGB), rgb(*bottom), rgb(*top)]
    return out


def title_palettes():
    low = SKY[5]
    pal = [rgb(*SKY[0]), 0, 0, rgb(14, 28, 31)]                # 0 top sky, callsign
    pal += logo_palettes(0)                                    # 1-4 logo
    pal += [rgb(*low), 0, 0, rgb(28, 28, 31)]                  # 5 menu text
    pal += [rgb(*low), rgb(19, 15, 9), rgb(30, 27, 20), rgb(6, 2, 4)]  # 6 tape
    pal += [rgb(*low), 0, 0, rgb(31, 28, 6)]                   # 7 selected
    return pal


def star_palettes():
    """4 phases x 2 sprite palettes; the two twinkle out of step."""
    levels = [(8, 8, 14), (16, 16, 24), (24, 26, 31), (31, 31, 31)]
    phases = []
    for phase in range(4):
        for which in range(2):
            b = [0, 1, 2, 1][(phase + which * 2) % 4]
            phases += [0, rgb(*levels[b]), rgb(*levels[min(b + 1, 3)]), rgb(*levels[min(b + 1, 3)])]
    return phases


def select_pulse():
    """Colour of the selected menu item over 8 animation steps."""
    a, b = (31, 28, 6), (31, 31, 26)
    return [rgb(*blend(a, b, [0, 1, 2, 3, 4, 3, 2, 1][i], 4)) for i in range(8)]


# --- output ------------------------------------------------------------------

def c_array(name, data, ctype="uint8_t", per_line=16, fmt="0x%02X"):
    lines = [f"const {ctype} {name}[] = {{"]
    for i in range(0, len(data), per_line):
        lines.append("    " + ", ".join(fmt % v for v in data[i:i + per_line]) + ",")
    lines.append("};")
    return "\n".join(lines) + "\n"


def main():
    tiles, tilemap = logo()
    print("/* Generated by tools/gfx.py -- do not edit. */")
    print('#include "gfx_data.h"\n')
    print(f"/* {len(tiles)} tiles; see GFX_LOGO_TILES in gfx_data.h */")
    assert len(tiles) <= 128
    print(c_array("gfx_logo_tiles", [b for t in tiles for b in t]))
    print(f"const uint8_t gfx_logo_tile_count = {len(tiles)};\n")
    print(c_array("gfx_logo_map", tilemap, per_line=20, fmt="%3d"))
    print(c_array("gfx_tape_tiles", [b for t in tape_tiles() for b in t]))
    print(c_array("gfx_star_tiles", [b for t in STARS for b in t]))
    print(c_array("gfx_ui_tiles", [b for t in UI_TILES for b in t]))
    print(c_array("gfx_title_pal", title_palettes(), "uint16_t", 4, "0x%04X"))
    flash = [c for level in range(4) for c in logo_palettes(level)]
    print(c_array("gfx_logo_flash", flash, "uint16_t", 4, "0x%04X"))
    print(c_array("gfx_star_pal", star_palettes(), "uint16_t", 4, "0x%04X"))
    print(c_array("gfx_select_pulse", select_pulse(), "uint16_t", 8, "0x%04X"))


if __name__ == "__main__":
    main()
