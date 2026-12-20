#!/usr/bin/env python3
"""Writes the paper mock-up and cutting template as PDF, at true size.

    python3 enclosure/mockup/make_template.py

Needs only Python. The sizes come from ../params.py.
"""
import math
import pathlib
import sys
import zlib

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
import params as P  # noqa: E402

MM = 72 / 25.4
PAPER = {"letter": (215.9, 279.4), "a4": (210.0, 297.0)}
SIGHT_W, SIGHT_H = P.FRAME_W - 2 * P.FRAME_LIP, P.FRAME_H - 2 * P.FRAME_LIP

# Widths of the standard Helvetica font, for characters 32 to 126.
_W = [278, 278, 355, 556, 556, 889, 667, 191, 333, 333, 389, 584, 278, 333, 278, 278] + [556] * 10 + [
    278, 278, 584, 584, 584, 556, 1015, 667, 667, 722, 722, 667, 611, 778, 722, 278, 500, 667, 556, 833,
    722, 778, 667, 778, 722, 667, 611, 722, 667, 944, 667, 667, 611, 278, 278, 278, 469, 556, 333, 556,
    556, 500, 556, 556, 278, 556, 556, 222, 222, 500, 222, 833, 556, 556, 556, 556, 333, 500, 278, 556,
    500, 722, 500, 500, 500, 334, 260, 334, 584]


class Page:
    """Draws in millimetres. (0, 0) is the point given as the origin."""

    def __init__(self, w, h, ox=0.0, oy=0.0):
        self.w, self.h, self.ox, self.oy, self.ops = w, h, ox, oy, []

    def pt(self, x, y):
        return f"{(x + self.ox) * MM:.3f} {(y + self.oy) * MM:.3f}"

    def raw(self, s):
        self.ops.append(s)

    def pen(self, width=0.25, grey=0.0, dash=None):
        d = " ".join(f"{v * MM:.2f}" for v in dash) if dash else ""
        self.raw(f"{width * MM:.3f} w {grey:.2f} G [{d}] 0 d")

    def line(self, x1, y1, x2, y2):
        self.raw(f"{self.pt(x1, y1)} m {self.pt(x2, y2)} l S")

    def rect(self, cx, cy, w, h, op="S"):
        self.raw(f"{self.pt(cx - w / 2, cy - h / 2)} {w * MM:.3f} {h * MM:.3f} re {op}")

    def fill(self, r, g, b):
        self.raw(f"{r:.3f} {g:.3f} {b:.3f} rg")

    def poly(self, pts):
        self.raw(f"{self.pt(*pts[0])} m " + " ".join(f"{self.pt(*p)} l" for p in pts[1:]) + " h f")

    def text(self, x, y, s, size=9, align="l", grey=0.0, bold=False):
        # Bold is a little wider; only left aligned text uses it.
        w = sum(_W[ord(c) - 32] for c in s) / 1000 * size / MM
        x -= {"l": 0, "c": w / 2, "r": w}[align]
        s = s.replace("\\", "\\\\").replace("(", "\\(").replace(")", "\\)")
        self.raw(f"BT {grey:.2f} g /{'B' if bold else 'F'} {size} Tf {self.pt(x, y)} Td ({s}) Tj ET")


def save(path, pages, title):
    n = len(pages)
    objs = [f"<< /Type /Catalog /Pages 2 0 R /ViewerPreferences << /PrintScaling /None >> >>".encode(),
            f"<< /Type /Pages /Count {n} /Kids [{' '.join(f'{6 + 2 * i} 0 R' for i in range(n))}] >>".encode(),
            b"<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica >>",
            b"<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica-Bold >>",
            f"<< /Title ({title}) >>".encode()]
    for i, p in enumerate(pages):
        objs.append(f"<< /Type /Page /Parent 2 0 R /MediaBox [0 0 {p.w * MM:.3f} {p.h * MM:.3f}] "
                    f"/Resources << /Font << /F 3 0 R /B 4 0 R >> >> /Contents {7 + 2 * i} 0 R >>".encode())
        data = zlib.compress("\n".join(p.ops).encode("ascii"))
        objs.append(b"<< /Length %d /Filter /FlateDecode >>\nstream\n" % len(data) + data + b"\nendstream")
    out, offs = bytearray(b"%PDF-1.4\n"), []
    for i, o in enumerate(objs, 1):
        offs.append(len(out))
        out += b"%d 0 obj\n" % i + o + b"\nendobj\n"
    xref = len(out)
    out += b"xref\n0 %d\n0000000000 65535 f \n" % (len(objs) + 1)
    out += b"".join(b"%010d 00000 n \n" % o for o in offs)
    out += b"trailer << /Size %d /Root 1 0 R /Info 5 0 R >>\nstartxref\n%d\n%%%%EOF\n" % (len(objs) + 1, xref)
    pathlib.Path(path).write_bytes(out)


def ruler(p, x, y):
    """A 100 mm and a 4 inch bar. x, y is the left end of the upper one."""
    for length, n, dy, name in ((100, 10, 0, "100 mm"), (101.6, 4, -9, "4 inches")):
        p.pen(0.25)
        p.line(x, y + dy, x + length, y + dy)
        for i in range(n + 1):
            p.line(x + length * i / n, y + dy, x + length * i / n, y + dy + 2.5)
        p.text(x + length + 3, y + dy, name, 8)


def scene(p, w, h):
    """A made-up landscape, w by h, clipped to the mat window."""
    p.raw("q")
    p.rect(0, 0, w, h, "W n")
    bands = 60
    for i in range(bands):
        t = i / (bands - 1)
        p.fill(0.98 - 0.63 * t, 0.80 - 0.22 * t, 0.62 + 0.18 * t)
        p.rect(0, -h / 2 + h * (i + 0.5) / bands, w, h / bands + 0.3, "f")
    sx, sy, r = w * 0.2, h * 0.1, min(w, h) * 0.085
    p.fill(1.0, 0.95, 0.80)
    p.poly([(sx + r * math.cos(a * math.pi / 36), sy + r * math.sin(a * math.pi / 36)) for a in range(72)])
    for base, amp, k, ph, rgb in ((-0.02, 0.075, 2.1, 0.4, (0.46, 0.55, 0.66)),
                                  (-0.14, 0.060, 2.9, 2.0, (0.30, 0.44, 0.48)),
                                  (-0.28, 0.045, 1.7, 4.1, (0.16, 0.30, 0.27))):
        top = [(-w / 2 + w * i / 80, h * (base + amp * math.sin(k * math.pi * i / 80 + ph)
                                          + amp * 0.3 * math.sin(3.1 * k * math.pi * i / 80))) for i in range(81)]
        p.fill(*rgb)
        p.poly(top + [(w / 2, -h / 2), (-w / 2, -h / 2)])
    p.raw("Q")


def look(paper, portrait):
    """Only what you see from the front once it is in the frame."""
    short, long = PAPER[paper]
    w, h = (short, long) if portrait else (long, short)
    p = Page(w, h, w / 2, h / 2)
    sw, sh, ww, wh = SIGHT_W, SIGHT_H, P.WINDOW_W, P.WINDOW_H
    if portrait:
        sw, sh, ww, wh = sh, sw, wh, ww
    band = 5.0
    p.fill(0.25, 0.22, 0.20)
    p.rect(0, 0, sw + 2 * band, sh + 2 * band, "f")
    p.fill(1, 1, 1)
    p.rect(0, 0, sw, sh, "f")
    scene(p, ww, wh)
    p.pen(0.5, 0.75)
    p.rect(0, 0, ww + 0.5, wh + 0.5)
    side, top = (sw - ww) / 2, (sh - wh) / 2
    p.text(0, -sh / 2 + 3, f"{'Portrait' if portrait else 'Landscape'}, true size. Border you see: "
           f"{side:.1f} mm at the sides, {top:.1f} mm at top and bottom", 7, "c", 0.6)
    return p


def mat_lines(p):
    p.pen(0.25)
    p.rect(0, 0, P.FRAME_W, P.FRAME_H)
    p.rect(0, 0, P.WINDOW_W, P.WINDOW_H)
    p.pen(0.15, 0.45, (3, 1.5))
    p.rect(0, 0, P.PICTURE_W, P.PICTURE_H)
    p.pen(0.15, 0.65, (0.6, 1.2))
    p.rect(0, 0, SIGHT_W, SIGHT_H)


def mat_words(p, x):
    """Goes in the window, which is thrown away. x is the left edge of the words."""
    y = P.WINDOW_H / 2 - 12
    p.text(x, y, "Mat cutting template, true size", 13, bold=True)
    for i, s in enumerate((f"Outside {P.FRAME_W:g} x {P.FRAME_H:g} mm. Window {P.WINDOW_W:.2f} x {P.WINDOW_H:.2f} mm.",
                           "Cut on the two solid lines.",
                           f"Dashed line: edge of the picture on the screen, {P.MAT_OVERLAP:g} mm outside the window.",
                           "Dotted line: where the lip of a typical frame covers the mat (about 6 mm).",
                           "Measure the bars before you cut. If they are wrong, print again at 100%.")):
        p.text(x, y - 8 - 5.5 * i, s, 8.5)
    ruler(p, x, y - 48)


def cut_sheet(paper):
    h, w = PAPER[paper]
    p = Page(w, h, w / 2, h / 2)
    mat_lines(p)
    mat_words(p, -P.WINDOW_W / 2 + 12)
    return p


def cut_half(paper, left):
    w, h = PAPER[paper]
    half, lap = P.FRAME_W / 2, 12.0
    # The half sheet runs from the outer edge to the middle line plus the overlap.
    mid = (-half + lap) / 2 if left else (half - lap) / 2
    p = Page(w, h, w / 2 - mid, h / 2)
    x0, x1 = (-half - 5, lap) if left else (-lap, half + 5)
    p.raw(f"q {p.pt(x0, -P.FRAME_H / 2 - 5)} {(x1 - x0) * MM:.3f} {(P.FRAME_H + 10) * MM:.3f} re W n")
    mat_lines(p)
    p.raw("Q")
    p.pen(0.2, 0.3, (6, 1.5, 1, 1.5))
    p.line(0, -P.FRAME_H / 2 - 8, 0, P.FRAME_H / 2 + 8)
    p.pen(0.25)
    for y in (-90, -60, 0, 60, 90):  # marks that must meet their twin on the other sheet
        p.line(-3, y, 3, y)
    p.text(mid, P.FRAME_H / 2 + 14, f"Mat template in two sheets: {'left' if left else 'right'} half", 12, "c")
    p.text(mid, -P.FRAME_H / 2 - 13,
           "Lay both sheets so the long dash-dot lines and the five short marks meet, then tape them.", 8, "c")
    ruler(p, mid - 55, -P.FRAME_H / 2 - 21)
    return p


def first_page(paper):
    w, h = PAPER[paper]
    p = Page(w, h, 22, h - 25)
    p.text(0, 0, "8x10 frame, full-size mock-up", 18, bold=True)
    side, top = (SIGHT_W - P.WINDOW_W) / 2, (SIGHT_H - P.WINDOW_H) / 2
    y = -12
    for s in ("Print every page at 100%, also called Actual size. Turn off Fit to page.",
              "Then measure the two bars below with a ruler. Both must be right.",
              "",
              "Page 2   What you will see with the frame in landscape",
              "Page 3   What you will see with the frame in portrait",
              "Page 4   Mat cutting template on one sheet",
              "Pages 5 and 6   The same template on two sheets, if your printer cuts off page 4",
              "",
              "To judge the look: trim page 2 or 3 along the outside of the dark band,",
              "put it behind the glass of any 8x10 frame and step back.",
              "The question to answer: are the uneven borders fine?",
              f"With a typical frame lip you see {side:.1f} mm on the two short sides of the picture",
              f"and {top:.1f} mm on the two long sides.",
              "",
              "While the frame is open, please also measure:",
              "1.  The opening at the back, width and height",
              "2.  The depth, from the back of the glass to the back of the frame",
              "3.  How far the front lip covers the paper on each side",
              "4.  The width of the frame itself, from the opening to its outside edge",
              "",
              "Nothing here has been tried in a real frame yet."):
        p.text(0, y, s, 10)
        y -= 6.2
    ruler(p, 0, y - 12)
    return p


def pages(paper):
    return [first_page(paper), look(paper, False), look(paper, True),
            cut_sheet(paper), cut_half(paper, True), cut_half(paper, False)]


if __name__ == "__main__":
    for paper in PAPER:
        save(HERE / f"mat-template-{paper}.pdf", pages(paper), "8x10 frame mat template")
        print("wrote", f"mat-template-{paper}.pdf")
