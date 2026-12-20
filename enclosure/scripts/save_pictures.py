"""Saves the PNG files from pictures.py as JPG, with a small note that they are drawings. Needs Pillow.
Run  python3 save_pictures.py folder-with-png
"""
import pathlib
import sys

from PIL import Image, ImageDraw, ImageFont

OUT = pathlib.Path(__file__).resolve().parent.parent / "classic" / "pictures"
OUT.mkdir(parents=True, exist_ok=True)
for path in sorted(pathlib.Path(sys.argv[1]).glob("*.png")):
    im = Image.open(path).convert("RGB")
    d, text, font = ImageDraw.Draw(im), "Computer drawing, not a photo", ImageFont.load_default(26)
    w = d.textlength(text, font=font)
    dark = sum(im.crop((im.width - 440, im.height - 60, im.width, im.height)).resize((1, 1)).getpixel((0, 0))) / 3 < 120
    d.text((im.width - w - 24, im.height - 46), text, font=font, fill=(225, 220, 212) if dark else (95, 95, 92))
    im.save(OUT / f"{path.stem}.jpg", quality=86, optimize=True, progressive=True)
    print(path.stem, im.size, round((OUT / f"{path.stem}.jpg").stat().st_size / 1000), "kB")
