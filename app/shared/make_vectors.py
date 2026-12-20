#!/usr/bin/env python3
"""Works out the examples in vectors.json from the rules in editor-rules.md.

It is a third, separate version of the maths. Both apps are tested against it, so a
mistake in one of them shows up. Run it again after changing a rule:

    python3 make_vectors.py          writes vectors.json
    python3 make_vectors.py --check  fails if vectors.json is out of date
"""
import json
import math
import pathlib
import sys

SCREEN = (1280, 800)
LIMIT = 2560
LOOK = {
    "outside": [284.0, 233.0],
    "mat": [241.3, 190.3],
    "window": [214.58, 133.36],
    "picture": [216.58, 135.36],
}


def rnd(x):
    return math.floor(x + 0.5)


def screen_for(way):
    return SCREEN if way == "landscape" else (SCREEN[1], SCREEN[0])


def turned(photo, turns):
    return photo if turns % 2 == 0 else (photo[1], photo[0])


def fit_box(photo, r):
    """The box that is really used, in pixels of the turned photo."""
    tw, th = turned(photo, r["turns"])
    cx, cy, w, h = r["box"]
    cx, cy, w, h = cx * tw, cy * th, w * tw, h * th
    c, s = abs(math.cos(math.radians(r["tilt"]))), abs(math.sin(math.radians(r["tilt"])))
    ex, ey = (w * c + h * s) / 2, (w * s + h * c) / 2
    f = min(1.0, tw / (2 * ex), th / (2 * ey))
    w, h, ex, ey = w * f, h * f, ex * f, ey * f
    cx = min(max(cx, ex), tw - ex)
    cy = min(max(cy, ey), th - ey)
    return cx, cy, w, h


def to_photo(photo, r, u, v):
    """Which point of the upright photo ends up at fraction (u, v) of the picture."""
    cx, cy, w, h = fit_box(photo, r)
    a = math.radians(-r["tilt"])
    dx, dy = (u - 0.5) * w, (v - 0.5) * h
    x = cx + dx * math.cos(a) - dy * math.sin(a)
    y = cy + dx * math.sin(a) + dy * math.cos(a)
    pw, ph = photo
    return {0: (x, y), 1: (y, ph - x), 2: (pw - x, ph - y), 3: (pw - y, x)}[r["turns"]]


def picture_size(photo, r, limit):
    _, _, w, h = fit_box(photo, r)
    if r["shape"] == "fill":
        sw, sh = screen_for(r["way"])
        g = math.gcd(sw, sh)
        a, b = sw // g, sh // g
        k = math.floor(min(w / a, h / b) + 1e-6)
        if limit:
            k = min(k, limit // max(a, b))
        k = max(2, k - k % 2)
        return a * k, b * k
    s = min(1.0, limit / max(w, h)) if limit else 1.0
    return max(1, rnd(w * s)), max(1, rnd(h * s))


def place(size, screen):
    (w, h), (sw, sh) = size, screen
    if w * sh == h * sw:
        return [0, 0, sw, sh]
    s = min(sw / w, sh / h)
    dw, dh = rnd(w * s), rnd(h * s)
    return [(sw - dw) // 2, (sh - dh) // 2, dw, dh]


def fill_box(photo, turns, way):
    tw, th = turned(photo, turns)
    sw, sh = screen_for(way)
    k = min(tw / sw, th / sh)
    w, h = sw * k / tw, sh * k / th
    return [0.5, h / 2 + (1 - h) / 3, w, h]


def suggest(photo, way):
    box = fill_box(photo, 0, way)
    if box[2] * box[3] >= 0.7:
        return {"shape": "fill", "box": box}
    return {"shape": "whole", "box": [0.5, 0.5, 1.0, 1.0]}


def colour_matrix(b, c, s):
    b, c, s = b / 100, c / 100, s / 100
    sat = 1 + s if s < 0 else 1 + 0.8 * s
    con = 1 + 0.5 * c if c < 0 else 1 + 0.6 * c
    grey = (0.2126, 0.7152, 0.0722)
    rows = []
    for i in range(3):
        row = [con * ((1 - sat) * grey[j] + (sat if i == j else 0)) for j in range(3)]
        rows.append(row + [0.5 * (1 - con) + 0.25 * b])
    return rows


def apply_colour(m, rgb):
    out = []
    for row in m:
        x = sum(row[j] * rgb[j] / 255 for j in range(3)) + row[3]
        out.append(rnd(min(max(x, 0.0), 1.0) * 255))
    return out


def recipe(shape, way, box, turns=0, tilt=0.0):
    return {"turns": turns, "tilt": tilt, "shape": shape, "way": way, "box": box}


def main():
    wide, tall, square, big = (4032, 3024), (3024, 4032), (2000, 2000), (8064, 6048)
    whole = [0.5, 0.5, 1.0, 1.0]
    cases = [
        ("4:3 photo fills a landscape frame", wide, recipe("fill", "landscape", fill_box(wide, 0, "landscape"))),
        ("4:3 photo fills a portrait frame", wide, recipe("fill", "portrait", fill_box(wide, 0, "portrait"))),
        ("portrait photo shown whole", tall, recipe("whole", "landscape", whole)),
        ("portrait photo fills a portrait frame", tall, recipe("fill", "portrait", fill_box(tall, 0, "portrait"))),
        ("turned once, then fills", tall, recipe("fill", "landscape", fill_box(tall, 1, "landscape"), turns=1)),
        ("turned twice, whole", wide, recipe("whole", "landscape", whole, turns=2)),
        ("turned three times, whole", wide, recipe("whole", "portrait", whole, turns=3)),
        ("tilted right, fills", wide, recipe("fill", "landscape", fill_box(wide, 0, "landscape"), tilt=7.5)),
        ("tilted left, whole", tall, recipe("whole", "portrait", whole, tilt=-12.0)),
        ("turned and tilted, free", wide, recipe("free", "landscape", [0.3, 0.8, 0.5, 0.6], turns=1, tilt=15.0)),
        ("free crop in a corner", wide, recipe("free", "landscape", [0.1, 0.1, 0.4, 0.3])),
        ("free crop pushed back inside", square, recipe("free", "portrait", [1.2, -0.5, 0.5, 0.25], tilt=3.0)),
        ("small fill crop is not enlarged", wide, recipe("fill", "landscape", [0.5, 0.5, 1003 / 4032, 1003 * 0.625 / 3024])),
        ("tiny photo", (100, 75), recipe("fill", "landscape", fill_box((100, 75), 0, "landscape"))),
        ("48 megapixels", big, recipe("fill", "landscape", fill_box(big, 0, "landscape"), tilt=-1.5)),
        ("exact shape, whole", (1600, 1000), recipe("whole", "landscape", whole)),
        ("very wide", (10000, 1000), recipe("whole", "portrait", whole)),
    ]
    geometry = []
    for name, photo, r in cases:
        size = picture_size(photo, r, LIMIT)
        points = [[0, 0], [1, 0], [1, 1], [0, 1], [0.5, 0.5], [0.25, 0.9]]
        geometry.append({
            "name": name, "photo": list(photo), "recipe": r,
            "box": list(fit_box(photo, r)),
            "points": [{"picture": p, "photo": list(to_photo(photo, r, *p))} for p in points],
            "size": list(size), "fullSize": list(picture_size(photo, r, None)),
            "placed": place(size, screen_for(r["way"])),
        })
    photos = [wide, tall, square, (6000, 4000), (4000, 2250), (1920, 1080), (1200, 1600), (3000, 1000)]
    suggestions = [{"photo": list(p), "way": w, **suggest(p, w)} for p in photos for w in ("landscape", "portrait")]
    colours = []
    for b, c, s in [(0, 0, 0), (40, 0, 0), (-60, 0, 0), (0, 50, 0), (0, -100, 0), (0, 0, 100), (0, 0, -100), (20, -30, 45), (-100, 100, 100)]:
        m = colour_matrix(b, c, s)
        rgbs = [[0, 0, 0], [255, 255, 255], [128, 128, 128], [200, 60, 30], [20, 90, 220], [250, 220, 40]]
        colours.append({"light": {"brightness": b, "contrast": c, "colour": s}, "matrix": m,
                        "samples": [{"in": x, "out": apply_colour(m, x)} for x in rgbs]})
    placing = [{"size": list(s), "screen": list(sc), "placed": place(s, sc)}
               for s in [(2560, 1600), (1600, 2560), (2560, 1920), (1920, 2560), (999, 777), (1, 1), (2560, 256), (8, 5)]
               for sc in [(1280, 800), (800, 1280)]]
    text = json.dumps({"about": "Made by make_vectors.py from editor-rules.md. Do not edit by hand.",
                       "screen": list(SCREEN), "limit": LIMIT, "look": LOOK, "geometry": geometry,
                       "suggestions": suggestions, "colours": colours, "placing": placing}, indent=1) + "\n"
    path = pathlib.Path(__file__).with_name("vectors.json")
    if "--check" in sys.argv:
        if path.read_text() != text:
            sys.exit("vectors.json is out of date. Run make_vectors.py")
        print("vectors.json is up to date")
    else:
        path.write_text(text)
        print(f"{len(geometry)} crops, {len(suggestions)} suggestions, {len(colours)} colours")


if __name__ == "__main__":
    main()
