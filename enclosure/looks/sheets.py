"""Puts the renders of each look on one sheet. Needs Python with Pillow.

python3 sheets.py <folder with the renders>
"""
import pathlib
import sys

from PIL import Image, ImageDraw, ImageFont

HERE = pathlib.Path(__file__).resolve().parent
TITLES = {"classic": "Classic", "slim": "Slim", "corners": "Photo corners"}
TILES = [("front", "Front"), ("portrait", "Portrait"), ("back", "Back"), ("side", "Side"), ("card", "Card and USB-C")]
ZOOM = {"front": 1.5, "portrait": 1.55, "back": 1.6, "side": 1.45, "card": 1.0}     # the same for every look
INK, PAPER = (40, 38, 36), (246, 245, 243)


def font(size):
    for name in ("/System/Library/Fonts/Helvetica.ttc", "DejaVuSans.ttf", "arial.ttf"):
        try:
            return ImageFont.truetype(name, size)
        except OSError:
            pass
    return ImageFont.load_default()


def tile(folder, look, view, w, h):
    im = Image.open(folder / f"{look}-{view}.png").convert("RGB")
    k = max(w / im.width, h / im.height) * ZOOM[view]
    im = im.resize((round(im.width * k), round(im.height * k)), Image.LANCZOS)
    x, y = (im.width - w) // 2, (im.height - h) // 2
    return im.crop((x, y, x + w, y + h))


def label(d, x, y, text):
    f = font(22)
    box = d.textbbox((x + 20, y + 14), text, font=f)
    d.rounded_rectangle((box[0] - 10, box[1] - 7, box[2] + 10, box[3] + 7), 6, fill=PAPER)
    d.text((x + 20, y + 14), text, font=f, fill=INK)


def sheet(folder, look):
    big, small, pad, top = (1000, 750), (492, 367), 16, 90
    im = Image.new("RGB", (pad * 4 + big[0] + 2 * small[0], top + big[1] + pad), PAPER)
    d = ImageDraw.Draw(im)
    d.text((pad + 4, 22), TITLES[look], font=font(44), fill=INK)
    spots = [(pad, top, *big)]
    for i in range(4):
        spots.append((pad * 2 + big[0] + (i % 2) * (small[0] + pad), top + (i // 2) * (small[1] + pad), *small))
    for (view, text), (x, y, w, h) in zip(TILES, spots):
        im.paste(tile(folder, look, view, w, h), (x, y))
        label(d, x, y, text)
    im.save(HERE / f"{look}.jpg", quality=88)


def fronts(folder):
    w, h = 800, 600
    im = Image.new("RGB", (w * 3, h + 70), PAPER)
    d = ImageDraw.Draw(im)
    for i, look in enumerate(TITLES):
        im.paste(tile(folder, look, "front", w, h), (w * i, 70))
        d.text((w * i + 24, 16), TITLES[look], font=font(36), fill=INK)
    im.save(HERE / "all-three.jpg", quality=88)


if __name__ == "__main__":
    src = pathlib.Path(sys.argv[1])
    for name in TITLES:
        sheet(src, name)
    fronts(src)
