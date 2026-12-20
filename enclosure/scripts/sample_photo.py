"""Draws the picture that the frame shows in our pictures, so that we use nobody's photo.
Needs Pillow. Run  python3 sample_photo.py folder  for landscape.png and portrait.png.
"""
import math
import pathlib
import random
import sys

from PIL import Image, ImageChops, ImageDraw, ImageFilter


def mix(a, b, t):
    return tuple(round(a[i] + (b[i] - a[i]) * t) for i in range(3))


def ridge(rnd, w, rough):
    """A mountain line between 0 and 1."""
    waves = [(rnd.uniform(0.6, 1.4) * 2 ** k, rnd.uniform(0, 6.28), rough ** k) for k in range(7)]
    v = [sum(a * math.sin(f * 6.28 * x / w + p) for f, p, a in waves) for x in range(w)]
    lo, hi = min(v), max(v)
    return [(q - lo) / (hi - lo) for q in v]


def draw(w, h, seed):
    rnd = random.Random(seed)
    w, h = w * 2, h * 2
    im = Image.new("RGB", (w, h))
    d = ImageDraw.Draw(im)
    water = int(h * 0.66)
    sky = [(0, (54, 78, 128)), (0.35, (142, 128, 168)), (0.62, (244, 166, 130)), (0.85, (255, 208, 142)), (1, (255, 226, 170))]
    for y in range(water):
        t = y / water
        for (a, ca), (b, cb) in zip(sky, sky[1:]):
            if a <= t <= b:
                d.line([(0, y), (w, y)], fill=mix(ca, cb, (t - a) / (b - a)))
    sx, sy, r = int(w * 0.64), int(water * 0.74), int(min(w, h) * 0.055)
    glow = Image.new("RGB", (w, h))
    ImageDraw.Draw(glow).ellipse([sx - 4 * r, sy - 4 * r, sx + 4 * r, sy + 4 * r], fill=(120, 84, 40))
    im = ImageChops.screen(im, glow.filter(ImageFilter.GaussianBlur(2 * r)))
    d = ImageDraw.Draw(im)
    d.ellipse([sx - r, sy - r, sx + r, sy + r], fill=(255, 244, 214))
    for k in range(5):                                          # thin clouds
        y, x0, long = int(water * rnd.uniform(0.2, 0.6)), rnd.randint(0, w), rnd.randint(w // 6, w // 3)
        cloud = Image.new("L", (w, h))
        ImageDraw.Draw(cloud).ellipse([x0 - long, y - h // 160, x0 + long, y + h // 160], fill=110)
        im.paste((255, 214, 190), (0, 0), cloud.filter(ImageFilter.GaussianBlur(h // 180)))
    d = ImageDraw.Draw(im)
    for base, high, colour, rough in ((0.80, 0.30, (150, 128, 160), 0.52), (0.90, 0.26, (104, 98, 140), 0.50), (0.985, 0.17, (62, 70, 108), 0.46)):
        line = ridge(rnd, w, rough)
        d.polygon([(0, water)] + [(x, water * base - line[x] * water * high) for x in range(w)] + [(w, water)], fill=colour)
    mirror = im.crop((0, 2 * water - h, w, water)).transpose(Image.FLIP_TOP_BOTTOM).filter(ImageFilter.GaussianBlur(3))
    im.paste(Image.blend(mirror, Image.new("RGB", mirror.size, (46, 66, 104)), 0.28), (0, water))
    d = ImageDraw.Draw(im)
    for k in range(260):                                        # light on the water
        y = water + int((h - water) * rnd.random() ** 1.5)
        wide = (6 + (y - water) * 0.16) * rnd.uniform(0.5, 2.2)
        x = sx + rnd.gauss(0, r * 0.7 + (y - water) * 0.18)
        d.line([(x - wide, y), (x + wide, y)], fill=mix((255, 214, 150), (190, 140, 140), rnd.random()), width=2)
    dark = (24, 34, 48)

    def pine(x, y, size):
        d.rectangle([x - size * 0.03, y - size * 0.2, x + size * 0.03, y + size * 0.1], fill=dark)
        for i in range(7):
            t = i / 7
            half, top = size * (0.24 - 0.19 * t), y - size * (0.12 + 0.86 * t)
            d.polygon([(x - half, top), (x + half, top), (x, top - size * 0.26)], fill=dark)
    shore = ridge(rnd, w, 0.5)
    ground = lambda x: h * 0.985 - shore[min(w - 1, max(0, int(x)))] * h * 0.05 - h * 0.06 * max(0.0, 1 - x / (w * 0.5))      # noqa: E731
    d.polygon([(0, h)] + [(x, ground(x)) for x in range(w)] + [(w, h)], fill=dark)
    for x, size in ((0.03, 0.44), (0.10, 0.58), (0.175, 0.40), (0.235, 0.30), (0.95, 0.34), (1.0, 0.46)):
        pine(w * x, ground(w * x) + 6, min(h, w * 1.05) * size)
    # Two people on a bench, looking at the lake.
    u, x, y = min(w, h) * 0.0042, w * 0.47, ground(w * 0.47)
    d.rectangle([x - 22 * u, y - 10 * u, x + 22 * u, y - 8 * u], fill=dark)
    for q in (-18, 16):
        d.rectangle([x + q * u, y - 9 * u, x + (q + 2) * u, y + 3 * u], fill=dark)
    for q, tall in ((-7, 1.0), (6, 0.9)):
        d.rounded_rectangle([x + (q - 6) * u, y - (9 + 17 * tall) * u, x + (q + 6) * u, y - 7 * u], radius=5 * u, fill=dark)
        d.ellipse([x + (q - 3.6) * u, y - (18 + 17 * tall) * u, x + (q + 3.6) * u, y - (10.4 + 17 * tall) * u], fill=dark)
    for q, t, s in ((0.30, 0.30, 1.0), (0.335, 0.26, 0.8), (0.37, 0.31, 0.7)):     # birds
        x, y, s = w * q, water * t, s * min(w, h) * 0.014
        d.line([(x - s, y - s * 0.5), (x - s * 0.4, y - s * 0.7), (x, y), (x + s * 0.4, y - s * 0.7), (x + s, y - s * 0.5)], fill=dark, width=4, joint="curve")
    return im.resize((w // 2, h // 2), Image.LANCZOS)


if __name__ == "__main__":
    out = pathlib.Path(sys.argv[1])
    out.mkdir(parents=True, exist_ok=True)
    draw(1280, 800, 11).save(out / "landscape.png")
    draw(800, 1280, 11).save(out / "portrait.png")
