#!/usr/bin/env python3
"""Turns app/shared/icon.svg into the icon of the Android app.

    python3 make_icon.py            writes the drawables
    python3 make_icon.py --check    only says whether they still match the drawing

Android cuts icons into circles and other shapes, so the wall is the layer behind and the frame
the one in front, 66 of 108 units wide. Only Python is needed.
"""
import pathlib
import re
import sys
import xml.etree.ElementTree as xml

here = pathlib.Path(__file__).parent
res = here / "app/src/main/res"
SVG = "{http://www.w3.org/2000/svg}"
WIDE = 66


def number(node, name):
    return float(node.get(name))


def rect(n):
    return f"M{number(n, 'x'):g},{number(n, 'y'):g}h{number(n, 'width'):g}v{number(n, 'height'):g}h{-number(n, 'width'):g}z"


def circle(n):
    x, y, r = (number(n, k) for k in ("cx", "cy", "r"))
    return f"M{x - r:g},{y:g}a{r:g},{r:g} 0 1 0 {2 * r:g},0a{r:g},{r:g} 0 1 0 {-2 * r:g},0z"


svg = xml.parse(here / "../shared/icon.svg").getroot()
side = float(svg.get("viewBox").split()[2])
wall, *front = [n for n in svg if n.tag in (SVG + "rect", SVG + "circle", SVG + "path", SVG + "g")]
rail = next(n for n in front if n.tag == SVG + "rect")      # the first one that is not a shadow
window = next(n for n in front if n.get("fill", "").startswith("url("))
hill = front[-1]
scale = WIDE / number(rail, "width")
stops = [s.get("stop-color") for s in svg.iter(SVG + "stop")]


def part(n):
    if n.tag == SVG + "g":      # a soft shadow: one shape, moved down a little
        down = float(re.fullmatch(r"translate\(0 ([\d.]+)\)", n.get("transform")).group(1))
        inner = n[0]
        return (f'        <group android:translateY="{down:g}"><path android:pathData="{rect(inner)}" android:fillColor="{inner.get("fill")}" '
                f'android:fillAlpha="{n.get("opacity")}" /></group>')
    shape = {SVG + "rect": rect, SVG + "circle": circle, SVG + "path": lambda p: p.get("d")}[n.tag](n)
    if n is not window:
        return f'        <path android:pathData="{shape}" android:fillColor="{n.get("fill")}" />'
    top = number(n, "y")
    return (f'        <path android:pathData="{shape}"><aapt:attr name="android:fillColor"><gradient android:type="linear" android:startX="0" android:endX="0" '
            f'android:startY="{top:g}" android:endY="{top + number(n, "height"):g}" android:startColor="{stops[0]}" android:endColor="{stops[1]}" /></aapt:attr></path>')


def drawing(parts):
    move = 54 - side / 2 * scale
    return "\n".join([
        '<?xml version="1.0" encoding="utf-8"?>', "<!-- Made by make_icon.py from app/shared/icon.svg. Change it there. -->",
        '<vector xmlns:android="http://schemas.android.com/apk/res/android" xmlns:aapt="http://schemas.android.com/aapt"',
        '    android:width="108dp" android:height="108dp" android:viewportWidth="108" android:viewportHeight="108">',
        f'    <group android:scaleX="{scale:g}" android:scaleY="{scale:g}" android:translateX="{move:g}" android:translateY="{move:g}">',
        *parts, "    </group>", "</vector>", ""])


files = {
    "drawable/ic_launcher_front.xml": drawing([part(n) for n in front]),
    # One colour, for phones that tint all icons alike. The frame is a ring around the window.
    "drawable/ic_launcher_one_colour.xml": drawing([
        f'        <path android:pathData="{rect(rail)}{rect(window)}" android:fillType="evenOdd" android:fillColor="#000000" />',
        f'        <path android:pathData="{hill.get("d")}" android:fillColor="#000000" />']),
    "values/colors.xml": "\n".join([
        '<?xml version="1.0" encoding="utf-8"?>', "<!-- Made by make_icon.py from app/shared/icon.svg. Change it there. -->", "<resources>",
        f'    <color name="icon_wall">{wall.get("fill")}</color>', "</resources>", ""]),
}
if "--check" in sys.argv:
    old = [name for name, text in files.items() if not (res / name).is_file() or (res / name).read_text() != text]
    sys.exit(f"The icon does not match app/shared/icon.svg any more: {', '.join(old)}. Run make_icon.py" if old else 0)
for name, text in files.items():
    (res / name).write_text(text)
