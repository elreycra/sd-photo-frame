#!/usr/bin/env python3
"""Checks that the planned layout fits and draws it at true size as layout.pdf.

    python3 enclosure/holder/layout.py

Needs only Python. This checks sizes from drawings, not real parts.
"""
import math
import pathlib
import sys

HERE = pathlib.Path(__file__).resolve().parent
sys.path[:0] = [str(HERE.parent), str(HERE.parent / "mockup")]
import params as P  # noqa: E402
from make_template import Page, save  # noqa: E402

# --- Where things end up. Boxes are x1, x2, y1, y2, z1, z2 ------------------------
bx, by, bz = P.BOARD_X, P.BOARD_Y, P.BOARD_Z
mid_y = by + P.BOARD_W / 2
back_of_pcb = bz + P.BOARD_PCB_T
card_x1 = bx + P.CARD_MOUTH_Y - P.CARD_INSERTED
card_z = back_of_pcb + P.CARD_SLOT_T / 2
usb_x = bx + P.BOARD_USB_END
wx1, wx2, wy1, wy2 = P.CARD_WINDOW
BOX = {
    "screen": (-P.SCREEN_W / 2, P.SCREEN_W / 2, -P.SCREEN_H / 2, P.SCREEN_H / 2, 0, P.SCREEN_BODY_T),
    "board": (bx, bx + P.BOARD_L, by, by + P.BOARD_W, bz - P.BOARD_TOP_T, back_of_pcb + P.BOARD_BOTTOM_T),
    "usb plug": (usb_x, usb_x + P.USB_PLUG_L, mid_y - 6, mid_y + 6,
                 bz - P.BOARD_USB_Z - 3.5, bz - P.BOARD_USB_Z + 3.5),
    "card": (card_x1, card_x1 + P.CARD_L, mid_y - 5.5, mid_y + 5.5, card_z - 0.5, card_z + 0.5),
    "cover": (-P.RING_W / 2, P.RING_W / 2, -P.RING_H / 2, P.RING_H / 2, P.COVER_IN_Z, P.COVER_IN_Z + P.COVER_T),
}

# --- Cables -------------------------------------------------------------------
ribbon_turn = bx + P.BOARD_RIBBON_Y - P.RIBBON_W / 2 - 4    # x where it folds towards the screen
ribbon_z = bz - P.BOARD_RIBBON_Z - P.RIBBON_BEND            # it runs in front of the board here
ribbon = (P.BOARD_RIBBON_Z + P.RIBBON_BEND + (bx + P.BOARD_RIBBON_Y - ribbon_turn)
          + (P.SCREEN_RIBBON[1] - mid_y) + (P.SCREEN_BODY_T - ribbon_z) + (P.SCREEN_RIBBON[0] - ribbon_turn))
power = 10 + math.dist((bx + P.BOARD_POWER_Y, mid_y), P.SCREEN_POWER)   # 10 for the bends at both ends
back = P.FRAME_GLASS + P.MAT_T + P.COVER_IN_Z + P.COVER_T


def gap(a, b):
    """Free space between two boxes. Below zero means that they overlap."""
    a, b = BOX[a], BOX[b]
    return max(max(a[i] - b[i + 1], b[i] - a[i + 1]) for i in (0, 2, 4))


CHECKS = [  # what, value, at least
    ("Board to the screen", gap("board", "screen"), 4.0),
    ("Board to the side of the holder, for its wall", by + P.RING_H / 2, 1.5),
    ("Board to the inside of the cover", gap("board", "cover"), 0.5),
    ("Ribbon cable to the mat, in front of the board", ribbon_z, 1.0),
    ("Room above the screw posts. The ribbon cable crosses one", P.COVER_IN_Z - P.SCREEN_T, 2.0),
    ("Card to the USB-C plug it slides past", BOX["card"][4] - BOX["usb plug"][5], 0.3),
    ("Spare ribbon cable", P.RIBBON_L - ribbon, 10.0),
    ("Spare power cable", P.POWER_L - power, 10.0),
    ("Cover opening starts before the card slot", bx + P.CARD_MOUTH_Y - wx1, 0.0),
    ("Cover opening reaches past the USB-C plug", wx2 - BOX["usb plug"][1], 0.0),
    ("Cover opening is tall enough for a finger", wy2 - wy1, 20.0),
    ("Holder wall beside the screen", (P.RING_W - P.SCREEN_W) / 2 - P.SCREEN_GAP, 3.0),
    ("Holder, larger half on the printer", P.PRINT_BED - max(P.RING_W / 2 + abs(P.RING_SPLIT_X), P.RING_H), 5.0),
    ("Cover, larger part on the printer", P.PRINT_BED - max(P.RING_W / 2 + abs(P.COVER_SPLIT_X), P.RING_H), 5.0),
]


def check():
    ok = True
    for what, value, least in CHECKS:
        good = value >= least - 1e-9
        ok &= good
        print(f"{'ok  ' if good else 'BAD '} {what}: {value:.1f} mm, needs {least:g}")
    print(f"     Ribbon path {ribbon:.0f} mm, power path {power:.0f} mm")
    print(f"     From the frame's lip to the back of the cover: {back:.1f} mm")
    for depth in (8.7, 11.1, 12.7, 15.9, 38.1):
        d = back - depth
        print(f"     Frame {depth} mm deep: " + (f"sticks out {d:.1f} mm" if d > 0 else f"sits {-d:.1f} mm inside"))
    return ok


# --- Drawing ------------------------------------------------------------------
BLUE, GREEN, RED, GREY = (0.80, 0.88, 0.96), (0.78, 0.90, 0.78), (0.96, 0.72, 0.66), (0.93, 0.93, 0.93)


def box(p, x1, x2, y1, y2, colour=None, width=0.2, dash=None, grey=0.2):
    cx, cy, w, h = (x1 + x2) / 2, (y1 + y2) / 2, abs(x2 - x1), abs(y2 - y1)
    if colour:
        p.fill(*colour)
        p.rect(cx, cy, w, h, "f")
    p.pen(width, grey, dash)
    p.rect(cx, cy, w, h)


def back_view():
    p = Page(279.4, 215.9, 139.7, 107.95)

    def b(name, *a, **k):  # seen from the back, so x is mirrored
        x1, x2, y1, y2 = (BOX[name] if isinstance(name, str) else name)[:4]
        box(p, -x1, -x2, y1, y2, *a, **k)

    b((-P.FRAME_W / 2, P.FRAME_W / 2, -P.FRAME_H / 2, P.FRAME_H / 2))
    b((-P.RING_W / 2, P.RING_W / 2, -P.RING_H / 2, P.RING_H / 2), GREY, 0.15)
    b("screen", BLUE)
    b((*P.SCREEN_METAL_X, -P.SCREEN_METAL_H / 2, P.SCREEN_METAL_H / 2), None, 0.1, None, 0.5)
    r = P.RIBBON_W / 2
    yellow = (0.98, 0.93, 0.70)
    b((ribbon_turn - r, ribbon_turn + r, mid_y - r, P.SCREEN_RIBBON[1] + r), yellow, 0.1)
    b((ribbon_turn - r, P.SCREEN_RIBBON[0], P.SCREEN_RIBBON[1] - r, P.SCREEN_RIBBON[1] + r), yellow, 0.1)
    for x, y in P.SCREEN_CORNER_POSTS + P.SCREEN_MIDDLE_POSTS:
        b((x - 2.5, x + 2.5, y - 2.5, y + 2.5), (1, 1, 1), 0.15)
    b("board", GREEN)
    p.pen(0.6, 0.35)
    p.line(-(bx + P.BOARD_POWER_Y), mid_y, -P.SCREEN_POWER[0], P.SCREEN_POWER[1])
    b("usb plug", (0.85, 0.85, 0.85))
    b("card", RED)
    b((bx + 55.45, bx + P.CARD_MOUTH_Y, by + P.CARD_SLOT_X[0], by + P.CARD_SLOT_X[1]), (0.75, 0.75, 0.75))
    b((wx1, wx2, wy1, wy2), None, 0.5, (2, 1), 0.0)
    for x, dash in ((P.RING_SPLIT_X, (1, 1)), (P.COVER_SPLIT_X, (5, 2))):
        p.pen(0.25, 0.4, dash)
        p.line(-x, -P.RING_H / 2, -x, P.RING_H / 2)
    p.text(-100, 92, "Plan seen from the back, true size", 12, bold=True)
    p.text(-100, 85, "Landscape. Red: microSD card. Thick dashes: opening in the back cover.", 8)
    p.text(-100, 79.5, "Short dashes: joint in the holder. Long dashes: joint in the cover.", 8)
    p.text(30, 45, "Screen", 10)
    p.text(-P.SCREEN_POWER[0] + 3, P.SCREEN_POWER[1] + 2, "Power cable", 7)
    p.text(-43, P.SCREEN_RIBBON[1] - 1, "Ribbon cable", 7)
    p.text(-bx - 42, mid_y - 1, "Main board", 8)
    p.text(-wx2 + 1, wy2 + 3, "Card and USB-C opening", 7)
    p.text(-usb_x - 25, mid_y - 1, "USB-C", 7)
    return p


def section():
    """Cut through the bottom strip at the card, two times true size."""
    p = Page(279.4, 215.9, 70, 190)
    k = 2.0
    top = -35.0   # y where the drawing starts

    def b(y1, y2, z1, z2, *a, **kw):  # z to the right, y up
        box(p, z1 * k, z2 * k, (y1 - top) * k, (y2 - top) * k, *a, **kw)

    front = -P.MAT_T - P.FRAME_GLASS
    edge = -P.FRAME_H / 2
    wood = (0.80, 0.70, 0.58)
    b(edge - 8, edge, front - 5, front + P.RABBET_DEPTH, wood)
    b(edge - 8, edge + P.FRAME_LIP, front - 5, front, wood)
    b(edge, -P.WINDOW_H / 2, -P.MAT_T, 0, (1, 1, 1))
    b(-P.SCREEN_H / 2, top, 0, P.SCREEN_BODY_T, BLUE)
    b(-P.RING_H / 2, by - 0.25, 0, P.COVER_IN_Z, GREY)
    b(by, by + P.BOARD_W, bz, back_of_pcb, GREEN)
    b(mid_y - 5.7, mid_y + 5.7, back_of_pcb, back_of_pcb + P.CARD_SLOT_T, (0.75, 0.75, 0.75))
    b(mid_y - 5.5, mid_y + 5.5, card_z - 0.5, card_z + 0.5, RED)
    b(mid_y - 4.5, mid_y + 4.5, bz - 3.2, bz, (0.85, 0.85, 0.85))
    for y1, y2 in ((-P.RING_H / 2, wy1), (wy2, top)):
        b(y1, y2, P.COVER_IN_Z, P.COVER_IN_Z + P.COVER_T, GREY)
    p.text(-45, 13, "Cut through the bottom strip at the card, twice true size", 12, bold=True)
    p.text(-45, 6, "Front of the frame on the left, back on the right.", 8)
    x = 62
    for y, s in ((-48, "Screen (blue). Back cover on the right, with the opening below it."),
                 (mid_y + 4, "Main board (green), underside to the back."),
                 (mid_y, "microSD card (red) lies in the opening. Slide it out sideways."),
                 (mid_y - 4, "USB-C socket on the other side of the board."),
                 (edge + 2, f"Store frame (brown), drawn {P.RABBET_DEPTH:g} mm deep inside. This is a guess."),
                 (edge - 2, f"Lip to back of cover: {back:.1f} mm.")):
        p.text(x, (y - top) * k, s, 8)
    return p


if __name__ == "__main__":
    fine = check()
    save(HERE / "layout.pdf", [back_view(), section()], "Holder layout plan")
    print("wrote layout.pdf")
    sys.exit(0 if fine else 1)
