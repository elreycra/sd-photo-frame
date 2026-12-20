"""Three looks for the printed frame, as simple shapes to choose from. Not for printing.

Run inside Fusion: build() makes a new document with all three side by side, shots(folder)
takes the pictures, numbers() prints size, plastic and time. Only the outside and the main
dimensions are worked out. Catches, ribs and cable paths come after a look is chosen.

Axes as in ../params.py: seen from the back, x right, y up, z towards you, millimetres,
zero in the middle of the screen on the front of its glass.
"""
import importlib.util
import math
import pathlib
import time

import adsk.core as core
import adsk.fusion as fusion

HERE = pathlib.Path(__file__).resolve().parent


def _module(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    m = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(m)
    return m


P = _module("frame_params", HERE.parent / "params.py")
B = _module("frame_build", HERE.parent / "fusion" / "build.py")
WIN_W, WIN_H = P.WINDOW_W, P.WINDOW_H

ST = _module("frame_stand", HERE / "stand.py")      # sizes of the stand, and the sums behind them
SLOPE = math.tan(math.radians(ST.LEAN))

# What makes each look. Millimetres. Border, depth and board place are in stand.py.
INSIDE = dict(WALL=2.4, SPLIT_X=-24.0)
LOOKS = {
    "classic": dict(INSIDE, X=0.0, FRONT=7.0,       # FRONT: how far the front stands out before the glass
        FRAME_SCREWS=[(x, 89.0) for x in (-118, -42, 34, 119)] + [(x, -89.0) for x in (-118, -42, -16, 119)]
        + [(x, y) for x in (-129.5, 129.5) for y in (-35, 35)]),
    "slim": dict(WALL=2.5, SPLIT_X=56.0, X=420.0, FRONT=2.5, EDGE_Z=8.5, CORNER_R=9.0,      # EDGE_Z: from here the back slopes at 45 degrees
        FRAME_SCREWS=[(x, y) for y in (77.5, -77.5) for x in (-105, 40, 72, 105)] + [(x, y) for x in (-118.6, 118.6) for y in (-30, 45)]),
    "corners": dict(INSIDE, X=840.0, FRONT=4.6, OVERLAY=1.6, LEG=67.2, CORNER_R=9.0,
        FRAME_SCREWS=[(sx * 119.0, sy * 89.0) for sx in (-1, 1) for sy in (-1, 1)] + [(sx * 129.5, sy * 78.0) for sx in (-1, 1) for sy in (-1, 1)]
        + [(-60, 89.0), (40, 89.0), (-60, -89.0), (-16, -89.0), (-129.5, 0), (129.5, 0)]),
}
for _n, _q in LOOKS.items():
    _q["BORDER"], _q["FOOT_Z"], _q["BACK_Z"], _, _q["BOARD"] = ST.LOOKS[_n]
LOOKS["pull-out"] = dict(LOOKS["corners"], X=1260.0)      # Photo corners again, with the other stand
LEG_AT, LEG_W, REACH = ST.LEG_AT, ST.LEG_W, ST.REACH
DISC_D = 56.0           # the turning stand
COLOURS = {
    "classic": {"Rail": (126, 78, 48), "Liner": (240, 234, 220), "Back": (112, 72, 46), "Leg": (126, 78, 48), "Disc": (126, 78, 48)},
    "slim": {"Rail": (84, 90, 98), "Back": (104, 111, 120), "Leg": (84, 90, 98), "Disc": (84, 90, 98)},
    "corners": {"Rail": (236, 233, 226), "Corner": (200, 84, 48), "Back": (236, 233, 226), "Leg": (200, 84, 48), "Disc": (200, 84, 48)},
    "": {"Glass": (10, 10, 12), "Metal": (190, 194, 198), "Post": (190, 194, 198), "Screw": (170, 172, 176), "Circuit board": (30, 110, 70), "Socket": (200, 202, 206),
         "microSD card": (40, 90, 190), "Plug": (30, 30, 32), "Cable": (30, 30, 32), "Picture": (240, 240, 240), "Table": (222, 216, 208)},
}


COLOURS["pull-out"] = COLOURS["corners"]


# --- Solids -------------------------------------------------------------------------
class Shop:
    """Makes solids. Each one is a loose copy, so it can be cut and joined freely."""

    def __init__(self, design):
        self.tm = fusion.TemporaryBRepManager.get()
        self.scratch = design.rootComponent.occurrences.addNewComponent(core.Matrix3D.create())
        self.c = self.scratch.component

    def box(self, x1, x2, y1, y2, z1, z2):
        return self.tm.createBox(core.OrientedBoundingBox3D.create(
            core.Point3D.create((x1 + x2) / 20, (y1 + y2) / 20, (z1 + z2) / 20), core.Vector3D.create(1, 0, 0),
            core.Vector3D.create(0, 1, 0), abs(x2 - x1) / 10, abs(y2 - y1) / 10, abs(z2 - z1) / 10))

    def rod(self, a, b, d):
        return self.tm.createCylinderOrCone(core.Point3D.create(*(v / 10 for v in a)), d / 20,
                                            core.Point3D.create(*(v / 10 for v in b)), d / 20)

    def ball(self, a, d):
        return self.tm.createSphere(core.Point3D.create(*(v / 10 for v in a)), d / 20)

    def prism(self, pts, lo, hi, axis="z"):
        """Closed outline pulled from lo to hi along an axis. A corner can be ("arc", via, end).

        Corners are (x, y) along z, (y, z) along x and (x, z) along y.
        """
        c = self.c
        plane = {"z": c.xYConstructionPlane, "x": c.yZConstructionPlane, "y": c.xZConstructionPlane}[axis]
        sk = c.sketches.add(plane)
        sk.isComputeDeferred = True

        def at(p):
            q = {"z": (p[0], p[1], 0), "x": (0, p[0], p[1]), "y": (p[0], 0, p[1])}[axis]
            return sk.modelToSketchSpace(core.Point3D.create(*(v / 10 for v in q)))

        first = last = pts[0]
        for p in list(pts[1:]) + [first]:
            if p[0] == "arc":
                sk.sketchCurves.sketchArcs.addByThreePoints(at(last), at(p[1]), at(p[2]))
                last = p[2]
            else:
                sk.sketchCurves.sketchLines.addByTwoPoints(at(last), at(p))
                last = p
        sk.isComputeDeferred = False
        if sk.profiles.count != 1:
            raise RuntimeError(f"outline is not closed: {pts[:3]}")
        ex = c.features.extrudeFeatures
        inp = ex.createInput(sk.profiles.item(0), fusion.FeatureOperations.NewBodyFeatureOperation)
        # The plane for y looks backwards, so find the direction from the result.
        inp.setDistanceExtent(False, core.ValueInput.createByReal((hi - lo) / 10))
        n = c.bRepBodies.count
        ex.add(inp)
        b = c.bRepBodies.item(n)
        t = self.tm.copy(b)
        b.deleteMe()
        sk.deleteMe()
        i = "xyz".index(axis)
        low = [t.boundingBox.minPoint.x, t.boundingBox.minPoint.y, t.boundingBox.minPoint.z][i]
        v = [0, 0, 0]
        v[i] = lo / 10 - low
        return self.move(t, *[q * 10 for q in v])

    def move(self, b, x=0, y=0, z=0, turn=0):
        """Turns around z, then moves. Changes b itself."""
        m = core.Matrix3D.create()
        m.setToRotation(math.radians(turn), core.Vector3D.create(0, 0, 1), core.Point3D.create(0, 0, 0))
        m.translation = core.Vector3D.create(x / 10, y / 10, z / 10)
        self.tm.transform(b, m)
        return b

    def copy(self, b, **how):
        return self.move(self.tm.copy(b), **how)

    def _do(self, a, others, op):
        for b in others:
            if not self.tm.booleanOperation(a, b, op):
                raise RuntimeError("a cut or join failed")
        return a

    def cut(self, a, *others):
        return self._do(a, others, fusion.BooleanTypes.DifferenceBooleanType)

    def join(self, a, *others):
        return self._do(a, others, fusion.BooleanTypes.UnionBooleanType)

    def common(self, a, *others):
        return self._do(a, others, fusion.BooleanTypes.IntersectionBooleanType)

    def rounded(self, w, h, r, z1, z2):
        """Plate with round corners, centred."""
        b = self.join(self.box(-w / 2 + r, w / 2 - r, -h / 2, h / 2, z1, z2), self.box(-w / 2, w / 2, -h / 2 + r, h / 2 - r, z1, z2))
        for sx in (-1, 1):
            for sy in (-1, 1):
                p = (sx * (w / 2 - r), sy * (h / 2 - r))
                self.join(b, self.rod((*p, z1), (*p, z2), 2 * r))
        return b


    def sloped(self, w, h, r, z0, z1, off=0.0):
        """A block that is straight up to z0 and then gets narrower on all sides, so that a
        frame that leans back stands on its whole edge. off makes it smaller all around."""
        hw, hh, d = w / 2 - off, h / 2 - off, (z1 - z0) * SLOPE
        a = self.prism([(-hh, -20), (hh, -20), (hh, z0), (hh - d, z1), (-hh + d, z1), (-hh, z0)], -hw, hw, "x")
        b = self.prism([(-hw, -20), (hw, -20), (hw, z0), (hw - d, z1), (-hw + d, z1), (-hw, z0)], -hh, hh, "y")
        self.common(a, b)
        r -= off
        if r > d:
            for sx in (-1, 1):
                for sy in (-1, 1):
                    x, y = sx * (hw - r), sy * (hh - r)
                    self.cut(a, self.box(*sorted((x, sx * (hw + 1))), *sorted((y, sy * (hh + 1))), -21, z1 + 1))
                    p = [core.Point3D.create(x / 10, y / 10, z / 10) for z in (-20, z0, z1)]
                    self.join(a, self.tm.createCylinderOrCone(p[0], r / 10, p[1], r / 10),
                              self.tm.createCylinderOrCone(p[1], r / 10, p[2], (r - d) / 10))
        return a

    def tube(self, pts, d):
        """A cable through these points."""
        out = self.rod(pts[0], pts[1], d)
        for a, b in zip(pts[1:], pts[2:]):
            self.join(out, self.ball(a, d), self.rod(a, b, d))
        return out


def size(q):
    return WIN_W + 2 * q["BORDER"], WIN_H + 2 * q["BORDER"]


# --- Parts that all looks share -------------------------------------------------------
def bought(s, q, name):
    """Screen, board, card, plug and cable."""
    w, h = size(q)
    bx, by, bz = q["BOARD"]
    out = [("Glass", s.box(-P.SCREEN_W / 2, P.SCREEN_W / 2, -P.SCREEN_H / 2, P.SCREEN_H / 2, 0, P.SCREEN_GLASS_T)),
           ("Metal", s.box(*P.SCREEN_METAL_X, -P.SCREEN_METAL_H / 2, P.SCREEN_METAL_H / 2, P.SCREEN_GLASS_T, P.SCREEN_BODY_T)),
           *[("Post", s.rod((x, y, P.SCREEN_BODY_T), (x, y, P.SCREEN_T), 5)) for x, y in P.SCREEN_CORNER_POSTS + P.SCREEN_MIDDLE_POSTS],
           ("Circuit board", s.box(bx, bx + P.BOARD_L, by, by + P.BOARD_W, bz, bz + P.BOARD_PCB_T))]
    back, mid = bz + P.BOARD_PCB_T, by + P.BOARD_W / 2
    mouth = bx + P.CARD_MOUTH_Y
    out += [("Socket", s.box(mouth - 12, mouth, mid - 6, mid + 6, back, back + P.CARD_SLOT_T)),
            ("microSD card", s.box(mouth, mouth + P.CARD_L - P.CARD_INSERTED, mid - 5.5, mid + 5.5, back + 0.8, back + 1.8))]
    usb, uz = bx + P.BOARD_USB_END, bz - P.BOARD_USB_Z
    out.append(("Plug", s.box(usb, usb + ST.PLUG_L, mid - 6, mid + 6, uz - 3.5, uz + 3.5)))
    for way in ("landscape", "portrait"):
        out.append((f"Cable {way}", s.tube(ST.cable_path("corners" if name == "pull-out" else name, way), ST.CABLE_D)))
    return out


def cable_grooves(s, q, name):
    """Room for the cable: behind a standing frame, and towards the bottom edge on a wall."""
    w, h = size(q)
    z = q["BACK_Z"]
    mid = q["BOARD"][1] + P.BOARD_W / 2
    end = ST.cable("corners" if name == "pull-out" else name)["channel"]
    start = q["BOARD"][0] + P.BOARD_USB_END + ST.PLUG_L
    down = s.box(end - 7, end + 1, -h / 2 - 1, mid, z - 6, z + 1) if name == "slim" else \
        s.box(start + 8, end + 4, -h / 2 - 1, mid, z - 6, z + 1)
    return [s.box(start - 1, end, mid - 5, mid + 5, z - 14, z + 1), down, s.box(end - 1, w / 2 + 1, mid - 1.5, mid + 4, z - 5, z + 1)]


def back_cuts(s, q, plate, name):
    """Opening for card and plug, cable grooves, slots, keyholes, place for the leg."""
    w, h = size(q)
    z2 = q["BACK_Z"]
    z1 = z2 - 8
    bx, by, bz = q["BOARD"]
    x1, x2 = bx + P.CARD_MOUTH_Y - 2, bx + P.BOARD_USB_END + ST.PLUG_L + 8
    y1, y2 = by - 0.3, by + P.BOARD_W + 0.3
    cuts = [s.box(x1, x2, y1, y2, z1 - 4, z2 + 1), *cable_grooves(s, q, name)]
    a = LEG_AT
    slim = name == "slim"
    for row in (1, -1):
        for i in range(-13, 15):
            x = i * 8.0
            if abs(x - q["SPLIT_X"]) < 5 or abs(x) > (104 if slim else 110) or row > 0 and abs(x - a) < DISC_D / 2 + 8:
                continue
            if slim and row < 0 and x < 12:
                if x < x1 - 6:
                    cuts.append(s.box(x - 1.5, x + 1.5, by + 1, by + P.BOARD_W - 1, z1, z2 + 1))
                continue
            cuts.append(s.box(x - 1.5, x + 1.5, row * 44 - 18, (-26 if row < 0 else 62) if not (slim and row < 0) else -20, z1, z2 + 1)
                        if not (slim and row < 0) else s.box(x - 1.5, x + 1.5, -45, -18, z1, z2 + 1))
    if not slim:        # air for the main chip
        for i in range(5):
            x = bx + 10 + 8 * i
            cuts.append(s.box(x - 1.5, x + 1.5, by + 3, by + P.BOARD_W - 3, z1, z2 + 1))
    top = h / 2 - (20 if slim else 28)
    cuts += [s.rod((0, top - 8, z1), (0, top - 8, z2 + 1), 8.5), s.box(-2.1, 2.1, top - 8, top, z1, z2 + 1), s.rod((0, top, z1), (0, top, z2 + 1), 4.2)]
    side = -(w / 2 - (22 if slim else 28))
    cuts += [s.rod((side + 8, 0, z1), (side + 8, 0, z2 + 1), 8.5), s.box(side, side + 8, -2.1, 2.1, z1, z2 + 1), s.rod((side, 0, z1), (side, 0, z2 + 1), 4.2)]
    if name == "pull-out":
        r = LEG_W / 2 + 0.2
        cuts.append(s.box(a - r, a + r, a - r, a + r, z1, z2 + 1))
    else:
        cuts.append(s.rod((a, a, z1), (a, a, z2 + 1), DISC_D + 0.4))
    # The groove towards the side gets a floor, or it would cut the back into loose pieces.
    end, mid = ST.cable("corners" if name == "pull-out" else name)["channel"], by + P.BOARD_W / 2
    d = (z2 - q["FOOT_Z"]) * SLOPE + q["WALL"] + q.get("OVERLAY", 0) + 1 if not slim else 12
    s.join(plate, s.box(end + 0.5, w / 2 - d, mid - 3.5, mid + 6, z2 - 6.5, z2 - (0 if not slim else 0.2)))
    return s.cut(plate, *cuts)


def screws(s, q, plate):
    """Holes for the screw heads in the plate, and the heads."""
    posts = [(x, y) for x, y in P.SCREEN_CORNER_POSTS]
    heads = []
    for x, y in q["FRAME_SCREWS"] + posts:
        top = q["BACK_Z"]
        if "EDGE_Z" in q:       # on the sloping edge the back is lower
            w, h = size(q)
            d = (q["EDGE_Z"] - q["FOOT_Z"]) * SLOPE
            top = min(top, q["EDGE_Z"] + min(w / 2 - d - abs(x), h / 2 - d - abs(y)) - 2.4)     # sunk, also on the low side
        s.cut(plate, s.rod((x, y, top - 1.8), (x, y, q["BACK_Z"] + 1), 5.4))
        head = s.rod((x, y, top - 1.9), (x, y, top - 0.3), 4.6)
        s.cut(head, s.box(x - 1.4, x + 1.4, y - 0.35, y + 0.35, top - 1.1, top), s.box(x - 0.35, x + 0.35, y - 1.4, y + 1.4, top - 1.1, top))
        heads.append(("Screw", head))
    return heads


def halves(s, q, plate):
    """Cuts the back in two. The 0.2 mm gap shows the joint."""
    x = q["SPLIT_X"]
    return [("Back", s.common(s.tm.copy(plate), s.box(-300, x - 0.1, -300, 300, -50, 50))),
            ("Back", s.common(plate, s.box(x + 0.1, 300, -300, 300, -50, 50)))]


def foot_of(q, out):
    """How high up the frame the table is, at this distance behind the front of the glass."""
    return -size(q)[1] / 2 + (out - q["FOOT_Z"]) * SLOPE


def blade(s, q, top):
    """The leg itself, seen from the side. Same width everywhere, so it prints lying down."""
    a, z, r = LEG_AT, q["BACK_Z"], LEG_W / 2
    far = z + REACH
    side = [(a + top, z), (a + top, z + 2.5), (a - 6, z + 2.5), (foot_of(q, far), far), (foot_of(q, far - 7), far - 7), (a - r, z + 2.5), (a - r, z)]
    return s.prism(side, a - r, a + r, "x")


def turning_stand(s, q):
    """A disc that cannot fall out, because its rim is behind the back. The leg hooks onto it."""
    a, z = LEG_AT, q["BACK_Z"]
    disc = s.rod((a, a, z - 2.6), (a, a, z), DISC_D)
    s.join(disc, s.rod((a, a, z - 5), (a, a, z - 2.6), DISC_D + 6))
    return [("Disc", disc), ("Leg", blade(s, q, LEG_W / 2))]


def pull_out_stand(s, q):
    """One part. The lower edge hooks under the back, the upper edge clicks in."""
    a, z, r = LEG_AT, q["BACK_Z"], LEG_W / 2
    b = blade(s, q, r)
    s.join(b, s.box(a - r, a + r, a - r, a - r + 3, z - 5, z + 1), s.box(a - r, a + r, a - r - 3, a - r + 3, z - 5, z - 2.7),
           s.box(a - r, a + r, a + r - 2, a + r, z - 5, z + 1), s.prism([(a + r - 1, z - 5), (a + r + 1.2, z - 3.8), (a + r - 1, z - 2.6)], a - r, a + r, "x"))
    return [("Leg", b)]


def turned(s, q, body, angle, lift=0.0):
    """A copy, turned around the middle of the stand. 0 is landscape, 90 is portrait."""
    a = LEG_AT
    b = s.copy(body, x=-a, y=-a)
    return s.move(s.move(b, turn=angle), x=a, y=a, z=lift)


def four(s, make, w, h):
    """Bottom, top, left and right rail from one function that makes a bottom rail."""
    return [make(w, h), s.move(make(w, h), turn=180), s.move(make(h, w), turn=-90), s.move(make(h, w), turn=90)]


def mitre(s, w, h, b, gap=0.12):
    """The area of a bottom rail with 45 degree ends."""
    return s.prism([(-w / 2 + gap, -h / 2), (w / 2 - gap, -h / 2), (w / 2 - b - gap - 5, -h / 2 + b + 5), (-w / 2 + b + gap + 5, -h / 2 + b + 5)], -30, 60)


# --- The three looks --------------------------------------------------------------------
def wall_lines(y, q, first, wall):
    """Outer and inner line of a sloping wall, in the cross-section of a rail."""
    f, z = q["FOOT_Z"], q["BACK_Z"]
    return [(y(first + (z - f) * SLOPE), z), (y(first), f)], [(y(first + wall - f * SLOPE), 0), (y(first + wall + (z - f) * SLOPE), z)]


def flat_back(s, q, r):
    """The back goes in from behind, so it is as large as the opening there."""
    w, h = size(q)
    z = q["BACK_Z"]
    d = (z - q["FOOT_Z"]) * SLOPE + q["WALL"] + q.get("OVERLAY", 0) + 0.3
    if r:
        return s.rounded(w - 2 * d, h - 2 * d, r, z - 2.5, z)
    return s.box(-w / 2 + d, w / 2 - d, -h / 2 + d, h / 2 - d, z - 2.5, z)


def classic(s, q):
    w, h = size(q)
    b, seam = q["BORDER"], 20.0         # seam: the light inner part starts here. A change of filament while printing

    def rail(w, h, liner):
        y = lambda v: v - h / 2          # noqa: E731
        if liner:
            p = [(y(seam), -3.0), (y(b - 1.8), -3.0), (y(b), -1.2), (y(b), 0), (y(seam), 0)]
        else:
            outer, inner = wall_lines(y, q, 0, q["WALL"])
            p = outer + [(y(0), -4.5), ("arc", (y(0.75), -6.25), (y(2.5), -7.0)), (y(9), -7.0), (y(9), -6.2),
                         ("arc", (y(13), -4.35), (y(seam - 1.5), -3.7)), (y(seam), -3.7), (y(seam), 0)] + inner
        return s.common(s.prism(p, -w / 2, w / 2, "x"), mitre(s, w, h, b))

    out = [("Rail", r) for r in four(s, lambda a, c: rail(a, c, False), w, h)]
    out += [("Liner", r) for r in four(s, lambda a, c: rail(a, c, True), w, h)]
    return out, flat_back(s, q, 0)


def slim(s, q):
    w, h = size(q)
    b, wall, z, e, f = q["BORDER"], q["WALL"], q["BACK_Z"], q["EDGE_Z"], q["FOOT_Z"]
    n = (e - f) * SLOPE                 # the edge is this much narrower where the back begins

    def rail(w, h):
        y = lambda v: v - h / 2          # noqa: E731
        p = [(y(n), e), (y(0), f), (y(1.0), -2.5), (y(b - 1.3), -2.5), (y(b), -1.2), (y(b), 0), (y(wall), 0), (y(wall + n), e)]
        return s.common(s.prism(p, -w / 2, w / 2, "x"), mitre(s, w, h, b))

    def shell(off):
        """The sloping back, made smaller by off."""
        hw, hh, t, d = w / 2 - n - off, h / 2 - n - off, z - off, z - e
        low = e - (1 if off else 0)
        a = s.prism([(-hh, low), (hh, low), (hh, e), (hh - d + off * 0.6, t), (-hh + d - off * 0.6, t), (-hh, e)], -w, w, "x")
        c = s.prism([(-hw, low), (hw, low), (hw, e), (hw - d + off * 0.6, t), (-hw + d - off * 0.6, t), (-hw, e)], -h, h, "y")
        return s.common(a, c)

    whole = s.sloped(w, h, q["CORNER_R"], f, e)
    out = [("Rail", s.common(r, whole)) for r in four(s, rail, w, h)]
    plate = s.cut(s.common(shell(0), s.rounded(w - 2 * n, h - 2 * n, q["CORNER_R"] - n, -20, 60)), shell(wall))
    return out, plate


def corners(s, q):
    w, h = size(q)
    b, z, o, g, f = q["BORDER"], q["BACK_Z"], q["OVERLAY"], q["LEG"], q["FOOT_Z"]
    front, r = -q["FRONT"] + o, q["CORNER_R"]             # front of the plain rails
    whole = s.sloped(w, h, r, f, z)

    def rail(w, h):
        y = lambda v: v - h / 2          # noqa: E731
        outer, inner = wall_lines(y, q, o + 0.15, q["WALL"] - 0.15)
        p = outer + [(y(o + 0.15), front + 0.6), (y(o + 0.75), front), (y(b - 1.2), front), (y(b), front + 1.2), (y(b), 0)] + inner
        return s.prism(p, -w / 2 + b + 0.1, w / 2 - b - 0.1, "x")

    thin = s.cut(s.sloped(w, h, r, f, z), s.sloped(w, h, r, f, z + 1, o))                 # covers the ends of the rails
    thick = s.cut(s.sloped(w, h, r, f, z), s.sloped(w, h, r, f, z + 1, o + q["WALL"]))

    def corner():
        """Bottom left, seen from the back. The triangle covers the ends of both rails."""
        x, y = -w / 2, -h / 2
        c = s.prism([(x, y), (x + g, y), (x, y + g)], -q["FRONT"], front)
        s.join(c, s.box(x, x + b, y, y + b, front, 0),
               s.common(s.tm.copy(thin), s.box(x, x + g, y, y + 12, front, z)), s.common(s.tm.copy(thin), s.box(x, x + 12, y, y + g, front, z)),
               s.common(s.tm.copy(thick), s.box(x, x + b, y, y + b, front, z)))
        return s.common(c, s.tm.copy(whole))

    one = corner()
    m = core.Matrix3D.create()
    m.setCell(0, 0, -1)                 # mirrored for the other diagonal
    two = s.tm.copy(one)
    s.tm.transform(two, m)
    out = [("Rail", k) for k in four(s, rail, w, h)]
    # The main board tucks into a shallow recess in the bottom rail.
    bx, by, bz = q["BOARD"]
    s.cut(out[0][1], s.box(bx - 1, bx + P.BOARD_L + 2, by - 0.5, by + 5, 3, bz + P.BOARD_PCB_T + 0.3))
    out += [("Corner", c) for c in (s.copy(one), s.copy(one, turn=180), s.copy(two), s.copy(two, turn=180))]
    return out, flat_back(s, q, 3)


SHAPES = {"classic": classic, "slim": slim, "corners": corners, "pull-out": corners}


# --- Build ------------------------------------------------------------------------------
def build(names=None):
    """Makes a new, unsaved document. Other open designs are left alone."""
    app = core.Application.get()
    doc = app.documents.add(core.DocumentTypes.FusionDesignDocumentType)
    d = fusion.Design.cast(doc.products.itemByProductType("DesignProductType"))
    d.designType = fusion.DesignTypes.DirectDesignType
    if d.designIntent == fusion.DesignIntentTypes.PartDesignIntentType:
        d.designIntent = fusion.DesignIntentTypes.HybridDesignIntentType
    s = Shop(d)
    paint = _painter(app, d)
    for name in names or LOOKS:
        q = LOOKS[name]
        parts, plate = SHAPES[name](s, q)
        plate = back_cuts(s, q, plate, name)
        heads = screws(s, q, plate)
        grooves = cable_grooves(s, q, name)
        parts = [(n, s.cut(b, *(s.tm.copy(g) for g in grooves[1:])) if n in ("Rail", "Corner") else b) for n, b in parts]
        parts += halves(s, q, plate) + heads + bought(s, q, name)
        stand = pull_out_stand(s, q) if name == "pull-out" else turning_stand(s, q)
        lift = 45.0 if name == "pull-out" else 0.0
        for n, b in stand:
            parts += [(n, b), (f"Other {n} portrait", turned(s, q, b, 90)), (f"Other {n} between", turned(s, q, b, 45, lift))]
        m = core.Matrix3D.create()
        m.translation = core.Vector3D.create(q["X"] / 10, 0, 0)
        occ = d.rootComponent.occurrences.addNewComponent(m)
        occ.component.name = name
        for n, body in parts:
            b = occ.component.bRepBodies.add(body)
            b.name = n
            kind = n.replace("Other ", "").replace(" landscape", "").replace(" portrait", "").replace(" between", "")
            b.appearance = paint(COLOURS[name].get(kind) or COLOURS[""][kind])
        _photos(s, occ.component, q, paint)
        for way in ("landscape", "portrait"):
            t = occ.component.bRepBodies.add(_table(s, q, way))
            t.name, t.isLightBulbOn = f"Table {way}", False
            t.appearance = paint(COLOURS[""]["Table"])
        print(name, occ.component.bRepBodies.count, "bodies")
    s.scratch.deleteMe()
    return d


def _painter(app, d):
    base = next(a for lib in app.materialLibraries for a in lib.appearances if a.name in ("Plastic - Matte (White)", "Plastic - Matte (Gray)"))
    made = {}

    def colour(rgb):
        if rgb not in made:
            a = d.appearances.addByCopy(base, "Look %d %d %d" % rgb)
            for p in a.appearanceProperties:
                cp = core.ColorProperty.cast(p)
                if cp and not cp.isReadOnly:
                    cp.value = core.Color.create(*rgb, 255)
            made[rgb] = a
        return made[rgb]
    return colour


def _photos(s, c, q, paint):
    """A sample photo on the screen, one way up for landscape and one for portrait.

    Each has its own component. Fusion mixes up photos on two equal sheets in one component.
    """
    for way in ("landscape", "portrait"):
        o = c.occurrences.addNewComponent(core.Matrix3D.create())
        o.component.name = f"Photo {way} {c.name}"
        b = o.component.bRepBodies.add(s.box(-P.PICTURE_W / 2, P.PICTURE_W / 2, -P.PICTURE_H / 2, P.PICTURE_H / 2, -0.05, 0))
        b.name = "Photo"
        b.appearance = paint(COLOURS[""]["Picture"])
        face = min(b.faces, key=lambda f: f.centroid.z)
        inp = o.component.decals.createInput(B._neutral_copy(HERE.parent / "fusion" / f"sample-{way}.png"), [face], face.centroid)
        inp.isChainFaces = False
        m = core.Matrix3D.create()
        m.setWithCoordinateSystem(face.centroid, core.Vector3D.create(-P.PICTURE_W / 10, 0, 0),
                                  core.Vector3D.create(0, P.PICTURE_H / 10, 0), core.Vector3D.create(0, 0, -1))
        inp.transform = m
        o.component.decals.add(inp)


def _up(way):
    """Which way is up for a frame that leans back on its leg."""
    c, n = math.cos(math.radians(ST.LEAN)), math.sin(math.radians(ST.LEAN))
    return (0, c, -n) if way == "landscape" else (-c, 0, -n)


def _table(s, q, way):
    w, h = size(q)
    b = s.box(-700, 700, -8, 0, -500, 500)
    m = core.Matrix3D.create()
    m.setToRotation(math.radians(-ST.LEAN), core.Vector3D.create(1, 0, 0), core.Point3D.create(0, 0, 0))
    m.translation = core.Vector3D.create(0, -h / 20, q["FOOT_Z"] / 10)
    s.tm.transform(b, m)
    if way == "portrait":           # the side with the plug is down
        m = core.Matrix3D.create()
        m.setToRotation(math.radians(90), core.Vector3D.create(0, 0, 1), core.Point3D.create(0, 0, 0))
        m.translation = core.Vector3D.create((w - h) / 20, 0, 0)
        s.tm.transform(b, m)
    return b


# --- Pictures ---------------------------------------------------------------------------
# name: (way, looking from (right, up, towards the viewer behind the frame), distance, lens angle, leg, light)
# One lens for all, and one distance per view, so that all looks appear at the same scale.
FRONT, BACK = (-0.42, 0.20, -1), (0.50, 0.42, 1)
VIEWS = {"front": ("landscape", FRONT, 1080, 21, "landscape", 215), "portrait": ("portrait", FRONT, 1080, 21, "portrait", 215),
         "back": ("landscape", BACK, 1080, 21, "landscape", 35), "back-portrait": ("portrait", BACK, 1080, 21, "portrait", 35),
         "side": ("landscape", (1, 0.03, 0.0), 1080, 21, "landscape", 305), "side-portrait": ("portrait", (1, 0.03, 0.0), 1080, 21, "portrait", 305),
         "card": ("landscape", (0.45, 0.60, 1), 400, 21, "landscape", 35), "card-portrait": ("portrait", (-0.75, 0.55, 1), 400, 21, "portrait", 35),
         "between": ("landscape", BACK, 1080, 21, "between", 35)}


def aim(d, name, view, size_px=(1200, 900)):
    """Shows one look from one side and points the camera at it."""
    way, eye, far, lens, with_leg, _ = VIEWS[view]
    q = LOOKS[name]
    for o in d.rootComponent.occurrences:
        o.isLightBulbOn = o.component.name == name
        if o.component.name != name:
            continue
        for photo in o.component.occurrences:
            photo.isLightBulbOn = way in photo.component.name
        for b in o.component.bRepBodies:
            n = b.name
            if n.startswith("Table"):
                b.isLightBulbOn = n.endswith(way) and with_leg == way
            elif n.startswith("Cable"):
                b.isLightBulbOn = n.endswith(way)
            elif n.startswith("Other"):
                b.isLightBulbOn = n.endswith(with_leg)
            elif n.startswith(("Leg", "Disc")):
                b.isLightBulbOn = with_leg == "landscape"
    # Stand it upright in the scene, with z up. Fusion's light comes from there.
    up = _up(way)
    right = (1, 0, 0) if way == "landscape" else (0, 1, 0)
    back = (right[1] * up[2] - right[2] * up[1], right[2] * up[0] - right[0] * up[2], right[0] * up[1] - right[1] * up[0])
    m = core.Matrix3D.create()
    for i in range(3):
        m.setCell(0, i, right[i])
        m.setCell(1, i, -back[i])
        m.setCell(2, i, up[i])
    for o in d.rootComponent.occurrences:
        if o.component.name == name:
            o.transform2 = m
    n = math.sqrt(sum(v * v for v in eye))
    at = (0, -50, -8) if view.startswith("side") else (0, -12, 0)
    if view.startswith("card"):
        p = core.Point3D.create((q["BOARD"][0] + P.BOARD_USB_END + 4) / 10, (q["BOARD"][1] + P.BOARD_W / 2) / 10, q["BACK_Z"] / 10)
        p.transformBy(m)
        at = (p.x * 10, p.y * 10, p.z * 10)
    e = (eye[0], -eye[2], eye[1])
    up = (0, 0, 1)
    vp = core.Application.get().activeViewport
    cam = vp.camera
    cam.isSmoothTransition = False
    cam.cameraType = core.CameraTypes.PerspectiveCameraType
    cam.perspectiveAngle = math.radians(lens)
    cam.target = core.Point3D.create(*(v / 10 for v in at))
    cam.eye = core.Point3D.create(*((at[i] + e[i] / n * far) / 10 for i in range(3)))
    cam.upVector = core.Vector3D.create(*up)
    vp.camera = cam
    vp.refresh()
    B.adsk_events()
    return vp


def shots(folder, names=None, views=None, size_px=(1200, 900)):
    """Quick pictures straight from the screen."""
    app = core.Application.get()
    d = fusion.Design.cast(app.activeProduct)
    app.activeViewport.visualStyle = core.VisualStyles.ShadedWithVisibleEdgesOnlyVisualStyle
    grid = [q for q in core.ListControlDefinition.cast(app.userInterface.commandDefinitions.itemById(
        "ViewLayoutGridCommand").controlDefinition).listItems if q.name == "Layout Grid"][0]
    grid_before, grid.isSelected = grid.isSelected, False
    d.rootComponent.isOriginFolderLightBulbOn = False
    aim(d, next(iter(LOOKS)), "back")               # the first view of a new document is off
    for name in names or LOOKS:
        for view in views or VIEWS:
            vp = aim(d, name, view)
            opt = core.SaveImageFileOptions.create(str(pathlib.Path(folder) / f"{name}-{view}.png"))
            opt.width, opt.height = size_px
            opt.isAntiAliased, opt.isBackgroundTransparent = True, False
            vp.saveAsImageFileWithOptions(opt)
    grid.isSelected = grid_before


def render(folder, name, view, size_px=(1200, 900), quality=60, longest=50):
    """A lifelike picture, made on this computer. It always gets a file name, because without
    one Fusion would save the picture to the cloud."""
    d = fusion.Design.cast(core.Application.get().activeProduct)
    st, r, states = d.renderManager.sceneSettings, d.renderManager.rendering, fusion.LocalRenderStates
    cam = aim(d, name, view).camera
    st.backgroundSolidColor = core.Color.create(246, 245, 243, 255)
    st.isGroundDisplayed, st.lightAngle = False, math.radians(VIEWS[view][5])
    r.aspectRatio = fusion.RenderAspectRatios.CustomRenderAspectRatio
    r.resolutionWidth, r.resolutionHeight = size_px
    r.renderQuality = quality
    job, start = r.startLocalRender(str(pathlib.Path(folder) / f"{name}-{view}.png"), cam), time.time()
    while job.renderState in (states.QueuedLocalRenderState, states.ProcessingLocalRenderState):
        if time.time() - start > longest:
            raise RuntimeError(f"{name} {view} takes too long")
        B.adsk_events()
        time.sleep(0.1)
    if job.renderState != states.FinishedLocalRenderState:
        raise RuntimeError(f"{name} {view} failed")
    print(name, view, round(time.time() - start, 1), "s")


# --- Numbers ----------------------------------------------------------------------------
def _bed(b, name):
    """Side of the smallest square bed this part fits on, turned to its best angle."""
    kind = b.name.split(" (")[0]
    on_side = kind == "Leg" or (name == "classic" and kind in ("Rail", "Liner"))
    pts = [v.geometry for v in b.vertices]
    if on_side:         # the long side and the depth lie on the bed
        box = b.boundingBox
        wide = kind == "Leg" or box.maxPoint.x - box.minPoint.x < box.maxPoint.y - box.minPoint.y
        pts = [(p.y if wide else p.x, p.z) for p in pts]
    else:
        pts = [(p.x, p.y) for p in pts]
    best = 1e9
    for i in range(91):
        c, n = math.cos(math.radians(i)), math.sin(math.radians(i))
        u, v = [x * c + y * n for x, y in pts], [y * c - x * n for x, y in pts]
        best = min(best, max(max(u) - min(u), max(v) - min(v)))
    return best * 10


def numbers(d=None):
    """Plastic, time and fit on the printer. Worked out from the shapes, no slicer was used."""
    d = d or fusion.Design.cast(core.Application.get().activeProduct)
    for o in d.rootComponent.occurrences:
        name = o.component.name
        if name not in LOOKS:
            continue
        q, total, count = LOOKS[name], 0, {}
        for b in o.component.bRepBodies:
            kind = b.name.split(" (")[0]                        # Fusion numbers equal names
            if kind in COLOURS[name]:
                v, skin = b.volume, b.area * 0.1                # cm3, and a skin of 1 mm all around
                used = min(v, skin) + 0.15 * max(0, v - skin)   # 15 % filling inside
                total += used
                count[kind] = count.get(kind, 0) + 1
        worst = max(_bed(b, name) for b in o.component.bRepBodies if b.name.split(" (")[0] in COLOURS[name])
        count.pop("Liner", None)                                # printed in one piece with the rail
        total *= 1.12                                           # ribs, screw posts and catches still to come
        w, h = size(q)
        print(f"{name}: {w:.1f} x {h:.1f} x {q['FRONT'] + q['BACK_Z']:.1f} mm, parts {sum(count.values())} {count}, "
              f"screws {len(q['FRAME_SCREWS']) + 4 + (3 if 'Disc' in count else 0)}, {total:.0f} cm3, {total * 1.27:.0f} g PETG, "
              f"needs a {worst:.0f} mm bed, {total * 1000 / 11 / 3600:.1f} h on a fast printer, {total * 1000 / 4.5 / 3600:.1f} h on an older one")


def overlaps(d=None, least=1.0):
    """Looks for parts in each other's way: standing in landscape, standing in portrait, and
    with the leg at every 15 degrees in between. Prints overlaps above `least` cubic mm."""
    d, tm = d or fusion.Design.cast(core.Application.get().activeProduct), fusion.TemporaryBRepManager.get()
    s = Shop(d)
    kind = lambda n: n.split(" (")[0]               # noqa: E731
    meant = ({"Back", "Screw"}, {"Plug", "Cable landscape"}, {"Plug", "Cable portrait"}, {"Metal", "Post"})

    def compare(a_list, b_list):
        found = []
        for na, a in a_list:
            for nb, b in b_list:
                if a is b or {kind(na), kind(nb)} in meant or not a.boundingBox.intersects(b.boundingBox):
                    continue
                t = tm.copy(a)
                if not tm.booleanOperation(t, b, fusion.BooleanTypes.IntersectionBooleanType):
                    raise RuntimeError(f"could not compare {na} and {nb}")
                v = t.volume * 1000 if t.faces.count else 0
                if v > least:
                    found.append((na, nb, round(v, 1)))
        return found

    for o in d.rootComponent.occurrences:
        name = o.component.name
        if name not in LOOKS:
            continue
        q = LOOKS[name]
        # Copies from the component itself, so that it does not matter how the look stands.
        every = [(b.name, tm.copy(b)) for b in o.component.bRepBodies]
        leg = [(n, b) for n, b in every if kind(n) in ("Leg", "Disc")]
        turned_leg = [(n, b) for n, b in every if n.startswith("Other") and kind(n).endswith("portrait")]
        loose = ("Leg", "Disc", "Other", "Cable", "Table")
        fixed = [(n, b) for n, b in every if not n.startswith(loose)]
        cables = {w: [(n, b) for n, b in every if kind(n) == f"Cable {w}"] for w in ("landscape", "portrait")}
        tables = {w: [(n, b) for n, b in every if kind(n) == f"Table {w}"] for w in ("landscape", "portrait")}
        inner = [(a, b) for i, (a, b) in enumerate(fixed)]
        found = [f for i, one in enumerate(inner) for f in compare([one], inner[i + 1:])]
        print(name, "| frame itself:", found or "free")
        torn = [(n, b.lumps.count) for n, b in every if b.lumps.count != 1 and kind(n) in COLOURS[name]]
        print(name, "| printed parts in one piece:", f"NO {torn}" if torn else "yes")
        for w, stand in (("landscape", leg), ("portrait", turned_leg)):
            found = compare(stand + cables[w] + tables[w], fixed) + compare(stand, cables[w] + tables[w]) + compare(cables[w], tables[w])
            print(name, "|", w, "standing, with cable and table:", found or "free")
        card = [b for n, b in every if n == "microSD card"][0]
        found, others = [], [(n, b) for n, b in fixed if n not in ("microSD card", "Socket")] + cables["landscape"] + cables["portrait"] + leg + turned_leg
        # First 6 mm along the board, out of its slot, then straight out through the back.
        for step in [(x, 0) for x in range(0, 7)] + [(6, z) for z in range(1, 31, 2)]:
            found += compare([(f"card at {step}", s.copy(card, x=step[0], z=step[1]))], others)
        print(name, "| taking the card out, cable still in:", found or "free")
        if name != "pull-out":
            found = []
            for angle in range(0, 91, 15):
                now = [(f"{n} at {angle}", turned(s, q, b, angle)) for n, b in leg]
                found += compare(now, fixed + cables["landscape"] + cables["portrait"])
            print(name, "| turning the leg, cable still in:", found or "free")
    s.scratch.deleteMe()
