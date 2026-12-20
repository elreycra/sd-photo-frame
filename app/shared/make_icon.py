#!/usr/bin/env python3
"""Draws the app icon: the frame from frame-look.json on the wall, with a small landscape in it.

    python3 make_icon.py        writes icon.svg. Nothing has to be installed

To get the 1024 pixel picture from it on a Mac:
    qlmanage -t -s 1024 -o <folder> icon.svg

Both apps use this drawing, so they look the same on every phone. It is our own work, under
the licence of the project.
"""
import json
import pathlib
import sys

SIDE = 1024
FRAME = 800             # width of the frame. An Android adaptive icon needs it smaller, see app-design.md

here = pathlib.Path(__file__).parent
look = json.loads((here / "frame-look.json").read_text())
scale = FRAME / look["layers"][0]["size"][0]


def rect(size, corner, fill, more=""):
    w, h = (v * scale for v in size)
    return (f'<rect x="{(SIDE - w) / 2:.1f}" y="{(SIDE - h) / 2:.1f}" width="{w:.1f}" height="{h:.1f}" '
            f'rx="{corner * scale:.1f}" fill="{fill}"{more}/>')


w, h = (v * scale for v in look["window"]["size"])
x, y = (SIDE - w) / 2, (SIDE - h) / 2
at = lambda u, v: f"{x + u * w:.1f},{y + v * h:.1f}"


def hill(colour, start, *curves):
    """A line of hills from the left to the right edge, filled down to the bottom."""
    line = " ".join("C" + " ".join(at(*p) for p in c) for c in curves)
    return f'<path fill="{colour}" d="M{at(0, start)} {line} L{at(1, 1)} L{at(0, 1)} Z"/>'


# The rail is wide and dark, so a soft shadow under it is enough to lift it off the wall.
parts = [
    f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {SIDE} {SIDE}" width="{SIDE}" height="{SIDE}">',
    "<title>SD Photo Frame</title>",
    '<defs><linearGradient id="sky" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#6FA3D8"/>'
    '<stop offset="1" stop-color="#F4DDB8"/></linearGradient></defs>',
    f'<rect width="{SIDE}" height="{SIDE}" fill="#E9E4DB"/>',
    *(f'<g transform="translate(0 {6 * k})" opacity="0.06">' + rect([v + 2.0 * k for v in look["layers"][0]["size"]], 3, "#2B1A10") + "</g>"
      for k in (4, 3, 2, 1)),
    *(rect(layer["size"], layer["corner"], layer["light"]) for layer in look["layers"]),
    rect(look["window"]["size"], look["window"]["corner"], "url(#sky)"),
    f'<circle cx="{x + 0.69 * w:.1f}" cy="{y + 0.33 * h:.1f}" r="{0.1 * h:.1f}" fill="#FFF1C4"/>',
    hill("#7D97B4", 0.56, ((0.12, 0.40), (0.22, 0.42), (0.36, 0.58)), ((0.50, 0.72), (0.64, 0.60), (0.78, 0.52)), ((0.88, 0.47), (0.95, 0.50), (1, 0.54))),
    hill("#3F7873", 0.68, ((0.14, 0.60), (0.26, 0.74), (0.40, 0.76)), ((0.56, 0.78), (0.70, 0.62), (0.84, 0.66)), ((0.92, 0.68), (0.97, 0.72), (1, 0.74))),
    hill("#1F4A47", 0.84, ((0.18, 0.78), (0.34, 0.88), (0.52, 0.86)), ((0.70, 0.84), (0.86, 0.82), (1, 0.90))),
    "</svg>",
]
text = "\n".join(parts) + "\n"
path = here / "icon.svg"
if "--check" in sys.argv:
    if path.read_text() != text:
        sys.exit("icon.svg does not fit frame-look.json any more. Run make_icon.py")
    print("icon.svg is up to date")
else:
    path.write_text(text)
    print("icon.svg written")
