"""Draws the Classic frame in Autodesk Fusion from ../params.py.

Run it inside Fusion, in an empty design: build() draws everything, or call the functions in
STEPS one after the other. Every size becomes a named parameter with the same name as in
params.py, so it can also be changed in Fusion under Modify > Change Parameters.

Axes as in params.py: seen from the back, x right, y up, z towards you.
"""
import importlib.util
import math
import pathlib

import adsk.core as core
import adsk.fusion as fusion

HERE = pathlib.Path(__file__).resolve().parent
MARK = "enclosure/params.py"          # written in the comment of every parameter
NEW, JOIN, CUT = (fusion.FeatureOperations.NewBodyFeatureOperation,
                  fusion.FeatureOperations.JoinFeatureOperation,
                  fusion.FeatureOperations.CutFeatureOperation)
VI = core.ValueInput.createByString
PLANES = {"xy": (0, 1, 2), "yz": (1, 2, 0), "xz": (0, 2, 1)}


def load_sizes():
    spec = importlib.util.spec_from_file_location("frame_params", HERE.parent / "params.py")
    m = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(m)
    return m


P = load_sizes()


def add_parameters(d):
    up, every = d.userParameters, P.names()
    for k, v in every.items():
        if k not in P.LINKED:
            unit = "deg" if k in ("LEAN", "ROOF") else "mm"
            up.add(k, VI(f"{v} {unit}"), unit, MARK)
    for k, e in P.LINKED.items():
        q = up.add(k, VI(e), "mm", MARK + ", linked")
        if abs(q.value * 10 - every[k]) > 1e-6:
            raise RuntimeError(f"{k} is {q.value * 10} in Fusion and {every[k]} in params.py")


# --- Drawing helpers ------------------------------------------------------------
class Part:
    """One component. All positions are text, such as 'OUT_W / 2', so they stay linked."""

    def __init__(self, d, name):
        self.d = d
        self.occ = d.rootComponent.occurrences.addNewComponent(core.Matrix3D.create())
        self.c = self.occ.component
        self.c.name = name

    @property
    def body(self):
        if self.c.bRepBodies.count != 1:
            raise RuntimeError(f"{self.c.name} has {self.c.bRepBodies.count} bodies")
        return self.c.bRepBodies.item(0)

    def val(self, e):
        return self.d.unitsManager.evaluateExpression(e, "mm")

    def _pin(self, sk, pt, a, b, done):
        """Ties a sketch point to the origin. done lists the points tied before it.

        Fusion refuses a second dimension of the same size in the same direction. So a point
        that shares a position with an earlier one is lined up with that one instead.
        """
        o, gc = sk.originPoint, sk.geometricConstraints
        for e, orient, i, line_up in (
                (a, fusion.DimensionOrientations.HorizontalDimensionOrientation, 1, gc.addVerticalPoints),
                (b, fusion.DimensionOrientations.VerticalDimensionOrientation, 2, gc.addHorizontalPoints)):
            v = self.val(e)
            mate = o if abs(v) < 1e-7 else next((q[0] for q in done if q[i] == e), None)
            if mate:
                line_up(mate, pt)
                continue
            if any(abs(self.val(q[i]) - v) < 1e-7 for q in done):
                # Same place by chance, but its own size. Nudge it, the dimension puts it back.
                pt.move(core.Vector3D.create(0.013 if i == 1 else 0, 0.013 if i == 2 else 0, 0))
            g = pt.geometry
            dim = sk.sketchDimensions.addDistanceDimension(
                o, pt, orient, core.Point3D.create(g.x / 2 + 0.1, g.y / 2 + 0.1, 0))
            dim.parameter.expression = e if v > 0 else f"-({e})"
        done.append((pt, a, b))

    def _finish(self, sk):
        sk.isComputeDeferred = False
        sk.isVisible = False
        if not sk.isFullyConstrained:
            raise RuntimeError(f"{self.c.name}: something in the sketch {sk.name} is not tied to a size")
        return sk

    def _new_sketch(self, name, plane):
        c = self.c
        sk = c.sketches.add({"xy": c.xYConstructionPlane, "yz": c.yZConstructionPlane, "xz": c.xZConstructionPlane}[plane])
        sk.name = name + " sketch"
        sk.isComputeDeferred = True
        return sk

    @staticmethod
    def _mapper(sk, plane):
        """Turns a place on the plane, as two texts, into sketch coordinates, as two texts."""
        unit = lambda i: core.Point3D.create(*(1.0 if j == i else 0.0 for j in range(3)))     # noqa: E731
        i, j, _ = PLANES[plane]
        u, v = sk.modelToSketchSpace(unit(i)), sk.modelToSketchSpace(unit(j))
        sign = lambda e, s: e if s > 0 else f"-({e})"                                          # noqa: E731
        if abs(u.x) > 0.5:
            return lambda a, b: (sign(a, u.x), sign(b, v.y))
        return lambda a, b: (sign(b, v.x), sign(a, u.y))

    def polys(self, name, shapes, plane="xy"):
        """Closed shapes in one sketch. Corners are (x, y), (y, z) or (x, z), depending on the
        plane. ("arc", corner, radius, side) is a round line to that corner. side is 1 or -1."""
        sk = self._new_sketch(name, plane)
        to = self._mapper(sk, plane)
        lines, arcs = sk.sketchCurves.sketchLines, sk.sketchCurves.sketchArcs
        at = lambda q: core.Point3D.create(self.val(q[0]), self.val(q[1]), 0)                  # noqa: E731
        pins, rounds = [], []
        for pts in shapes:
            ends = [to(*(p[1] if p[0] == "arc" else p)) for p in pts]
            corners = []
            for i, p in enumerate(pts):
                if i == 0:
                    continue
                start = corners[-1] if corners else at(ends[0])
                if p[0] == "arc":
                    a, b = (self.val(q) for q in (pts[i - 1][1] if pts[i - 1][0] == "arc" else pts[i - 1]))
                    c, e = (self.val(q) for q in p[1])
                    r, half = self.val(p[2]), math.hypot(c - a, e - b) / 2
                    sag = p[3] * (r - math.sqrt(r * r - half * half))
                    via = ((a + c) / 2 - (e - b) / (2 * half) * sag, (b + e) / 2 + (c - a) / (2 * half) * sag)
                    via = to(*(f"{q * 10} mm" for q in via))
                    cu = arcs.addByThreePoints(start, at(via), at(ends[i]))
                    first, last = cu.startSketchPoint, cu.endSketchPoint
                    if first.geometry.distanceTo(at(ends[i])) < last.geometry.distanceTo(at(ends[i])):
                        first, last = last, first
                    rounds.append((cu, p[2]))
                else:
                    cu = lines.addByTwoPoints(start, at(ends[i]))
                    first, last = cu.startSketchPoint, cu.endSketchPoint
                corners += [last] if corners else [first, last]
            lines.addByTwoPoints(corners[-1], corners[0])
            pins.append((corners, ends))
        done = []
        for corners, ends in pins:
            for pt, p in zip(corners, ends):
                self._pin(sk, pt, p[0], p[1], done)
        for cu, r in rounds:
            g = cu.centerSketchPoint.geometry
            sk.sketchDimensions.addRadialDimension(cu, core.Point3D.create(g.x + 0.3, g.y + 0.2, 0)).parameter.expression = r
        return self._finish(sk)

    def circles(self, name, centres, dia):
        sk = self._new_sketch(name, "xy")
        done = []
        for a, b in centres:
            x, y, r = self.val(a), self.val(b), self.val(dia) / 2
            ci = sk.sketchCurves.sketchCircles.addByCenterRadius(core.Point3D.create(x, y, 0), r)
            self._pin(sk, ci.centerSketchPoint, a, b, done)
            g = ci.centerSketchPoint.geometry
            sk.sketchDimensions.addDiameterDimension(ci, core.Point3D.create(g.x + r, g.y + r, 0)).parameter.expression = dia
        return self._finish(sk)

    def extrude(self, sk, lo, hi, op=NEW, loops=1, name=None, taper=None):
        """From lo to hi, at right angles to the sketch. loops=2 takes the ring between two
        outlines. With taper it starts at lo, and hi may be below it."""
        col = core.ObjectCollection.create()
        for pr in sk.profiles:
            if pr.profileLoops.count == loops:
                col.add(pr)
        if col.count == 0:
            raise RuntimeError(f"no closed shape in {sk.name}")
        n = sk.xDirection.crossProduct(sk.yDirection)
        away = n.x + n.y + n.z > 0
        ex = self.c.features.extrudeFeatures
        inp = ex.createInput(col, op)
        directions = fusion.ExtentDirections
        if taper:
            down = self.val(hi) < self.val(lo)
            start, length, to = lo, f"({lo}) - ({hi})" if down else f"({hi}) - ({lo})", \
                directions.NegativeExtentDirection if down else directions.PositiveExtentDirection
            inp.startExtent = fusion.OffsetStartDefinition.create(VI(start))
            inp.setOneSideExtent(fusion.DistanceExtentDefinition.create(VI(length)), to, VI(taper))
        else:
            inp.startExtent = fusion.OffsetStartDefinition.create(VI(lo if away else f"-({hi})"))
            inp.setOneSideExtent(fusion.DistanceExtentDefinition.create(VI(f"({hi}) - ({lo})")), directions.PositiveExtentDirection)
        if op != NEW:
            inp.participantBodies = [self.body]
        f = ex.add(inp)
        f.name = name or sk.name.replace(" sketch", "")
        if op == NEW:
            for b in f.bodies:
                b.name = f.name
        return f

    def poly(self, name, shapes, lo, hi, op=NEW, plane="xy", loops=1):
        return self.extrude(self.polys(name, shapes, plane), lo, hi, op, loops, name)

    def box(self, name, x1, x2, y1, y2, z1, z2, op=NEW):
        return self.boxes(name, [(x1, x2, y1, y2)], z1, z2, op)

    def boxes(self, name, rects, z1, z2, op=NEW):
        return self.poly(name, [[(a, c), (b, c), (b, e), (a, e)] for a, b, c, e in rects], z1, z2, op)

    def rods(self, name, centres, dia, z1, z2, op=NEW, taper=None):
        return self.extrude(self.circles(name, centres, dia), z1, z2, op, name=name, taper=taper)

    def slots(self, name, group):
        """A row of upright slots, SLOT_STEP apart."""
        g = f"{group}_"
        f = self.box(name, f"{g}1 - SLOT_W / 2", f"{g}1 + SLOT_W / 2", f"{g}2 - {g}3 / 2", f"{g}2 + {g}3 / 2",
                     "BACK_IN_Z - 1 mm", "BACK_Z + 1 mm", CUT)
        col = core.ObjectCollection.create()
        col.add(f)
        pf = self.c.features.rectangularPatternFeatures
        inp = pf.createInput(col, self.c.xConstructionAxis, VI(str(int(getattr(P, group)[3]))), VI("SLOT_STEP"),
                             fusion.PatternDistanceType.SpacingPatternDistanceType)
        pf.add(inp).name = name + " row"


# --- Stand-ins for the things you buy -----------------------------------------------
def screen(d):
    p = Part(d, "REF screen")
    p.box("Glass", "-SCREEN_W / 2", "SCREEN_W / 2", "-SCREEN_H / 2", "SCREEN_H / 2", "0 mm", "SCREEN_GLASS_T")
    p.box("Metal back", "SCREEN_METAL_X_1", "SCREEN_METAL_X_2", "-SCREEN_METAL_H / 2", "SCREEN_METAL_H / 2", "SCREEN_GLASS_T", "SCREEN_BODY_T")
    posts = [(f"POST_{n}_X_{i}", f"{s}POST_{n}_Y") for n in ("CORNER", "MIDDLE") for i in (1, 2) for s in ("", "-")]
    p.rods("Screw posts", posts, "POST_D", "SCREEN_BODY_T", "SCREEN_T")
    p.box("Raised plate", "SCREEN_PLATE_X_1", "SCREEN_PLATE_X_2", "SCREEN_PLATE_Y_1", "SCREEN_PLATE_Y_2", "SCREEN_BODY_T", "SCREEN_PLATE_Z")
    for n, y in (("Upper", ("SCREEN_RIDGE_Y_1", "SCREEN_RIDGE_Y_2")), ("Lower", ("-SCREEN_RIDGE_Y_2", "-SCREEN_RIDGE_Y_1"))):
        p.box(f"{n} ridge", "-SCREEN_RIDGE_X", "SCREEN_RIDGE_X", *y, "SCREEN_BODY_T", "SCREEN_RIDGE_Z")
    x, y = "SCREEN_RIBBON_1", "SCREEN_RIBBON_2"
    p.box("Ribbon socket", f"{x} - 1 mm", f"{x} + 1 mm", f"{y} - 8.25 mm", f"{y} + 8.25 mm", "SCREEN_PLATE_Z", "SCREEN_SOCKET_Z")


def board(d):
    p = Part(d, "REF main board")
    at = lambda v: f"BOARD_X + {v}"   # noqa: E731  along the board
    up = lambda v: f"BOARD_Y + {v}"   # noqa: E731  across it
    front = lambda t: f"BOARD_Z - {t}"   # noqa: E731
    p.box("Circuit board", "BOARD_X", "BOARD_END_X", "BOARD_Y", up("BOARD_W"), "BOARD_Z", "PCB_BACK_Z")
    p.box("USB-C socket", at("64.87 mm"), "PLUG_X", up("5.7 mm"), up("15.28 mm"), front("3.25 mm"), "BOARD_Z")
    p.box("Camera socket", at("33.27 mm"), at("36.77 mm"), up("2.24 mm"), up("18.76 mm"), front("BOARD_RIBBON_Z"), "BOARD_Z")
    p.box("Display socket", at("47.03 mm"), at("50.53 mm"), up("2.24 mm"), up("18.76 mm"), front("BOARD_RIBBON_Z"), "BOARD_Z")
    p.box("Power socket", at("19.4 mm"), at("23 mm"), up("5.44 mm"), up("15.59 mm"), front("BOARD_TOP_T"), "BOARD_Z")
    p.box("Wi-Fi module", at("0.05 mm"), at("16.65 mm"), up("3.9 mm"), up("17.1 mm"), front("2.46 mm"), "BOARD_Z")
    p.box("Main chip", at("35.75 mm"), at("45.75 mm"), up("5.5 mm"), up("15.5 mm"), "PCB_BACK_Z", "PCB_BACK_Z + 2 mm")
    p.box("Speaker socket", at("12.85 mm"), at("18.05 mm"), up("6.64 mm"), up("14.29 mm"), "PCB_BACK_Z", "PCB_BACK_Z + BOARD_BOTTOM_T")
    p.box("Card slot", at("55.45 mm"), at("CARD_MOUTH_Y"), up("CARD_SLOT_X_1"), up("CARD_SLOT_X_2"), "PCB_BACK_Z", "PCB_BACK_Z + CARD_SLOT_T")
    p = Part(d, "REF card and plug")
    p.box("microSD card", at("CARD_MOUTH_Y"), at("(CARD_MOUTH_Y - CARD_INSERTED + CARD_L)"),
          "BOARD_MID_Y - 5.5 mm", "BOARD_MID_Y + 5.5 mm", "CARD_Z - 0.5 mm", "CARD_Z + 0.5 mm")
    p.box("USB-C plug", "PLUG_X", "PLUG_X + PLUG_L", "BOARD_MID_Y - PLUG_W / 2", "BOARD_MID_Y + PLUG_W / 2",
          "PLUG_Z - PLUG_T / 2", "PLUG_Z + PLUG_T / 2")


# --- Rails ----------------------------------------------------------------------------
def slope(z):
    """How far the outside has moved inwards at this height."""
    return f"(({z}) - FOOT_Z) * tan(LEAN)"


def section(guide):
    """Cross-section of a rail: (from the outside edge inwards, z)."""
    return [("0 mm", "FOOT_Z"), ("EDGE_CUT", "FRONT_Z"), ("BEAD", "FRONT_Z"), ("BEAD", "BEAD_Z"), ("arc", ("COVE_END", "COVE_Z"), "COVE_R", None),
            ("SEAM", "COVE_Z"), ("SEAM", "INNER_Z"), ("BORDER - BEVEL", "INNER_Z"), ("BORDER", "INNER_Z + BEVEL"), ("BORDER", "LIP_Z"),
            (guide, "LIP_Z"), (guide, "GUIDE_Z"), (f"{slope('GUIDE_Z')} + WALL", "GUIDE_Z"),
            (f"{slope('RIM_Z')} + WALL", "RIM_Z"), (slope("RIM_Z"), "RIM_Z")]


class Rail(Part):
    """side: top, bottom, left or right, seen from the back."""

    def __init__(self, d, side):
        super().__init__(d, f"Rail {side}")
        self.long = side in ("top", "bottom")
        self.plus = side in ("top", "right")
        self.plane, self.size, self.other = ("yz", "OUT_H", "OUT_W") if self.long else ("xz", "OUT_W", "OUT_H")
        shape = []
        for q in section("GUIDE_LONG" if self.long else "GUIDE_SIDE"):
            if q[0] == "arc":
                shape.append(("arc", (self.t(q[1][0]), q[1][1]), q[2], -1 if self.plus else 1))
            else:
                shape.append((self.t(q[0]), q[1]))
        self.poly("Rail", [shape], f"-{self.other} / 2", f"{self.other} / 2", NEW, self.plane)

    def t(self, e):
        """A place measured from the outside edge inwards."""
        return f"{self.size} / 2 - ({e})" if self.plus else f"-{self.size} / 2 + ({e})"

    def along(self, name, shape, places, op=JOIN):
        """A flat shape (t, z), repeated at places (from, to) along the rail."""
        sk = self.polys(name, [[(self.t(a), b) for a, b in shape]], self.plane)
        for i, (a, b) in enumerate(places):
            self.extrude(sk, a, b, op, name=name if len(places) == 1 else f"{name} {i + 1}")

    def fins(self, name, places, reach, top):
        """Ribs that stand on the outer wall, so they print without supports."""
        self.along(name, [(f"{slope('GUIDE_Z')} + WALL / 2", "GUIDE_Z - 0.5 mm"), (reach, "GUIDE_Z - 0.5 mm"), (reach, top),
                          (f"{slope(top)} + WALL / 2", top)], places)

    def flat(self, name, shapes, z1, z2, op):
        """Shapes seen from the back, as (along the rail, t)."""
        turn = (lambda a, t: (a, self.t(t))) if self.long else (lambda a, t: (self.t(t), a))
        self.poly(name, [[turn(*q) for q in s] for s in shapes], z1, z2, op)

    def mitre(self):
        ends = []
        for s in ("-", ""):
            at = lambda t: f"{self.other} / 2 - ({t})" if s == "" else f"-{self.other} / 2 + ({t})"       # noqa: B023, E731
            ends.append([(at("MITRE_GAP - 3 mm"), "-3 mm"), (at("BORDER + MITRE_GAP + 3 mm"), "BORDER + 3 mm"), (at("MITRE_GAP - 3 mm"), "BORDER + 3 mm")])
        self.flat("Slanted ends", ends, "FRONT_Z - 1 mm", "RIM_Z + 1 mm", CUT)

    def gaps(self, name, places, z):
        self.flat(name, [[(a, "-1 mm"), (b, "-1 mm"), (b, "14 mm"), (a, "14 mm")] for a, b in places], z, "RIM_Z + 1 mm", CUT)

    def vents(self):
        self.gaps("Air gaps", [(f"{s}VENT_AT - VENT_W / 2", f"{s}VENT_AT + VENT_W / 2") for s in ("-", "")], "VENT_Z")


def _centred(names, width):
    return [(f"{n} - {width} / 2", f"{n} + {width} / 2") for n in names]


def long_rail(d, side):
    p = Rail(d, side)
    ends = lambda t: (f"-OUT_W / 2 + ({t})", f"OUT_W / 2 - ({t})")          # noqa: E731
    reach = "TONGUE_END + 0.5 mm"
    (a1, b1), (a2, b2) = ends("0 mm"), ends(f"{reach} + POCKET_WALL")
    t1, t2 = "TONGUE_T1 - POCKET_WALL", "ROOF_T + POCKET_WALL / 2"
    p.flat("Corner blocks", [[(a1, t1), (a2, t1), (a2, t2), (a1, t2)], [(b2, t1), (b1, t1), (b1, t2), (b2, t2)]],
           "GUIDE_Z - 0.5 mm", "TONGUE_Z2 + TONGUE_PLAY + POCKET_WALL", JOIN)
    if side == "top":
        p.fins("Fins for the back", _centred([f"REST_TOP_{i + 1}" for i in range(len(P.REST_TOP))], "REST_W"), "REST_T", "BACK_IN_Z")
    else:
        p.fins("Fins for the back", _centred([f"REST_BOTTOM_{i + 1}" for i in range(len(P.REST_BOTTOM))], "REST_W"), "REST_T", "BACK_IN_Z")
        p.fins("Tray stop", [("TRAY_X1 - TRAY_PLAY - STOP_W", "TRAY_X1 - TRAY_PLAY")], "24 mm", "BACK_IN_Z")
        p.fins("Low tray stop", [("TRAY_X2 + TRAY_PLAY", "TRAY_X2 + TRAY_PLAY + STOP_W")], "24 mm", "STOP_Z")
        top = "RIM_Z + 1 mm"
        p.along("Room for the tray", [(f"{slope('GUIDE_Z')} + WALL_THIN", "GUIDE_Z"), (f"{slope(top)} + WALL_THIN", top),
                                      (f"{slope(top)} + WALL + 1 mm", top), (f"{slope('GUIDE_Z')} + WALL + 1 mm", "GUIDE_Z")],
                [("TRAY_X1 - TRAY_PLAY", "TRAY_X2 + TRAY_PLAY")], CUT)
    p.mitre()
    (a1, b1), (a2, b2) = ends("-1 mm"), ends(reach)
    t1, t2 = "TONGUE_T1 - TONGUE_PLAY", "TONGUE_T2 + TONGUE_PLAY"
    p.flat("Pockets", [[(a1, t1), (a2, t1), (a2, t2), (a1, t2)], [(b2, t1), (b1, t1), (b1, t2), (b2, t2)]],
           "TONGUE_Z1 - TONGUE_PLAY", "TONGUE_Z2 + TONGUE_PLAY", CUT)
    # The rail lies tilted on the printer, with this end of the pocket up. A flat end would be printed into the air.
    p.along("Roofs of the pockets", [(t2, "TONGUE_Z1 - TONGUE_PLAY"), ("ROOF_T", "ROOF_Z"), (t2, "TONGUE_Z2 + TONGUE_PLAY")], [(a1, a2), (b2, b1)], CUT)
    p.vents()
    if side == "bottom":
        p.gaps("Cable gap", [("CABLE_DOWN_X_1", "CABLE_DOWN_X_2")], "CABLE_DOWN_Z")
    return p


def side_rail(d, side):
    p = Rail(d, side)
    post = "OUT_W / 2 - POST_CORNER_X_1" if side == "right" else "OUT_W / 2 + POST_CORNER_X_2"
    top = "TAB_Z + TAB_T"
    p.mitre()                   # before the tabs, which reach past the slanted end. Otherwise it cuts their screw holes open
    p.along("Tabs", [(f"{slope('GUIDE_Z')} + WALL / 2", "GUIDE_Z - 0.5 mm"), ("GUIDE_SIDE", "GUIDE_Z - 0.5 mm"), ("GUIDE_SIDE", "TAB_Z"),
                     (f"{post} + TAB_REACH", "TAB_Z"), (f"{post} + TAB_REACH", top), (f"{slope(top)} + WALL / 2", top)],
            [(f"{s}POST_CORNER_Y - TAB_W / 2", f"{s}POST_CORNER_Y + TAB_W / 2") for s in ("-", "")])
    p.rods("Screw holes", [(p.t(post), f"{s}POST_CORNER_Y") for s in ("-", "")], "SCREW_HOLE", "TAB_Z - 1 mm", f"{top} + 1 mm", CUT)
    p.fins("Fins for the back", _centred([f"REST_SIDE_{i + 1}" for i in range(len(P.REST_SIDE))], "REST_W"), "REST_T", "BACK_IN_Z")
    shapes = []
    for s in ("-", ""):
        y = lambda t: f"OUT_H / 2 - ({t})" if s == "" else f"-OUT_H / 2 + ({t})"            # noqa: B023, E731
        c = "1.5 mm"                                        # slanted tip, finds the pocket by itself
        shapes.append([(y("TONGUE_T1"), "3.5 mm"), (y("TONGUE_T1"), f"TONGUE_END - {c}"), (y(f"TONGUE_T1 + {c}"), "TONGUE_END"),
                       (y(f"TONGUE_T2 - {c}"), "TONGUE_END"), (y("TONGUE_T2"), f"TONGUE_END - {c}"), (y("TONGUE_T2"), "3.5 mm")])
    p.flat("Tongues", shapes, "TONGUE_Z1", "TONGUE_Z2", JOIN)
    p.vents()
    if side == "right":
        p.gaps("Cable gap", [("BOARD_MID_Y - CABLE_SIDE_W / 2", "BOARD_MID_Y + CABLE_SIDE_W / 2")], "CABLE_SIDE_Z")
    return p


# --- Tray -------------------------------------------------------------------------------
def tray(d):
    p = Part(d, "Board tray")
    low, floor, pcb, edge = "TRAY_Z", "TRAY_Z + TRAY_FLOOR", "BOARD_Z", "PCB_BACK_Z"
    y1 = "BOARD_Y - BOARD_PLAY"
    # Two small slopes at 45 degrees, so it prints without supports.
    upper = [("TRAY_GLASS_Y", low), ("TRAY_GLASS_Y", "SCREEN_GLASS_T + 0.2 mm"), ("TRAY_METAL_Y", "SCREEN_GLASS_T + 0.2 mm + TRAY_METAL_Y - TRAY_GLASS_Y")]
    top = "TRAY_HOOK_Z + TRAY_HOOK + 0.6 mm"
    outer = [(f"TRAY_SIDE_Y + ({top} - PCB_BACK_Z) * tan(LEAN)", top), ("TRAY_SIDE_Y", edge)]
    # The wall beside the screen has only 0.65 mm between the board's parts and the metal back. So it is thick
    # below those parts, and higher up it reaches over the metal back.
    ledge, over, thick = "BOARD_Y + BOARD_W - TRAY_LEDGE_UP", "TRAY_METAL_Y + TRAY_OVER", "TRAY_METAL_Y - TRAY_WALL"
    p.poly("Tray", [[("TRAY_SIDE_Y", low), *upper, ("TRAY_METAL_Y", "TRAY_OVER_Z"), (over, "TRAY_OVER_Z + TRAY_OVER"), (over, pcb), (ledge, pcb),
                     (ledge, f"TRAY_WALL_Z + {ledge} - ({thick})"), (thick, "TRAY_WALL_Z"), (thick, floor), ("BOARD_Y + TRAY_LEDGE", floor), ("BOARD_Y + TRAY_LEDGE", pcb), (y1, pcb), (y1, "TRAY_HOOK_Z"),
                     (f"{y1} + TRAY_HOOK", "TRAY_HOOK_Z + TRAY_HOOK"), (f"{y1} + TRAY_HOOK", top), *outer]], "TRAY_X1", "TRAY_X2", NEW, "yz")
    p.poly("Wall at the antenna", [[("TRAY_SIDE_Y", low), *upper, ("TRAY_METAL_Y", "TRAY_TOP_Z"), ("TRAY_SIDE_Y + (TRAY_TOP_Z - PCB_BACK_Z) * tan(LEAN)", "TRAY_TOP_Z"), ("TRAY_SIDE_Y", edge)]],
           "TRAY_X1", "TRAY_X1 + TRAY_END", JOIN, "yz")
    p.poly("Wall at the plug", [[("TRAY_SIDE_Y", low), *upper, ("TRAY_METAL_Y", edge), ("TRAY_SIDE_Y", edge)]], "TRAY_X2 - TRAY_END", "TRAY_X2", JOIN, "yz")
    p.box("Opening for the plug", "TRAY_X2 - TRAY_END - 1 mm", "TRAY_X2 + 1 mm", "BOARD_MID_Y - TRAY_USB", "BOARD_MID_Y + TRAY_USB",
          "PLUG_Z - PLUG_T / 2 - 0.6 mm", f"{edge} + 1 mm", CUT)
    p.box("Opening for the cables", "TRAY_GAP_1", "TRAY_GAP_2", f"{thick} - 1 mm", f"{over} + 1 mm", floor, f"{edge} + 1 mm", CUT)
    return p


# --- Back ---------------------------------------------------------------------------------
def back_left(d):
    p = Part(d, "Back left")
    g = "JOINT_PLAY"
    p.poly("Back left", [[("-BACK_X", "BACK_Y"), ("-BACK_X", "-BACK_Y"), (f"JOINT_X2 - {g}", "-BACK_Y"), (f"JOINT_X2 - {g}", f"JOINT_Y - {g}"),
                          (f"JOINT_X1 - {g}", f"JOINT_Y - {g}"), (f"JOINT_X1 - {g}", "BACK_Y")]], "BACK_IN_Z", "BACK_Z")
    p.rods("Boss", [("POST_MIDDLE_X_2", "-POST_MIDDLE_Y")], "BOSS_D", "SCREEN_T + 0.1 mm", "BACK_IN_Z", JOIN)
    p.rods("Screw holes", [("POST_MIDDLE_X_2", "-POST_MIDDLE_Y"), ("POST_CORNER_X_2", "POST_CORNER_Y"), ("POST_CORNER_X_2", "-POST_CORNER_Y")],
           "SCREW_HOLE", "SCREEN_T - 1 mm", "BACK_Z + 1 mm", CUT)
    z = ("BACK_IN_Z - 1 mm", "BACK_Z + 1 mm", CUT)
    p.box("Keyhole slot, portrait", "KEY_SIDE_X - KEY_L", "KEY_SIDE_X", "-KEY_SLOT / 2", "KEY_SLOT / 2", *z)
    p.rods("Keyhole, portrait", [("KEY_SIDE_X", "0 mm")], "KEY_HEAD", *z)
    p.rods("Keyhole end, portrait", [("KEY_SIDE_X - KEY_L", "0 mm")], "KEY_SLOT", *z)
    p.slots("Air slots, left", "SLOTS_LEFT")
    return p


def back_right(d):
    p = Part(d, "Back right")
    g, hub = "JOINT_PLAY", ("HUB_X", "HUB_Y")
    p.poly("Back right", [[(f"JOINT_X1 + {g}", "BACK_Y"), (f"JOINT_X1 + {g}", f"JOINT_Y + {g}"), (f"JOINT_X2 + {g}", f"JOINT_Y + {g}"), (f"JOINT_X2 + {g}", "-BACK_Y"),
                           ("CARD_X", "-BACK_Y"), ("CARD_X", "CARD_Y"), ("BACK_X", "CARD_Y"), ("BACK_X", "BACK_Y")]], "BACK_IN_Z", "BACK_Z")
    p.rods("Ring", [hub], "2 * RING_R", "RING_Z", "BACK_IN_Z", JOIN)
    bosses = [("POST_MIDDLE_X_2", "POST_MIDDLE_Y"), ("POST_MIDDLE_X_1", "-POST_MIDDLE_Y")]
    p.rods("Bosses", bosses, "BOSS_D", "SCREEN_T + 0.1 mm", "BACK_IN_Z", JOIN)
    p.boxes("Ribs to the ring", [("POST_MIDDLE_X_2", "HUB_X - RING_R + 1.5 mm", "POST_MIDDLE_Y - RING_W / 2", "POST_MIDDLE_Y + RING_W / 2"),
                                 ("POST_MIDDLE_X_1 - RING_W / 2", "POST_MIDDLE_X_1 + RING_W / 2", "-POST_MIDDLE_Y", "HUB_Y - RING_R + 5 mm")],
            "BACK_IN_Z - 3 mm", "BACK_IN_Z", JOIN)
    p.rods("Hole for the disc", [hub], "2 * (DISC_R + DISC_GAP)", "RING_Z - 1 mm", "BACK_Z + 1 mm", CUT)
    p.rods("Seat of the disc", [hub], "2 * (DISC_R + DISC_GAP)", "BACK_IN_Z", "RING_Z - 0.01 mm", CUT, "45 deg")
    p.rods("Slanted edge of the hole", [hub], "2 * (DISC_R + DISC_GAP + 0.6 mm)", "BACK_Z", "BACK_Z - 0.6 mm", CUT, "-45 deg")
    p.rods("Nubs", [(f"HUB_X + NUB_AT * cos({a} deg)", f"HUB_Y + NUB_AT * sin({a} deg)") for a in (45, 165, 285)], "NUB_D", "RING_Z", "RING_Z + NUB_T", JOIN)
    half = "LEG_W / 2 + 1 mm"
    p.boxes("Click grooves", [(f"HUB_X - ({half})", f"HUB_X + {half}", "HUB_Y + CLICK_V - CLICK_W / 2", "HUB_Y + CLICK_V + CLICK_W / 2"),
                              ("HUB_X - CLICK_V - CLICK_W / 2", "HUB_X - CLICK_V + CLICK_W / 2", f"HUB_Y - ({half})", f"HUB_Y + {half}")],
            "BACK_Z - CLICK_D", "BACK_Z + 1 mm", CUT)
    p.rods("Screw holes", bosses + [("POST_CORNER_X_1", "POST_CORNER_Y"), ("POST_CORNER_X_1", "-POST_CORNER_Y")],
           "SCREW_HOLE", "SCREEN_T - 1 mm", "BACK_Z + 1 mm", CUT)
    # Ribs that hold the main board down by its upper edge. The lower edge hooks into the tray.
    low, high, y = "PCB_BACK_Z + RIB_PLAY", "BACK_IN_Z + 0.5 mm", "BOARD_Y + BOARD_W"
    sk = p.polys("Ribs for the board", [[(f"{y} - RIB_T", low), (f"{y} + BOARD_PLAY", low), (f"{y} + BOARD_PLAY", "RIB_STOP_Z"), (f"{y} + BOARD_PLAY + RIB_T", "RIB_STOP_Z"),
                                         (f"{y} + BOARD_PLAY + RIB_T", high), (f"{y} - RIB_T", high)]], "yz")
    for i in (1, 3):
        p.extrude(sk, f"RIB_X_{i}", f"RIB_X_{i + 1}", JOIN, name=f"Ribs for the board {i // 2 + 1}")
    z = ("BACK_IN_Z - 1 mm", "BACK_Z + 1 mm", CUT)
    p.box("Keyhole slot, landscape", "-KEY_SLOT / 2", "KEY_SLOT / 2", "KEY_TOP_Y", "KEY_TOP_Y + KEY_L", *z)
    p.rods("Keyhole, landscape", [("0 mm", "KEY_TOP_Y")], "KEY_HEAD", *z)
    p.rods("Keyhole end, landscape", [("0 mm", "KEY_TOP_Y + KEY_L")], "KEY_SLOT", *z)
    for n, g in (("over the board", "SLOTS_BOARD"), ("low", "SLOTS_LOW"), ("side", "SLOTS_SIDE"), ("top", "SLOTS_TOP")):
        p.slots(f"Air slots, {n}", g)
    return p


# --- Stand ----------------------------------------------------------------------------------
def disc(d):
    p = Part(d, "Disc")
    hub = ("HUB_X", "HUB_Y")
    p.rods("Disc", [hub], "2 * DISC_R", "BACK_IN_Z", "DISC_OUT_Z - DISC_EDGE")
    p.rods("Slanted edge on the printer", [hub], "2 * DISC_R", "DISC_OUT_Z - DISC_EDGE", "DISC_OUT_Z", JOIN, "-45 deg")
    p.rods("Cone", [hub], "2 * DISC_R", "BACK_IN_Z", "DISC_IN_Z", JOIN, "45 deg")
    x1, x2 = "HUB_X - LEG_W / 2 - LEG_PLAY", "HUB_X + LEG_W / 2 + LEG_PLAY"
    at = lambda i, v="0 mm": f"HUB_Y + HOOK_V_{i} + {v}"                                # noqa: E731
    p.boxes("Windows for the leg", [(x1, x2, at(i), at(i, "HOOK_WIN")) for i in (1, 2)], "BAR_Z - 1 mm", "DISC_OUT_Z + 1 mm", CUT)
    p.boxes("Room behind the bars", [(x1, x2, at(i), at(i, "HOOK_WIN + SLIDE")) for i in (1, 2)], "DISC_IN_Z + DISC_FLOOR", "BAR_Z", CUT)
    c = "HUB_Y + CATCH_V"
    p.poly("Catch", [[(f"{c} - 0.8 mm", "BAR_Z + 0.3 mm"), (f"{c} - 0.8 mm", "BAR_Z"), (f"{c} - 0.3 mm", "BAR_Z - CATCH_H"), (f"{c} + 0.3 mm", "BAR_Z - CATCH_H"),
                      (f"{c} + 0.8 mm", "BAR_Z"), (f"{c} + 0.8 mm", "BAR_Z + 0.3 mm")]], x1, x2, JOIN, "yz")
    return p


def leg(d):
    """The same outline all the way through, so it prints lying on its side."""
    p = Part(d, "Leg")
    x1, x2 = "HUB_X - LEG_W / 2", "HUB_X + LEG_W / 2"
    v = lambda e: f"HUB_Y + ({e})"                                                          # noqa: E731
    table = lambda z: v(f"FLOOR_V + (({z}) - FOOT_Z) * tan(LEAN)")                            # noqa: E731
    under = "ARM_Z + ARM_T + ARM_ROOM"
    p.poly("Leg", [[(v("LEG_BASE_V_1"), "LEG_BASE_Z"), (v("LEG_BASE_V_2"), "LEG_BASE_Z"), (v("LEG_BASE_V_2"), under), (v("TOE_V"), under),
                    (v("TOE_V"), f"{under} + TOE_T"), (table("LEG_END_Z"), "LEG_END_Z"), (table("LEG_END_Z - LEG_FOOT"), "LEG_END_Z - LEG_FOOT")]], x1, x2, NEW, "yz")
    tip = "CLICK_Z + CLICK_SLOPE"
    p.poly("Springy arm", [[(v("LEG_BASE_V_2 - 1 mm"), "ARM_Z"), (v("TOE_V"), "ARM_Z"), (v("TOE_V"), "ARM_Z + ARM_T"), (v("LEG_BASE_V_2 - 1 mm"), "ARM_Z + ARM_T")]],
           x1, x2, JOIN, "yz")
    p.poly("Click", [[(v("CLICK_V - CLICK_ROOT / 2"), "ARM_Z + 0.5 mm"), (v("CLICK_V - CLICK_ROOT / 2"), tip), (v("CLICK_V - CLICK_TIP / 2"), "CLICK_Z"),
                      (v("CLICK_V + CLICK_TIP / 2"), "CLICK_Z"), (v("CLICK_V + CLICK_ROOT / 2"), tip), (v("CLICK_V + CLICK_ROOT / 2"), "ARM_Z + 0.5 mm")]], x1, x2, JOIN, "yz")
    grip = "BAR_Z - HOOK_PLAY"
    hooks = []
    for i in (1, 2):
        n2 = f"HOOK_V_{i} + HOOK_WIN - 0.1 mm"
        n1, n3 = f"{n2} - HOOK_NECK", f"{n2} + HOOK_TIP"
        hooks.append([(v(n1), "LEG_BASE_Z + 0.5 mm"), (v(n1), "HOOK_Z"), (v(f"{n3} - 1 mm"), "HOOK_Z"), (v(n3), "HOOK_Z + 1 mm"), (v(n3), f"{grip} - 0.6 mm"),
                      (v(f"{n3} - 0.6 mm"), grip), (v(n2), grip), (v(n2), "LEG_BASE_Z + 0.5 mm")])
    p.poly("Hooks", hooks, x1, x2, JOIN, "yz")
    p.poly("Notch for the catch", [[(v("CATCH_V - 1.3 mm"), f"{grip} + 0.1 mm"), (v("CATCH_V + 1.3 mm"), f"{grip} + 0.1 mm"), (v("CATCH_V + 0.6 mm"), f"{grip} - CATCH_H - 0.1 mm"),
                                    (v("CATCH_V - 0.6 mm"), f"{grip} - CATCH_H - 0.1 mm")]], x1, x2, CUT, "yz")
    p.poly("Hole that saves plastic", [[(v(f"LEG_HOLE_{i}"), f"LEG_HOLE_{i + 1}") for i in (1, 3, 5)]], x1, x2, CUT, "yz")
    return p


# --- Fit test ------------------------------------------------------------------------------------
def test_corner_top(d):
    """The end of the top rail, cut short."""
    p = long_rail(d, "top")
    p.c.name = "Test corner A"
    z = ("-20 mm", "50 mm", CUT)
    p.box("Only the end", "-OUT_W", "OUT_W / 2 - TEST_L", "-OUT_H", "OUT_H", *z)
    p.box("Only the outer part", "-OUT_W", "OUT_W", "-OUT_H", "OUT_H / 2 - TEST_D", *z)
    p.box("Only the front", "-OUT_W", "OUT_W", "-OUT_H", "OUT_H", "TEST_Z", "50 mm", CUT)


def test_corner_side(d):
    """The end of the right rail, with its tongue."""
    p = side_rail(d, "right")
    p.c.name = "Test corner B"
    z = ("-20 mm", "50 mm", CUT)
    p.box("Only the end", "-OUT_W", "OUT_W", "-OUT_H", "OUT_H / 2 - TEST_L", *z)
    p.box("Only the outer part", "-OUT_W", "OUT_W / 2 - TEST_D", "-OUT_H", "OUT_H / 2 - TEST_D", *z)
    p.box("Only the front", "-OUT_W", "OUT_W", "-OUT_H", "OUT_H", "TEST_Z", "50 mm", CUT)


def test_leg(d):
    """A thin slice of the top of the leg."""
    p = leg(d)
    p.c.name = "Test leg"
    half = "TEST_W / 2"
    p.boxes("Thin slice", [("-OUT_W", f"HUB_X - {half}", "-OUT_H", "OUT_H"), (f"HUB_X + {half}", "OUT_W", "-OUT_H", "OUT_H")], "0 mm", "300 mm", CUT)
    p.box("Only the top", "-OUT_W", "OUT_W", "-OUT_H", "OUT_H", "LEG_HOLE_2", "300 mm", CUT)
    p.box("Only the middle", "-OUT_W", "OUT_W", "-OUT_H", "HUB_Y + LEG_BASE_V_1 + 4 mm", "0 mm", "300 mm", CUT)


def test_disc(d):
    """The windows of the disc, a click groove and a screw hole in one small block."""
    p = Part(d, "Test block")
    v = lambda e: f"HUB_Y + ({e})"                                                          # noqa: E731
    w = "(TEST_W / 2 + LEG_PLAY + 2.4 mm)"
    p.box("Block", f"HUB_X - {w}", f"HUB_X + {w}", v("HOOK_V_1 - 2 mm"), v("DISC_R - 1 mm"), "DISC_IN_Z", "DISC_OUT_Z")
    p.box("Piece of the back", f"HUB_X - {w}", f"HUB_X + {w}", v("DISC_R - 1 mm"), v("TOE_V + 9 mm"), "DISC_IN_Z", "BACK_Z", JOIN)
    x = ("HUB_X - TEST_W / 2 - LEG_PLAY", "HUB_X + TEST_W / 2 + LEG_PLAY")
    p.boxes("Windows", [(*x, v(f"HOOK_V_{i}"), v(f"HOOK_V_{i} + HOOK_WIN")) for i in (1, 2)], "BAR_Z - 1 mm", "DISC_OUT_Z + 1 mm", CUT)
    p.boxes("Room behind the bars", [(*x, v(f"HOOK_V_{i}"), v(f"HOOK_V_{i} + HOOK_WIN + SLIDE")) for i in (1, 2)], "DISC_IN_Z + DISC_FLOOR", "BAR_Z", CUT)
    c = v("CATCH_V")
    p.poly("Catch", [[(f"{c} - 0.8 mm", "BAR_Z + 0.3 mm"), (f"{c} - 0.8 mm", "BAR_Z"), (f"{c} - 0.3 mm", "BAR_Z - CATCH_H"), (f"{c} + 0.3 mm", "BAR_Z - CATCH_H"),
                      (f"{c} + 0.8 mm", "BAR_Z"), (f"{c} + 0.8 mm", "BAR_Z + 0.3 mm")]], *x, JOIN, "yz")
    p.box("Click groove", "HUB_X - 30 mm", "HUB_X + 30 mm", v("CLICK_V - CLICK_W / 2"), v("CLICK_V + CLICK_W / 2"), "BACK_Z - CLICK_D", "BACK_Z + 1 mm", CUT)
    p.rods("Screw hole", [("HUB_X", v("TOE_V + 4 mm"))], "SCREW_HOLE", "DISC_IN_Z - 1 mm", "BACK_Z + 1 mm", CUT)


TESTS = {"Test corner A": test_corner_top, "Test corner B": test_corner_side, "Test leg": test_leg, "Test block": test_disc}


def fit_test():
    """Draws the small test pieces in a new design."""
    d = start()
    for f in TESTS.values():
        f(d)
    report(d)
    return d


# --- Build ------------------------------------------------------------------------------------
def start():
    """A new, unsaved design with all parameters. Other open designs are left alone."""
    app = core.Application.get()
    doc = app.documents.add(core.DocumentTypes.FusionDesignDocumentType)
    d = fusion.Design.cast(doc.products.itemByProductType("DesignProductType"))
    d.designType = fusion.DesignTypes.ParametricDesignType
    if d.designIntent == fusion.DesignIntentTypes.PartDesignIntentType:         # a "part" can hold only one component
        d.designIntent = fusion.DesignIntentTypes.HybridDesignIntentType
    add_parameters(d)
    return d


STEPS = {"screen": screen, "board": board, "rail top": lambda d: long_rail(d, "top"), "rail bottom": lambda d: long_rail(d, "bottom"),
         "rail left": lambda d: side_rail(d, "left"), "rail right": lambda d: side_rail(d, "right"), "tray": tray,
         "back left": back_left, "back right": back_right, "disc": disc, "leg": leg}


def current():
    return fusion.Design.cast(core.Application.get().activeProduct)


def build():
    d = start()
    for f in STEPS.values():
        f(d)
    report(d)
    return d


def report(d):
    ok = fusion.FeatureHealthStates.HealthyFeatureHealthState
    print("timeline", d.timeline.count, "problems", [(t.name, t.errorOrWarningMessage) for t in d.timeline if t.healthState != ok])
    for c in d.allComponents:
        if c != d.rootComponent:
            print(c.name, "|", "; ".join("%s %.1f x %.1f x %.1f, %.1f cm3, %d lump" % (
                b.name, *((getattr(b.boundingBox.maxPoint, a) - getattr(b.boundingBox.minPoint, a)) * 10 for a in "xyz"), b.volume, b.lumps.count)
                for b in c.bRepBodies))
