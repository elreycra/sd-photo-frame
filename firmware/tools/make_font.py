#!/usr/bin/env python3
"""Draws the letters for the frame's screens into components/frame/src/pf_font_data.c.

Only needed to change sizes or letters. Needs Pillow (pip install pillow).

    python3 tools/make_font.py            from the firmware folder
"""
import pathlib

from PIL import Image, ImageDraw, ImageFont

TOP = pathlib.Path(__file__).resolve().parent.parent
FONT = TOP / "third_party/atkinson-hyperlegible-next/AtkinsonHyperlegibleNext.ttf"
OUT = TOP / "components/frame/src/pf_font_data.c"

WEST = [c for a, b in ((0x20, 0x7E), (0xA1, 0xFF)) for c in range(a, b + 1) if c != 0xAD]
LATIN = WEST + list(range(0x100, 0x180))
SIGNS = [0x2013, 0x2014, 0x2018, 0x2019, 0x201A, 0x201C, 0x201D, 0x201E, 0x2022, 0x2026, 0x20AC]
# name, pixels, weight, letters
FONTS = [
    ("small", 30, 400, LATIN + SIGNS),
    ("body", 42, 400, LATIN + SIGNS),
    ("bold", 42, 700, LATIN + SIGNS),
    ("title", 72, 700, WEST + SIGNS),
    ("digits", 150, 700, [0x20] + list(range(0x30, 0x3A))),
]


def pack(levels):
    """Two pixels in a byte. Runs of empty pixels, which is most of them, are
    written as 0x00 and a count of bytes."""
    raw = [a << 4 | b for a, b in zip(levels[::2], levels[1::2] + [0] * (len(levels) % 2))]
    out, i = [], 0
    while i < len(raw):
        if raw[i]:
            out.append(raw[i])
            i += 1
            continue
        n = 1
        while i + n < len(raw) and raw[i + n] == 0 and n < 255:
            n += 1
        out += [0, n]
        i += n
    return out


def main():
    data, glyphs, fonts = [], [], []
    for name, size, weight, letters in FONTS:
        font = ImageFont.truetype(str(FONT), size)
        font.set_variation_by_axes([weight])
        ascent, descent = font.getmetrics()
        first = len(glyphs)
        for code in sorted(letters):
            char = chr(code)
            left, top, right, bottom = font.getbbox(char, anchor="ls")
            w, h = max(0, right - left), max(0, bottom - top)
            offset = len(data)
            if w and h:
                image = Image.new("L", (w, h), 0)
                ImageDraw.Draw(image).text((-left, -top), char, font=font, fill=255, anchor="ls")
                data += pack([(v + 8) // 17 for v in image.tobytes()])
            glyphs.append((code, round(font.getlength(char)), left, top, w, h, offset))
        fonts.append((name, ascent, ascent + descent, first, len(glyphs) - first))
    lines = []
    for i in range(0, len(data), 40):
        lines.append(",".join(map(str, data[i:i + 40])) + ",")
    rows = ["{%d,%d,%d,%d,%d,%d,%d}," % g for g in glyphs]
    OUT.write_text(
        "/* Made by tools/make_font.py. Do not edit.\n"
        " * The letters are Atkinson Hyperlegible Next, SIL Open Font License 1.1, see\n"
        " * third_party/atkinson-hyperlegible-next/OFL.txt. */\n"
        '#include "pf_font.h"\n\n'
        f"static const uint8_t bits[{len(data)}] = {{\n" + "\n".join(lines) + "\n};\n\n"
        f"static const pf_glyph glyphs[{len(glyphs)}] = {{\n" + "\n".join(rows) + "\n};\n\n"
        + "\n".join(f"const pf_font pf_font_{n} = {{ {a}, {h}, {c}, &glyphs[{f}], bits }};" for n, a, h, f, c in fonts) + "\n")
    print(f"{len(glyphs)} letters, {len(data)} bytes, file {OUT.stat().st_size} bytes")


main()
