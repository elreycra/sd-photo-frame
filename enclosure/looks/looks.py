"""Three looks for the printed frame around the all-in-one unit, as simple shapes. Not for printing.

Run inside Fusion: build() makes a new document with all looks side by side, render() and
shots() take the pictures, numbers() prints size, plastic and time, overlaps() looks for parts
in each other's way. Catches, ribs and rounded edges come later.

Axes as in ../unit.py: seen from the back, x right, y up, z towards you, millimetres, zero in
the middle of the picture on the front of the glass. In portrait the -x side is down.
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


U = _module("frame_unit", HERE.parent / "unit.py")              # the bought unit
B = _module("frame_build", HERE.parent / "fusion" / "build.py")
ST = _module("frame_stand", HERE / "stand.py")                  # back, stand, and the sums behind them
SLOPE = math.tan(math.radians(ST.LEAN))
BACK_Z, (LEG_X, LEG_Y), LEG_W, REACH = ST.BACK_Z, ST.LEG_AT, ST.LEG_W, ST.REACH

# What makes each look. Millimetres. Border and depth are in stand.py.
LOOKS = {
    "classic": dict(X=0.0, FRONT=6.0, WALL=2.4),                # FRONT: how far the front stands out before the glass
    "slim": dict(X=420.0, FRONT=2.5, WALL=2.4, CORNER_R=0.0),         # CORNER_R: square, so that the rails print standing on their side
    "corners": dict(X=840.0, FRONT=4.6, WALL=2.4, OVERLAY=1.6, LEG=67.2, CORNER_R=0.0),
}
for _n, _q in LOOKS.items():
    _q["BORDER"], _q["FOOT_Z"], _q["RAIL_Z"], _ = ST.LOOKS[_n]

# How everything hangs on the six screws. A screw goes through the rails (and the back), into the unit.
TAB_T, LAP_T, FOOT_T = 3.0, 1.5, 2.5                            # at the corners the tabs of two rails lie on each other
SEAT_Z = U.POST_T + TAB_T + FOOT_T                              # the screw heads sit here
SCREW_L = 10.0                                                  # M2.5 x 10. Check the depth of the threads first
BACK_FEET = [p for p in U.POSTS if p[0] < 60]                   # the back uses four of the six
PLATE = (-114.0, 92.0, -71.2, 68.8)                             # outline of the back, x1, x2, y1, y2
PLATE_T, SKIN = 2.0, 1.6                                        # back, and the walls around the board
HUB_D = 58.0                                                    # round end of the leg
COLOURS = {
    "classic": {"Rail": (126, 78, 48), "Liner": (240, 234, 220), "Back": (112, 72, 46), "Leg": (126, 78, 48), "Cap": (126, 78, 48)},
    "slim": {"Rail": (84, 90, 98), "Back": (104, 111, 120), "Leg": (84, 90, 98), "Cap": (84, 90, 98)},
    "corners": {"Rail": (236, 233, 226), "Corner": (200, 84, 48), "Back": (236, 233, 226), "Leg": (200, 84, 48), "Cap": (200, 84, 48)},
    "": {"Unit": (46, 46, 49), "Post": (70, 70, 74), "Screw": (170, 172, 176), "Circuit board": (196, 132, 40), "Part": (40, 40, 42), "Socket": (200, 202, 206),
         "USB": (200, 202, 206), "microSD card": (40, 90, 190), "Plug": (30, 30, 32), "Cable": (30, 30, 32), "Picture": (240, 240, 240), "Table": (222, 216, 208)},
}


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
    return U.WINDOW_W + 2 * q["BORDER"], U.WINDOW_H + 2 * q["BORDER"]


# --- Bought parts ---------------------------------------------------------------------
def bought(s, name):
    """The unit without its own back cover, the card, and the power cable."""
    ux, uy = U.UNIT_AT
    bx, by = U.BOX_AT
    shell = s.move(s.rounded(U.UNIT_W, U.UNIT_H, U.UNIT_R, 0, U.PLATE_T), x=ux, y=uy)
    out = [("Unit", shell), *[("Post", s.rod((x, y, U.PLATE_T), (x, y, U.POST_T), U.POST_D)) for x, y in U.POSTS],
           ("Circuit board", s.box(bx - U.BOARD_W / 2, bx + U.BOARD_W / 2, by - U.BOARD_H / 2, by + U.BOARD_H / 2, U.BOARD_Z - U.BOARD_T, U.BOARD_Z)),
           *[("Part", s.box(x - w / 2, x + w / 2, y - h / 2, y + h / 2, U.BOARD_Z, top)) for x, y, w, h, top in U.PARTS]]
    socket = s.box(U.CARD_X - U.SOCKET_W / 2, U.CARD_X + U.SOCKET_W / 2, U.CARD_Y, U.CARD_Y + U.SOCKET_L, U.BOARD_Z, U.BOARD_Z + U.SOCKET_T)
    out += [("Socket", socket), ("microSD card", card(s))]
    for y in U.USB_Y:
        out.append(("USB", s.box(U.USB_X, U.USB_X + 7.5, y - 4.5, y + 4.5, U.USB_Z - 1.6, U.USB_Z + 1.6)))
    y = U.USB_Y[U.USB_USED]
    out.append(("Plug", s.box(U.USB_X - U.PLUG_L, U.USB_X, y - U.PLUG_W / 2, y + U.PLUG_W / 2, U.USB_Z - U.PLUG_T / 2, U.USB_Z + U.PLUG_T / 2)))
    for way in ("landscape", "portrait"):
        out.append((f"Cable {way}", s.tube(ST.cable_path(name, way), U.CABLE_D)))
    out.append(("Cable wall", s.tube(wall_path(LOOKS[name]), U.CABLE_D)))
    return out


def card(s):
    y = U.CARD_Y - U.CARD_OUT
    return s.box(U.CARD_X - U.CARD_W / 2, U.CARD_X + U.CARD_W / 2, y, y + U.CARD_L, U.CARD_Z - U.CARD_T / 2, U.CARD_Z + U.CARD_T / 2)


def wall_path(q):
    """On a wall the cable turns down beside the back and leaves between the rail and the wall."""
    c, down = ST.cable(), -size(q)[1] / 2 - 25
    z = BACK_Z - U.CABLE_D / 2 - 0.4
    p = [(c["end"], c["y"], c["z"]), (c["end"] - 24, c["y"], c["z"]), (-119.0, c["y"] - 8, z), (-119.0, c["y"] - 42, z)]
    pts = []
    for i in range(15):
        t = i / 14
        f = ((1 - t) ** 3, 3 * t * (1 - t) ** 2, 3 * t * t * (1 - t), t ** 3)
        pts.append(tuple(sum(f[j] * p[j][n] for j in range(4)) for n in range(3)))
    wall_path.tightest = min(ST._radius(*pts[i:i + 3]) for i in range(13))
    return pts + [(-119.0, down, z)]


# --- Rails ------------------------------------------------------------------------------
def four(s, make, w, h):
    """Bottom, top, left and right rail from one function that makes a bottom rail."""
    return [make(w, h), s.move(make(w, h), turn=180), s.move(make(h, w), turn=-90), s.move(make(h, w), turn=90)]


def mitre(s, w, h, b, gap=0.12):
    """The area of a bottom rail with 45 degree ends."""
    return s.prism([(-w / 2 + gap, -h / 2), (w / 2 - gap, -h / 2), (w / 2 - b - gap - 5, -h / 2 + b + 5), (-w / 2 + b + gap + 5, -h / 2 + b + 5)], -30, 60)


def wall_lines(y, q, first, wall):
    """Outer and inner line of a sloping wall, in the cross-section of a rail."""
    f, z = q["FOOT_Z"], q["RAIL_Z"]
    return [(y(first + (z - f) * SLOPE), z), (y(first), f)], [(y(first + wall - f * SLOPE), 0), (y(first + wall + (z - f) * SLOPE), z)]


def tabs(s, q, rails, corners=None):
    """Arms from the rails to the six posts of the unit. They clamp the unit against the front."""
    w, h = size(q)
    z0, zm, z1 = U.POST_T, U.POST_T + LAP_T, U.POST_T + TAB_T
    inside = (z0 - q["FOOT_Z"]) * SLOPE + q["WALL"] - 1 + q.get("OVERLAY", 0)    # starts inside the wall
    hole = lambda x, y: s.rod((x, y, 0), (x, y, 40), 2.9)       # noqa: E731
    for x, y in U.POSTS:
        sx, sy = (1 if x > 60 else -1 if x < -60 else 0), (1 if y > 0 else -1)
        rail, side = rails[1 if sy > 0 else 0], rails[3 if sx > 0 else 2]
        edge, over = sy * (h / 2 - inside), y - sy * 5.5
        boss = s.rod((x, y, z1), (x, y, SEAT_Z), 11)            # where the back has no foot, so that all screws are equal
        if sx == 0:
            s.cut(s.join(rail, s.box(x - 7, x + 7, *sorted((edge, over)), z0, z1)), hole(x, y))
        elif corners:
            c = corners[(sx, sy)]
            a, b = sorted((sx * 118.0, sx * (w / 2 - q["BORDER"] + 0.2)))
            s.join(c, s.box(a, b, *sorted((edge, y)), z0, z1), s.rod((x, y, z0), (x, y, z1), 13))
            if sx > 0:
                s.join(c, boss)
            s.cut(c, hole(x, y))
        else:
            s.join(rail, s.box(x - 7, x + 7, *sorted((edge, y + sy * 7.7)), z0, z1), s.box(x - 7, x + 7, *sorted((edge, over)), z0, zm - 0.05))
            s.join(side, s.box(*sorted((sx * (w / 2 - inside), x + sx * 7.7)), y - 7, y + 7, z0, z1), s.box(*sorted((sx * (w / 2 - inside), x - sx * 5.5)), y - 7, y + 7, zm + 0.05, z1))
            if sx > 0:
                s.join(side, boss)
            s.cut(rail, hole(x, y))
            s.cut(side, hole(x, y))


def classic(s, q):
    w, h = size(q)
    b, seam, k = q["BORDER"], 20.0, q["FRONT"] / 7.0      # seam: the light inner part starts here. A change of filament while printing

    def rail(w, h, liner):
        y = lambda v: v - h / 2          # noqa: E731
        if liner:
            p = [(y(seam), -3.0 * k), (y(b - 1.8), -3.0 * k), (y(b), -1.2), (y(b), 0), (y(seam), 0)]
        else:
            outer, inner = wall_lines(y, q, 0, q["WALL"])
            p = outer + [(y(0), -4.5 * k), ("arc", (y(0.75), -6.25 * k), (y(2.5), -7.0 * k)), (y(9), -7.0 * k), (y(9), -6.2 * k),
                         ("arc", (y(13), -4.35 * k), (y(seam - 1.5), -3.7 * k)), (y(seam), -3.7 * k), (y(seam), 0)] + inner
        return s.common(s.prism(p, -w / 2, w / 2, "x"), mitre(s, w, h, b))

    rails = four(s, lambda a, c: rail(a, c, False), w, h)
    tabs(s, q, rails)
    return [("Rail", r) for r in rails] + [("Liner", r) for r in four(s, lambda a, c: rail(a, c, True), w, h)]


def slim(s, q):
    w, h = size(q)
    b = q["BORDER"]

    def rail(w, h):
        y = lambda v: v - h / 2          # noqa: E731
        outer, inner = wall_lines(y, q, 0, q["WALL"])
        p = outer + [(y(1.0), -2.5), (y(b - 1.3), -2.5), (y(b), -1.2), (y(b), 0)] + inner
        return s.common(s.prism(p, -w / 2, w / 2, "x"), mitre(s, w, h, b))

    whole = s.sloped(w, h, q["CORNER_R"], q["FOOT_Z"], q["RAIL_Z"])
    rails = [s.common(r, whole) for r in four(s, rail, w, h)]
    tabs(s, q, rails)
    return [("Rail", r) for r in rails]


def corners(s, q):
    w, h = size(q)
    b, z, o, g, f = q["BORDER"], q["RAIL_Z"], q["OVERLAY"], q["LEG"], q["FOOT_Z"]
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
    rails = four(s, rail, w, h)
    at = {(-1, -1): s.copy(one), (1, 1): s.copy(one, turn=180), (1, -1): s.copy(two), (-1, 1): s.copy(two, turn=180)}
    tabs(s, q, rails, at)
    return [("Rail", k) for k in rails] + [("Corner", c) for c in at.values()]


SHAPES = {"classic": classic, "slim": slim, "corners": corners}


# --- Back and stand, the same for every look --------------------------------------------------
def sector(s, middle, width, r, z1, z2):
    """A slice of a round plate around the middle of the stand. Angles in degrees."""
    a, b = math.radians(middle - width / 2), math.radians(middle + width / 2)
    far = 2 * r
    wedge = s.prism([(0, 0), (far * math.cos(a), far * math.sin(a)), (far * math.cos(b), far * math.sin(b))], z1, z2)
    return s.move(s.common(wedge, s.rod((0, 0, z1), (0, 0, z2), 2 * r)), x=LEG_X, y=LEG_Y)


def cone(s, z1, r1, z2, r2):
    p = [core.Point3D.create(LEG_X / 10, LEG_Y / 10, z / 10) for z in (z1, z2)]
    return s.tm.createCylinderOrCone(p[0], r1 / 10, p[1], r2 / 10)


CLAWS = [(90, 44), (205, 30), (325, 30)]        # three claws hold the leg. One is wider, so it only goes in one way
PUT_IN = 225                                    # and that way is not used when standing


def back(s):
    """One part. Closes the board in, carries the leg, and leaves card and USB-C free."""
    x1, x2, y1, y2 = PLATE
    z, low = BACK_Z, BACK_Z - PLATE_T
    bx, by = U.BOX_AT
    plate = s.move(s.rounded(x2 - x1, y2 - y1, 8, low, z), x=(x1 + x2) / 2, y=(y1 + y2) / 2)
    # Walls around the board, just outside the unit's own cover, so it fits with that cover on too.
    hw, hh = U.BOX_W / 2 + 0.4, U.BOX_H / 2 + 0.4
    ring = s.cut(s.box(bx - hw - SKIN, bx + hw + SKIN, by - hh - SKIN, by + hh + SKIN, U.PLATE_T + 0.2, low + 0.5), s.box(bx - hw, bx + hw, by - hh, by + hh, 0, 60))
    s.join(plate, ring)
    for x, y in BACK_FEET:
        s.join(plate, s.rod((x, y, U.POST_T + TAB_T), (x, y, low + 0.5), 10.5))
    # Place for a finger at the card, closed off from the board. Only the card looks out.
    cx, face, half = U.CARD_X, U.CARD_Y - 0.6, 13.5
    s.cut(plate, s.box(cx - half, cx + half, y1 - 1, face - 1, 0, z + 1))
    s.join(plate, s.box(cx - half - SKIN, cx + half + SKIN, face - 1.3, face, U.BOARD_Z - 1.2, z),
           *[s.box(*sorted((cx + k * half, cx + k * (half + SKIN))), by - hh - SKIN, face, U.PLATE_T + 0.2, z) for k in (-1, 1)])
    s.cut(plate, s.box(cx - 6.3, cx + 6.3, face - 3, face + 1, U.CARD_Z - 1.1, U.CARD_Z + 1.1), s.rod((cx, face - 3, U.CARD_Z), (cx, face + 1, U.CARD_Z), 10))
    # Plugs: a slot in the wall, and an opening beside it for the hand.
    ya, yb = min(U.USB_Y) - 7, max(U.USB_Y) + 7
    s.cut(plate, s.box(bx - hw - 3, bx - hw + 1, ya, yb, U.USB_Z - 4, U.USB_Z + 4), s.box(x1 - 1, bx - hw - SKIN, ya - 5, yb + 5, 0, z + 1))
    # Leg, screws, keyholes.
    s.cut(plate, cone(s, low - 0.1, HUB_D / 2 - 0.1, z, HUB_D / 2 + PLATE_T), s.rod((LEG_X, LEG_Y, z - 0.01), (LEG_X, LEG_Y, z + 1), HUB_D + 2 * PLATE_T),
          *[sector(s, m - PUT_IN, w + 3, HUB_D / 2 + 3.4, low - 1, z + 1) for m, w in CLAWS],
          s.rod((LEG_X, LEG_Y, low - 2.2), (LEG_X, LEG_Y, low), HUB_D + 8))           # the claws pass over the wall here
    for x, y in BACK_FEET:
        s.cut(plate, s.rod((x, y, SEAT_Z), (x, y, z + 1), 5.6), s.rod((x, y, 0), (x, y, z), 2.9))
    for x, y, dx, dy in ((0, 55, 0, 7), (79, 0, 7, 0)):
        s.cut(plate, s.rod((x, y, low - 1), (x, y, z + 1), 8.5), s.rod((x + dx, y + dy, low - 1), (x + dx, y + dy, z + 1), 4.2),
              s.box(min(x - 2.1 * (dy > 0), x), x + dx + 2.1 * (dy > 0), min(y - 2.1 * (dx > 0), y), y + dy + 2.1 * (dx > 0), low - 1, z + 1))
    # Air: through the back, and through the walls into the gap behind the rails. That gap stays open on a wall.
    air = [s.box(x - 1.5, x + 1.5, by + a, by + b, low - 1, z + 1) for x in range(18, 67, 8) for a, b in ((-40, -4), (4, 40))]
    air += [s.box(x - 1.5, x + 1.5, by - 40, by - 18, low - 1, z + 1) for x in range(-64, -24, 8)]
    air += [s.box(x - 1.5, x + 1.5, by + k * hh - 3, by + k * hh + 3, 12, 21) for x in range(-62, 67, 8) for k in (-1, 1) if k > 0 or abs(x - cx) > half + 5]
    return s.cut(plate, *air)


def foot_of(q, out):
    """How high up the frame the table is, at this distance behind the front of the glass."""
    return -size(q)[1] / 2 + (out - q["FOOT_Z"]) * SLOPE


def hub(s):
    """Round end of the leg. Its claws hold it behind the back, its cone keeps it in the middle."""
    z, low, r = BACK_Z, BACK_Z - PLATE_T, HUB_D / 2 - 0.3
    b = cone(s, low - 1.7, r, low, r)
    s.join(b, cone(s, low, r, z + 2, r + PLATE_T + 2), *[sector(s, m, w, HUB_D / 2 + 3, low - 1.7, low - 0.2) for m, w in CLAWS])
    return b


def leg(s, q):
    """One part. Prints standing on its round end, no slope is flatter than 45 degrees."""
    a, z, r = LEG_Y, BACK_Z + 1.5, LEG_W / 2
    far = BACK_Z + REACH
    side = [(a + 12, z), (a - 4, z + 3), (foot_of(q, far), far), (foot_of(q, far - 7), far - 7), (a - r - 4, z + 0.5), (a - r - 4, z)]
    return s.join(hub(s), s.prism(side, LEG_X - r, LEG_X + r, "x"))


def cap(s):
    """Closes the hole when the frame hangs on a wall. Only needed then."""
    return s.common(hub(s), s.box(-300, 300, -300, 300, 0, BACK_Z))


def turned(s, body, angle):
    """A copy, turned around the middle of the stand. 0 is landscape, 90 is portrait."""
    b = s.copy(body, x=-LEG_X, y=-LEG_Y)
    return s.move(s.move(b, turn=-angle), x=LEG_X, y=LEG_Y)


def screws(s):
    """M2.5, all the same length."""
    out = []
    for x, y in U.POSTS:
        head = s.rod((x, y, SEAT_Z), (x, y, SEAT_Z + 1.7), 4.6)
        s.cut(head, s.box(x - 1.4, x + 1.4, y - 0.35, y + 0.35, SEAT_Z + 0.9, SEAT_Z + 2), s.box(x - 0.35, x + 0.35, y - 1.4, y + 1.4, SEAT_Z + 0.9, SEAT_Z + 2))
        out.append(("Screw", s.join(head, s.rod((x, y, SEAT_Z - SCREW_L), (x, y, SEAT_Z + 0.2), U.SCREW_D))))
    return out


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
        one = leg(s, q)
        parts = SHAPES[name](s, q) + [("Back", back(s))] + screws(s) + bought(s, name)
        parts += [("Leg", one), ("Other Leg portrait", turned(s, one, 90)), ("Other Leg between", turned(s, one, 45)), ("Other Cap wall", cap(s)),
                  ("Other microSD card out", s.move(card(s), y=-10))]
        m = core.Matrix3D.create()
        m.translation = core.Vector3D.create(q["X"] / 10, 0, 0)
        occ = d.rootComponent.occurrences.addNewComponent(m)
        occ.component.name = name
        for n, body in parts:
            b = occ.component.bRepBodies.add(body)
            b.name = n
            kind = n.replace("Other ", "").replace(" landscape", "").replace(" portrait", "").replace(" between", "").replace(" wall", "").replace(" out", "")
            b.appearance = paint(COLOURS[name].get(kind) or COLOURS[""][kind])
        _photos(s, occ.component, paint)
        for way in ("landscape", "portrait"):
            t = occ.component.bRepBodies.add(_table(s, q, way))
            t.name, t.isLightBulbOn = f"Table {way}", False
            t.appearance = paint(COLOURS[""]["Table"])
        print(name, occ.component.bRepBodies.count, "bodies, cable on a wall bends at", round(wall_path.tightest), "mm")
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


def _photos(s, c, paint):
    """A sample photo on the screen, one way up for landscape and one for portrait.

    Each has its own component. Fusion mixes up photos on two equal sheets in one component.
    """
    for way, k in (("landscape", 1), ("portrait", -1)):
        o = c.occurrences.addNewComponent(core.Matrix3D.create())
        o.component.name = f"Photo {way} {c.name}"
        b = o.component.bRepBodies.add(s.box(-U.PICTURE_W / 2, U.PICTURE_W / 2, -U.PICTURE_H / 2, U.PICTURE_H / 2, -0.05, 0))
        b.name = "Photo"
        b.appearance = paint(COLOURS[""]["Picture"])
        face = min(b.faces, key=lambda f: f.centroid.z)
        inp = o.component.decals.createInput(B._neutral_copy(HERE.parent / "fusion" / f"sample-{way}.png"), [face], face.centroid)
        inp.isChainFaces = False
        m = core.Matrix3D.create()
        m.setWithCoordinateSystem(face.centroid, core.Vector3D.create(-k * U.PICTURE_W / 10, 0, 0),
                                  core.Vector3D.create(0, k * U.PICTURE_H / 10, 0), core.Vector3D.create(0, 0, -1))
        inp.transform = m
        o.component.decals.add(inp)


def _up(way):
    """Which way is up for a frame that leans back on its leg."""
    c, n = math.cos(math.radians(ST.LEAN)), math.sin(math.radians(ST.LEAN))
    return (0, c, -n) if way == "landscape" else (c, 0, -n)


def _table(s, q, way):
    w, h = size(q)
    b = s.box(-700, 700, -8, 0, -500, 500)
    m = core.Matrix3D.create()
    m.setToRotation(math.radians(-ST.LEAN), core.Vector3D.create(1, 0, 0), core.Point3D.create(0, 0, 0))
    m.translation = core.Vector3D.create(0, -h / 20, q["FOOT_Z"] / 10)
    s.tm.transform(b, m)
    if way == "portrait":           # the side with the plug is down
        m = core.Matrix3D.create()
        m.setToRotation(math.radians(-90), core.Vector3D.create(0, 0, 1), core.Point3D.create(0, 0, 0))
        m.translation = core.Vector3D.create(-(w - h) / 20, 0, 0)
        s.tm.transform(b, m)
    return b


# --- Pictures ---------------------------------------------------------------------------
# name: (way, looking from (right, up, towards the viewer behind the frame), distance, lens angle, leg, light)
# One lens for all, and one distance per view, so that all looks appear at the same scale.
FRONT, BACK = (-0.42, 0.20, -1), (0.50, 0.42, 1)
VIEWS = {"front": ("landscape", FRONT, 1080, 21, "landscape", 215), "portrait": ("portrait", FRONT, 1080, 21, "portrait", 215),
         "back": ("landscape", BACK, 1080, 21, "landscape", 35), "back-portrait": ("portrait", BACK, 1080, 21, "portrait", 35),
         "side": ("landscape", (1, 0.03, 0.0), 1080, 21, "landscape", 305), "side-portrait": ("portrait", (1, 0.03, 0.0), 1080, 21, "portrait", 305),
         "card": ("landscape", (0.95, 0.06, 0.95), 400, 21, "landscape", 35), "card-portrait": ("portrait", (0.70, 0.55, 1), 400, 21, "portrait", 35),
         "between": ("landscape", BACK, 1080, 21, "between", 35), "wall": ("landscape", BACK, 1080, 21, "wall", 35)}


def aim(d, name, view, size_px=(1200, 900)):
    """Shows one look from one side and points the camera at it."""
    way, eye, far, lens, with_leg, _ = VIEWS[view]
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
                b.isLightBulbOn = n.endswith("wall" if with_leg == "wall" else way)
            elif "microSD card" in n:                       # close-ups show the card half out
                b.isLightBulbOn = n.startswith("Other") == view.startswith("card")
            elif n.startswith("Other"):
                b.isLightBulbOn = n.endswith(with_leg)
            elif n.startswith("Leg"):
                b.isLightBulbOn = with_leg == "landscape"
    # Stand it upright in the scene, with z up. Fusion's light comes from there.
    up = _up(way)
    right = (1, 0, 0) if way == "landscape" else (0, -1, 0)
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
        p = core.Point3D.create((U.CARD_X - 12) / 10, (U.CARD_Y + 6) / 10, BACK_Z / 10)
        p.transformBy(m)
        at = (p.x * 10, p.y * 10, p.z * 10)
    e = (eye[0], -eye[2], eye[1])
    vp = core.Application.get().activeViewport
    cam = vp.camera
    cam.isSmoothTransition = False
    cam.cameraType = core.CameraTypes.PerspectiveCameraType
    cam.perspectiveAngle = math.radians(lens)
    cam.target = core.Point3D.create(*(v / 10 for v in at))
    cam.eye = core.Point3D.create(*((at[i] + e[i] / n * far) / 10 for i in range(3)))
    cam.upVector = core.Vector3D.create(0, 0, 1)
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
def _bed(b):
    """Side of the smallest square bed this part fits on, turned to its best angle."""
    kind = b.name.split(" (")[0]
    pts = [v.geometry for v in b.vertices]
    if kind in ("Rail", "Liner", "Corner"):         # these print standing on their outer side
        box = b.boundingBox
        tall = box.maxPoint.x - box.minPoint.x < box.maxPoint.y - box.minPoint.y
        pts = [(p.y if tall else p.x, p.z) for p in pts]
    else:                                           # the back lies down, the leg stands on its round end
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
        q, total, count, beds = LOOKS[name], 0, {}, {}
        for b in o.component.bRepBodies:
            kind = b.name.split(" (")[0]                        # Fusion numbers equal names
            if kind in COLOURS[name]:
                v, skin = b.volume, b.area * 0.1                # cm3, and a skin of 1 mm all around
                used = min(v, skin) + 0.15 * max(0, v - skin)   # 15 % filling inside
                total += used
                count[kind] = count.get(kind, 0) + 1
                beds[kind] = max(beds.get(kind, 0), round(_bed(b)))
        count.pop("Liner", None)                                # printed in one piece with the rail
        total *= 1.08                                           # ribs and catches still to come
        w, h = size(q)
        print(f"{name}: {w:.1f} x {h:.1f} x {q['FRONT'] + BACK_Z:.1f} mm, parts {sum(count.values())} {count}, screws {len(U.POSTS)}, "
              f"{total:.0f} cm3, {total * 1.27:.0f} g PETG, beds {beds}, "
              f"{total * 1000 / 11 / 3600:.1f} h on a fast printer, {total * 1000 / 4.5 / 3600:.1f} h on an older one")


def overlaps(d=None, least=1.0):
    """Looks for parts in each other's way: standing both ways up, on a wall, while the leg turns
    and while a finger takes the card out. Prints overlaps above `least` cubic mm."""
    d, tm = d or fusion.Design.cast(core.Application.get().activeProduct), fusion.TemporaryBRepManager.get()
    s = Shop(d)
    kind = lambda n: n.split(" (")[0]               # noqa: E731
    meant = ({"Post", "Screw"}, {"Unit", "Screw"}, {"Plug", "Cable landscape"}, {"Plug", "Cable portrait"}, {"Plug", "Cable wall"},
             {"Socket", "microSD card"})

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
        # Copies from the component itself, so that it does not matter how the look stands.
        every = [(b.name, tm.copy(b)) for b in o.component.bRepBodies]
        pick = lambda *names: [(n, b) for n, b in every if kind(n) in names]       # noqa: E731
        fixed = [(n, b) for n, b in every if not n.startswith(("Leg", "Other", "Cable", "Table"))]
        found = [f for i, one in enumerate(fixed) for f in compare([one], fixed[i + 1:])]
        print(name, "| frame itself:", found or "free")
        torn = [(n, b.lumps.count) for n, b in every if b.lumps.count != 1 and kind(n).replace("Other ", "").split(" ")[0] in COLOURS[name]]
        print(name, "| printed parts in one piece:", f"NO {torn}" if torn else "yes")
        q = LOOKS[name]
        out = s.sloped(*size(q), 0, q["FOOT_Z"], q["RAIL_Z"])
        poke = [(n, round(v.volume * 1000, 1)) for n, v in ((n, s.cut(tm.copy(b), s.tm.copy(out), s.box(-300, 300, -300, 300, q["RAIL_Z"], 60)))
                                                            for n, b in pick("Rail", "Corner")) if v.faces.count and v.volume * 1000 > least]
        print(name, "| rails stay inside the outline of the frame:", f"NO {poke}" if poke else "yes")
        for way, stand in (("landscape", pick("Leg")), ("portrait", pick("Other Leg portrait"))):
            c, t = pick(f"Cable {way}"), pick(f"Table {way}")
            found = compare(stand + c + t, fixed) + compare(stand, c + t) + compare(c, t)
            print(name, "|", way, "standing, with cable and table:", found or "free")
            # The card goes 16 mm down out of its slot, then out towards you. A finger is 16 mm wide and 14 mm thick.
            others = [(n, b) for n, b in fixed if kind(n) not in ("microSD card", "Socket")] + c + t + stand
            found = []
            for step in [(y, 0) for y in range(0, 17, 2)] + [(16, z) for z in range(2, 41, 3)]:
                found += compare([(f"card at {step}", s.move(card(s), y=-step[0], z=step[1]))], others)
            tip = U.CARD_Y - 0.6 - 1.3 - 0.4
            found += compare([("finger", s.box(U.CARD_X - 8, U.CARD_X + 8, tip - 14, tip, U.CARD_Z - 2, BACK_Z + 45))], others)
            print(name, "|", way, "taking the card out with a finger, cable still in:", found or "free")
        print(name, "| on a wall, with cable and cap:", compare(pick("Cable wall", "Other Cap wall"), fixed) or "free")
        found = []
        for angle in range(0, 91, 15):
            now = [(f"{n} at {angle}", turned(s, b, angle)) for n, b in pick("Leg")]
            found += compare(now, fixed + pick("Cable landscape") + pick("Cable portrait"))
        print(name, "| turning the leg, cable still in:", found or "free")
    s.scratch.deleteMe()
