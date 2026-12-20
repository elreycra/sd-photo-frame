"""Puts the renders on sheets that are easy to compare. Needs Python with Pillow.

python3 sheets.py <folder with the renders>
"""
import pathlib
import sys

from PIL import Image, ImageDraw, ImageFont

HERE = pathlib.Path(__file__).resolve().parent
TITLES = {"classic": "Classic", "slim": "Slim", "corners": "Photo corners"}
W, H, PAD, TOP = 800, 600, 16, 84
ZOOM = 1.5              # the same everywhere, so all frames appear at the same scale
INK, PAPER = (40, 38, 36), (246, 245, 243)


def font(size):
    for name in ("/System/Library/Fonts/Helvetica.ttc", "DejaVuSans.ttf", "arial.ttf"):
        try:
            return ImageFont.truetype(name, size)
        except OSError:
            pass
    return ImageFont.load_default()


def tile(folder, name, zoom):
    im = Image.open(folder / f"{name}.png").convert("RGB")
    k = W / im.width * zoom
    im = im.resize((round(im.width * k), round(im.height * k)), Image.LANCZOS)
    x, y = (im.width - W) // 2, (im.height - H) // 2
    return im.crop((x, y, x + W, y + H))


def sheet(folder, out, title, rows, zoom=ZOOM):
    """rows: lists of (render, label)."""
    cols = len(rows[0])
    im = Image.new("RGB", (PAD + cols * (W + PAD), TOP + len(rows) * (H + PAD)), PAPER)
    d = ImageDraw.Draw(im)
    d.text((PAD + 4, 20), title, font=font(42), fill=INK)
    for r, row in enumerate(rows):
        for c, (name, text) in enumerate(row):
            x, y = PAD + c * (W + PAD), TOP + r * (H + PAD)
            im.paste(tile(folder, name, zoom), (x, y))
            box = d.textbbox((x + 20, y + 16), text, font=font(26))
            d.rounded_rectangle((box[0] - 10, box[1] - 8, box[2] + 10, box[3] + 8), 6, fill=PAPER)
            d.text((x + 20, y + 16), text, font=font(26), fill=INK)
    im.save(HERE / out, quality=86)


if __name__ == "__main__":
    src = pathlib.Path(sys.argv[1])
    for k, t in TITLES.items():
        sheet(src, f"{k}.jpg", t, [[(f"{k}-front", "Landscape"), (f"{k}-portrait", "Portrait")],
                                   [(f"{k}-back", "Landscape, from behind"), (f"{k}-back-portrait", "Portrait, from behind")]])
    sheet(src, "all-three.jpg", "Three looks, both ways up",
          [[(f"{k}-front", t) for k, t in TITLES.items()], [(f"{k}-portrait", t) for k, t in TITLES.items()]])
    sheet(src, "stands.jpg", "Two ways to turn the stand",
          [[("corners-back", "A. Turning leg: landscape"), ("corners-between", "Turn it a quarter"), ("corners-back-portrait", "Click: portrait")],
           [("pull-out-back", "B. Pull-out leg: landscape"), ("pull-out-between", "Pull out, turn, plug in"), ("pull-out-back-portrait", "Portrait")]])
    sheet(src, "card-and-cable.jpg", "Card and cable, both ways up",
          [[("corners-card", "Landscape"), ("corners-card-portrait", "Portrait")]], 1.0)
