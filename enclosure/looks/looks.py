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

# What makes each look. Millimetres.
LOOKS = {
    "classic": dict(
        BORDER=32.0,        # from the picture to the outside
        FRONT=7.0,          # how far the front stands out before the glass
        BACK_Z=17.0,        # back of the frame, behind the front of the glass
        WALL=2.4, SPLIT_X=-24.0, BOARD=(-10.0, -95.6, 8.0), X=0.0,
        FRAME_SCREWS=[(x, y) for y in (91.7,) for x in (-118, -42, 34, 118)]
        + [(x, -91.7) for x in (-118, -42, -16, 118)] + [(x, y) for x in (-132.3, 132.3) for y in (-35, 35)]),
    "slim": dict(
        BORDER=18.8, FRONT=2.5, BACK_Z=20.3, EDGE_Z=8.5,   # EDGE_Z: the straight edge ends here
        WALL=2.5, SPLIT_X=50.0, BOARD=(-113.5, -62.0, 12.3), X=420.0, CORNER_R=9.0,
        FRAME_SCREWS=[(x, y) for y in (80, -80) for x in (-105, 36, 64, 105)] + [(x, y) for x in (-121.6, 121.6) for y in (-45, 45)]),
    "corners": dict(
        BORDER=34.0, FRONT=4.6, BACK_Z=17.0, OVERLAY=1.6, LEG=67.2, CORNER_R=9.0,
        WALL=2.4, SPLIT_X=-24.0, BOARD=(-10.0, -95.6, 8.0), X=840.0,
        FRAME_SCREWS=[(sx * (141.3 - a), sy * (100.7 - b)) for sx in (-1, 1) for sy in (-1, 1) for a, b in ((25, 9), (9, 25))]
        + [(-60, 91.7), (40, 91.7), (-60, -91.7), (-16, -91.7), (-132.3, 0), (132.3, 0)]),
}
LEAN = 12.0             # degrees that a standing frame leans back
REACH = 72.0            # how far the leg stands behind the frame
LEG_AT = (P.WINDOW_W - P.WINDOW_H) / 4      # same distance to the table in landscape and portrait
LEG_W = 40.0            # the whole leg is this wide, so it prints lying on its side
SCREW_L = 8.0           # M2.5 x 8 everywhere
COLOURS = {
    "classic": {"Rail": (126, 78, 48), "Liner": (240, 234, 220), "Back": (112, 72, 46), "Leg": (126, 78, 48)},
    "slim": {"Rail": (84, 90, 98), "Back": (104, 111, 120), "Leg": (84, 90, 98)},
    "corners": {"Rail": (236, 233, 226), "Corner": (200, 84, 48), "Back": (236, 233, 226), "Leg": (200, 84, 48)},
    "": {"Glass": (10, 10, 12), "Metal": (190, 194, 198), "Screw": (170, 172, 176), "Circuit board": (30, 110, 70), "Socket": (200, 202, 206),
         "microSD card": (40, 90, 190), "Plug": (30, 30, 32), "Cable": (30, 30, 32), "Picture": (240, 240, 240), "Table": (222, 216, 208)},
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


def size(q):
    return WIN_W + 2 * q["BORDER"], WIN_H + 2 * q["BORDER"]


# --- Parts that all looks share -------------------------------------------------------
def bought(s, q, name):
    """Screen, board, card, plug and cable."""
    w, h = size(q)
    bx, by, bz = q["BOARD"]
    out = [("Glass", s.box(-P.SCREEN_W / 2, P.SCREEN_W / 2, -P.SCREEN_H / 2, P.SCREEN_H / 2, 0, P.SCREEN_GLASS_T)),
           ("Metal", s.box(*P.SCREEN_METAL_X, -P.SCREEN_METAL_H / 2, P.SCREEN_METAL_H / 2, P.SCREEN_GLASS_T, P.SCREEN_BODY_T)),
           ("Circuit board", s.box(bx, bx + P.BOARD_L, by, by + P.BOARD_W, bz, bz + P.BOARD_PCB_T))]
    back, mid = bz + P.BOARD_PCB_T, by + P.BOARD_W / 2
    mouth = bx + P.CARD_MOUTH_Y
    out += [("Socket", s.box(mouth - 12, mouth, mid - 6, mid + 6, back, back + P.CARD_SLOT_T)),
            ("microSD card", s.box(mouth, mouth + P.CARD_L - P.CARD_INSERTED, mid - 5.5, mid + 5.5, back + 0.8, back + 1.8))]
    usb, uz = bx + P.BOARD_USB_END, bz - P.BOARD_USB_Z
    out.append(("Plug", s.box(usb, usb + 24, mid - 6, mid + 6, uz - 3.5, uz + 3.5)))
    x, z, d = usb + 32.5, q["BACK_Z"] - 3.2, 4.0
    pts = [(usb + 24, mid, uz), (x, mid - 4, z), (x, -h / 2 - 6, z)]
    cable = s.rod(pts[0], pts[1], d)
    s.join(cable, s.ball(pts[1], d), s.rod(pts[1], pts[2], d))
    out.append(("Cable", cable))
    return out


def back_cuts(s, q, plate, name):
    """Opening for card and plug, cable groove, slots, keyholes, leg socket. Returns the cut plate."""
    w, h = size(q)
    z2 = q["BACK_Z"]
    z1 = z2 - 8
    bx, by, bz = q["BOARD"]
    x1, x2 = bx + P.CARD_MOUTH_Y - 2, bx + P.BOARD_USB_END + 35.5
    y1, y2 = by - 0.3, by + P.BOARD_W + 0.3
    cuts = [s.box(x1, x2, y1, y2, z1 - 4, z2 + 1),
            s.box(x2 - 5.6, x2, -h / 2 - 1, y1 + 1, z2 - 6, z2 + 1)]
    a = LEG_AT
    slim = name == "slim"
    for row in (1, -1):
        for i in range(-13, 15):
            x = i * 8.0
            if abs(x - q["SPLIT_X"]) < 5 or abs(x) > (104 if slim else 110):
                continue
            if row > 0 and a - LEG_W / 2 - 5 < x < a + LEG_W / 2 + 5:
                continue
            if slim and row < 0 and x < 4:
                if x < x1 - 6:
                    cuts.append(s.box(x - 1.5, x + 1.5, by + 1, by + P.BOARD_W - 1, z1, z2 + 1))
                continue
            cuts.append(s.box(x - 1.5, x + 1.5, row * 44 - 18, row * 44 + 18, z1, z2 + 1))
    if not slim:        # air for the main chip
        for i in range(5):
            x = bx + 10 + 8 * i
            cuts.append(s.box(x - 1.5, x + 1.5, by + 3, by + P.BOARD_W - 3, z1, z2 + 1))
    top = h / 2 - (22 if slim else 28)
    cuts += [s.rod((0, top - 8, z1), (0, top - 8, z2 + 1), 8.5), s.box(-2.1, 2.1, top - 8, top, z1, z2 + 1), s.rod((0, top, z1), (0, top, z2 + 1), 4.2)]
    side = -(w / 2 - (22 if slim else 24))
    cuts += [s.rod((side + 8, 0, z1), (side + 8, 0, z2 + 1), 8.5), s.box(side, side + 8, -2.1, 2.1, z1, z2 + 1), s.rod((side, 0, z1), (side, 0, z2 + 1), 4.2)]
    s.cut(plate, *cuts)
    # The socket goes right through and narrows at 45 degrees, so it prints without supports.
    r = LEG_W / 2
    s.join(plate, s.box(a - r - 2, a + r + 2, a - r - 2, a + r + 2, z2 - 4, z2))
    return s.cut(plate, plug(s, a, r + 0.2, z2 + 1, 5.5, 1))


def plug(s, a, r, z, deep, straight=0):
    """A square plug that gets 1 mm narrower for every mm of depth."""
    k = deep - straight
    side = [(a - r, z), (a + r, z), (a + r, z - straight), (a + r - k, z - deep), (a - r + k, z - deep), (a - r, z - straight)]
    return s.common(s.prism(side, a - r, a + r, "x"), s.prism(side, a - r, a + r, "y"))


def screws(s, q, plate):
    """Holes for the screw heads in the plate, and the heads."""
    posts = [(x, y) for x, y in P.SCREEN_CORNER_POSTS]
    heads = []
    for x, y in q["FRAME_SCREWS"] + posts:
        top = q["BACK_Z"]
        if "EDGE_Z" in q:       # on the sloping edge the back is lower
            w, h = size(q)
            top = min(top, q["EDGE_Z"] + min(w / 2 - abs(x), h / 2 - abs(y)) - 2.4)     # sunk, also on the low side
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


def leg(s, q):
    """Plugs into the square socket. Turned a quarter for portrait, taken out on a wall."""
    _, h = size(q)
    a, z = LEG_AT, q["BACK_Z"]
    tip = lambda out: -h / 2 + out * math.tan(math.radians(LEAN))        # noqa: E731
    r = LEG_W / 2
    side = [(a + r, z), (a + r, z + 1.5), (a - 8, z + 1.5), (tip(REACH), z + REACH),
            (tip(REACH - 7), z + REACH - 7), (a - r, z + 1.5), (a - r, z)]
    return s.prism(side, a - r, a + r, "x"), plug(s, a, r, z, 4)


def four(s, make, w, h):
    """Bottom, top, left and right rail from one function that makes a bottom rail."""
    return [make(w, h), s.move(make(w, h), turn=180), s.move(make(h, w), turn=-90), s.move(make(h, w), turn=90)]


def mitre(s, w, h, b, gap=0.12):
    """The area of a bottom rail with 45 degree ends."""
    return s.prism([(-w / 2 + gap, -h / 2), (w / 2 - gap, -h / 2), (w / 2 - b - gap - 5, -h / 2 + b + 5), (-w / 2 + b + gap + 5, -h / 2 + b + 5)], -30, 60)


# --- The three looks --------------------------------------------------------------------
def classic(s, q):
    w, h = size(q)
    b, wall, z = q["BORDER"], q["WALL"], q["BACK_Z"]
    seam = 19.0         # the light inner part starts here. A change of filament while printing

    def rail(w, h, liner):
        y = lambda v: v - h / 2          # noqa: E731
        if liner:
            p = [(y(seam), -3.0), (y(b - 1.8), -3.0), (y(b), -1.2), (y(b), 0), (y(seam), 0)]
        else:
            p = [(y(0), z), (y(0), -4.5), ("arc", (y(0.75), -6.25), (y(2.5), -7.0)), (y(8.5), -7.0), (y(8.5), -6.2),
                 ("arc", (y(12.2), -4.35), (y(seam - 1.5), -3.7)), (y(seam), -3.7), (y(seam), 0), (y(wall), 0), (y(wall), z)]
        return s.common(s.prism(p, -w / 2, w / 2, "x"), mitre(s, w, h, b))

    out = [("Rail", r) for r in four(s, lambda a, c: rail(a, c, False), w, h)]
    out += [("Liner", r) for r in four(s, lambda a, c: rail(a, c, True), w, h)]
    plate = s.box(-w / 2 + wall + 0.3, w / 2 - wall - 0.3, -h / 2 + wall + 0.3, h / 2 - wall - 0.3, z - 2.5, z)
    return out, plate


def slim(s, q):
    w, h = size(q)
    b, wall, z, e = q["BORDER"], q["WALL"], q["BACK_Z"], q["EDGE_Z"]
    whole = s.rounded(w, h, q["CORNER_R"], -20, 60)

    def rail(w, h):
        y = lambda v: v - h / 2          # noqa: E731
        p = [(y(0), e), (y(0), -1.5), (y(1.0), -2.5), (y(b - 1.3), -2.5), (y(b), -1.2), (y(b), 0), (y(wall), 0), (y(wall), e)]
        return s.common(s.prism(p, -w / 2, w / 2, "x"), mitre(s, w, h, b))

    def shell(off):
        """The sloping back, made smaller by off."""
        hw, hh, t, d = w / 2 - off, h / 2 - off, z - off, z - e
        low = e - (1 if off else 0)
        a = s.prism([(-hh, low), (hh, low), (hh, e), (hh - d + off * 0.6, t), (-hh + d - off * 0.6, t), (-hh, e)], -w, w, "x")
        c = s.prism([(-hw, low), (hw, low), (hw, e), (hw - d + off * 0.6, t), (-hw + d - off * 0.6, t), (-hw, e)], -h, h, "y")
        return s.common(a, c)

    out = [("Rail", s.common(r, whole)) for r in four(s, rail, w, h)]
    plate = s.cut(s.common(shell(0), whole), shell(wall))
    return out, plate


def corners(s, q):
    w, h = size(q)
    b, z, o, g = q["BORDER"], q["BACK_Z"], q["OVERLAY"], q["LEG"]
    front = -q["FRONT"] + o             # front of the plain rails
    inner = o + q["WALL"]
    whole = s.rounded(w, h, q["CORNER_R"], -20, 60)

    def rail(w, h):
        y = lambda v: v - h / 2          # noqa: E731
        p = [(y(o + 0.15), z), (y(o + 0.15), front + 0.6), (y(o + 0.75), front), (y(b - 1.2), front), (y(b), front + 1.2), (y(b), 0), (y(inner), 0), (y(inner), z)]
        return s.prism(p, -w / 2 + b + 0.1, w / 2 - b - 0.1, "x")

    def corner():
        """Bottom left, seen from the back. The triangle covers the ends of both rails."""
        x, y = -w / 2, -h / 2
        c = s.prism([(x, y), (x + g, y), (x, y + g)], -q["FRONT"], front)
        s.join(c, s.box(x, x + b, y, y + b, front, 0), s.box(x, x + g, y, y + o, front, z), s.box(x, x + o, y, y + g, front, z),
               s.box(x, x + b, y, y + inner, front, z), s.box(x, x + inner, y, y + b, front, z))
        return s.common(c, whole)

    one = corner()
    m = core.Matrix3D.create()
    m.setCell(0, 0, -1)                 # mirrored for the other diagonal
    two = s.tm.copy(one)
    s.tm.transform(two, m)
    out = [("Rail", r) for r in four(s, rail, w, h)]
    out += [("Corner", c) for c in (s.copy(one), s.copy(one, turn=180), s.copy(two), s.copy(two, turn=180))]
    plate = s.common(s.box(-w / 2 + inner + 0.3, w / 2 - inner - 0.3, -h / 2 + inner + 0.3, h / 2 - inner - 0.3, z - 2.5, z), whole)
    return out, plate


SHAPES = {"classic": classic, "slim": slim, "corners": corners}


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
        bx = q["BOARD"][0] + P.BOARD_USB_END + 35.5
        _, h = size(q)
        groove = s.box(bx - 5.6, bx, -h / 2 - 1, -h / 2 + 8, q["BACK_Z"] - 6, q["BACK_Z"] + 1)
        parts = [(n, s.cut(b, s.tm.copy(groove)) if n in ("Rail", "Corner") else b) for n, b in parts]
        parts += halves(s, q, plate) + heads + bought(s, q, name)
        blade, root = leg(s, q)
        one = s.join(blade, root)
        parts.append(("Leg", one))
        m = core.Matrix3D.create()
        m.translation = core.Vector3D.create(q["X"] / 10, 0, 0)
        occ = d.rootComponent.occurrences.addNewComponent(m)
        occ.component.name = name
        for n, body in parts:
            b = occ.component.bRepBodies.add(body)
            b.name = n
            b.appearance = paint(COLOURS[name].get(n) or COLOURS[""][n])
        _photos(s, occ.component, q, paint)
        # The same leg turned a quarter, for the pictures in portrait. Not counted.
        b = occ.component.bRepBodies.add(s.copy(one, turn=90, x=2 * LEG_AT))
        b.name, b.isLightBulbOn = "Turned leg portrait", False
        b.appearance = paint(COLOURS[name]["Leg"])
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
    c, n = math.cos(math.radians(LEAN)), math.sin(math.radians(LEAN))
    return (0, c, -n) if way == "landscape" else (-c, 0, -n)


def _table(s, q, way):
    w, h = size(q)
    b = s.box(-700, 700, -8, 0, -500, 500)
    m = core.Matrix3D.create()
    m.setToRotation(math.radians(-LEAN), core.Vector3D.create(1, 0, 0), core.Point3D.create(0, 0, 0))
    m.translation = core.Vector3D.create(0, -h / 20, q["BACK_Z"] / 10)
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
VIEWS = {"front": ("landscape", (-0.42, 0.20, -1), 820, 21, True, 215), "portrait": ("portrait", (-0.42, 0.20, -1), 1050, 21, True, 215),
         "back": ("landscape", (0.50, 0.42, 1), 820, 21, True, 35), "side": ("landscape", (1, 0.03, 0.0), 820, 21, True, 305),
         "card": ("landscape", (0.22, 0.55, 1), 360, 21, True, 35)}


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
                b.isLightBulbOn = n.endswith(way) and with_leg
            elif n.startswith(("Leg", "Turned leg")):
                b.isLightBulbOn = with_leg and n.startswith("Leg" if way == "landscape" else "Turned")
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
    at = (0, -40, -8) if view == "side" else (0, -12, 0)
    if view == "card":
        p = core.Point3D.create(q["BOARD"][0] + P.BOARD_USB_END + 4, q["BOARD"][1] + P.BOARD_W / 2, q["BACK_Z"])
        p.transformBy(m)
        at = (p.x, p.y, p.z)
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
              f"screws {len(q['FRAME_SCREWS']) + 4}, {total:.0f} cm3, {total * 1.27:.0f} g PETG, "
              f"needs a {worst:.0f} mm bed, {total * 1000 / 11 / 3600:.1f} h on a fast printer, {total * 1000 / 4.5 / 3600:.1f} h on an older one")


def overlaps(d=None, least=1.0):
    """Looks for parts that are in each other's way. Prints overlaps above `least` cubic mm."""
    d, tm = d or fusion.Design.cast(core.Application.get().activeProduct), fusion.TemporaryBRepManager.get()
    for o in d.rootComponent.occurrences:
        name = o.component.name
        if name not in LOOKS:
            continue
        parts = [(b.name, b) for b in o.component.bRepBodies if not b.name.startswith(("Table", "Turned"))]
        found = []
        for i, (na, a) in enumerate(parts):
            for nb, b in parts[i + 1:]:
                if {na.split(" (")[0], nb.split(" (")[0]} in ({"Back", "Screw"}, {"Plug", "Cable"}):
                    continue                            # these are meant to touch
                if a.boundingBox.intersects(b.boundingBox):
                    t = tm.copy(a)
                    if not tm.booleanOperation(t, tm.copy(b), fusion.BooleanTypes.IntersectionBooleanType):
                        raise RuntimeError(f"could not compare {na} and {nb}")
                    v = t.volume * 1000 if t.faces.count else 0
                    if v > least:
                        found.append((na, nb, round(v, 1)))
        print(name, "overlaps:", found or "none")
