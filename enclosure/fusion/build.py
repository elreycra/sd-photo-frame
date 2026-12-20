"""Builds the enclosure in Autodesk Fusion from ../params.py.

Run it inside Fusion, in an empty design, with the function build(). Every size becomes a
named parameter with the same name as in params.py, so it can also be changed in Fusion
under Modify > Change Parameters. See the README in this folder.

Axes as in params.py: seen from the back, x right, y up, z towards you.
"""
import importlib.util
import os
import pathlib
import shutil
import tempfile

import adsk.core as core
import adsk.fusion as fusion

HERE = pathlib.Path(__file__).resolve().parent
MARK = "enclosure/params.py"          # written in the comment of every parameter
NEW, JOIN, CUT = (fusion.FeatureOperations.NewBodyFeatureOperation,
                  fusion.FeatureOperations.JoinFeatureOperation,
                  fusion.FeatureOperations.CutFeatureOperation)
VI = core.ValueInput.createByString


# --- Parameters ---------------------------------------------------------------
def load_sizes():
    spec = importlib.util.spec_from_file_location("frame_params", HERE.parent / "params.py")
    m = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(m)
    out = {}
    for k, v in vars(m).items():
        if k.isupper() and isinstance(v, (int, float)):
            out[k] = v
    for k, names in {
        "SCREEN_METAL_X": ("SCREEN_METAL_X1", "SCREEN_METAL_X2"),
        "CARD_SLOT_X": ("CARD_SLOT_X1", "CARD_SLOT_X2"),
        "CARD_WINDOW": ("CARD_WIN_X1", "CARD_WIN_X2", "CARD_WIN_Y1", "CARD_WIN_Y2"),
        "CABLE_GAP": ("CABLE_GAP_X1", "CABLE_GAP_X2"),
        "SCREWS_TOP": tuple(f"SCREW_TOP_X{i + 1}" for i in range(len(m.SCREWS_TOP))),
        "SCREWS_BOTTOM": tuple(f"SCREW_BOTTOM_X{i + 1}" for i in range(len(m.SCREWS_BOTTOM))),
    }.items():
        out.update(zip(names, getattr(m, k)))
    for name, posts in (("POST_CORNER", m.SCREEN_CORNER_POSTS), ("POST_MIDDLE", m.SCREEN_MIDDLE_POSTS)):
        out[name + "_X1"], out[name + "_X2"] = max(x for x, _ in posts), min(x for x, _ in posts)
        out[name + "_Y"] = max(y for _, y in posts)
    return out


# Sizes that follow from others. In Fusion they stay linked.
LINKED = {
    "WINDOW_W": "PICTURE_W - 2 * MAT_OVERLAP",
    "WINDOW_H": "PICTURE_H - 2 * MAT_OVERLAP",
    "RING_W": "FRAME_W - 1.5 mm",
    "RING_H": "FRAME_H - 1.5 mm",
    "POCKET_W": "SCREEN_W + 2 * SCREEN_GAP",
    "POCKET_H": "SCREEN_H + 2 * SCREEN_GAP",
    "COVER_OUT_Z": "COVER_IN_Z + COVER_T",
    "FRAME_FRONT_Z": "0 mm - MAT_T - FRAME_GLASS",
    "FRAME_BACK_Z": "RABBET_DEPTH - MAT_T - FRAME_GLASS",
    "STICKS_OUT": "COVER_OUT_Z - FRAME_BACK_Z",
    "PCB_BACK_Z": "BOARD_Z + BOARD_PCB_T",
    "CARD_Z": "PCB_BACK_Z + CARD_SLOT_T / 2",
    "BOARD_MID_Y": "BOARD_Y + BOARD_W / 2",
    "BOARD_TOP_Y": "BOARD_Y + BOARD_W",
    "BOARD_END_X": "BOARD_X + BOARD_L",
    "STAND_DOWN": "FRAME_H / 2 + MOUNT_Y + FRAME_BORDER",
}


def add_parameters(design):
    up = design.userParameters
    sizes = load_sizes()
    for k, v in sizes.items():
        if k not in LINKED:
            unit = "deg" if k == "STAND_LEAN" else "mm"
            up.add(k, VI(f"{v} {unit}"), unit, MARK)
    for k, e in LINKED.items():
        p = up.add(k, VI(e), "mm", MARK + ", linked")
        if k in sizes and abs(p.value * 10 - sizes[k]) > 1e-6:
            raise RuntimeError(f"{k} is {p.value * 10} in Fusion and {sizes[k]} in params.py")


# --- Drawing helpers ------------------------------------------------------------
class Part:
    """One component. All positions are text, such as 'RING_W / 2', so they stay linked."""

    def __init__(self, design, name, matrix=None):
        self.d = design
        self.occ = design.rootComponent.occurrences.addNewComponent(matrix or core.Matrix3D.create())
        self.c = self.occ.component
        self.c.name = name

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
                pt.move(core.Vector3D.create(0.13 if i == 1 else 0, 0.13 if i == 2 else 0, 0))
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

    def polys(self, name, shapes, plane="xy"):
        """Closed shapes in one sketch. Corners are (x, y), or (y, z) on the side plane."""
        c = self.c
        sk = c.sketches.add(c.xYConstructionPlane if plane == "xy" else c.yZConstructionPlane)
        sk.name = name + " sketch"
        sk.isComputeDeferred = True
        flip = plane == "yz"
        pins = []
        for pts in shapes:
            xy = []
            for a, b in pts:
                if flip:
                    q = sk.modelToSketchSpace(core.Point3D.create(0, self.val(a), self.val(b)))
                    # Find out which way the sketch axes point.
                    uy = sk.modelToSketchSpace(core.Point3D.create(0, 1, 0))
                    uz = sk.modelToSketchSpace(core.Point3D.create(0, 0, 1))
                    ex = a if abs(uy.x) > 0.5 else b
                    ey = b if abs(uz.y) > 0.5 else a
                    sx = uy.x if abs(uy.x) > 0.5 else uz.x
                    sy = uz.y if abs(uz.y) > 0.5 else uy.y
                    xy.append((q.x, q.y, ex if sx > 0 else f"-({ex})", ey if sy > 0 else f"-({ey})"))
                else:
                    xy.append((self.val(a), self.val(b), a, b))
            P3 = core.Point3D.create
            lines = sk.sketchCurves.sketchLines
            first = last = lines.addByTwoPoints(P3(xy[0][0], xy[0][1], 0), P3(xy[1][0], xy[1][1], 0))
            corners = [first.startSketchPoint, first.endSketchPoint]
            for p in xy[2:]:
                last = lines.addByTwoPoints(last.endSketchPoint, P3(p[0], p[1], 0))
                corners.append(last.endSketchPoint)
            lines.addByTwoPoints(last.endSketchPoint, first.startSketchPoint)
            pins.append((corners, xy))
        done = []
        for corners, xy in pins:
            for pt, p in zip(corners, xy):
                self._pin(sk, pt, p[2], p[3], done)
        return self._finish(sk)

    def circles(self, name, centres, dia):
        sk = self.c.sketches.add(self.c.xYConstructionPlane)
        sk.name = name + " sketch"
        sk.isComputeDeferred = True
        done = []
        for a, b in centres:
            x, y, r = self.val(a), self.val(b), self.val(dia) / 2
            ci = sk.sketchCurves.sketchCircles.addByCenterRadius(core.Point3D.create(x, y, 0), r)
            self._pin(sk, ci.centerSketchPoint, a, b, done)
            dim = sk.sketchDimensions.addDiameterDimension(ci, core.Point3D.create(x + r, y + r, 0))
            dim.parameter.expression = dia
        return self._finish(sk)

    def extrude(self, sk, z1, z2, op=NEW, body=None, loops=1, name=None):
        """From z1 to z2. loops=2 takes the ring between two outlines."""
        col = core.ObjectCollection.create()
        for pr in sk.profiles:
            if pr.profileLoops.count == loops:
                col.add(pr)
        if col.count == 0:
            raise RuntimeError(f"no closed shape in {sk.name}")
        ex = self.c.features.extrudeFeatures
        inp = ex.createInput(col, op)
        inp.startExtent = fusion.OffsetStartDefinition.create(VI(z1))
        inp.setOneSideExtent(fusion.DistanceExtentDefinition.create(VI(f"({z2}) - ({z1})")),
                             fusion.ExtentDirections.PositiveExtentDirection)
        if body:
            inp.participantBodies = [body]
        f = ex.add(inp)
        f.name = name or sk.name.replace(" sketch", "")
        if op == NEW:
            for b in f.bodies:
                b.name = f.name
        return f

    def box(self, name, x1, x2, y1, y2, z1, z2, op=NEW, body=None):
        return self.boxes(name, [(x1, x2, y1, y2)], z1, z2, op, body)

    def boxes(self, name, rects, z1, z2, op=NEW, body=None):
        sk = self.polys(name, [[(a, c), (b, c), (b, d), (a, d)] for a, b, c, d in rects])
        return self.extrude(sk, z1, z2, op, body, name=name)

    def rods(self, name, centres, dia, z1, z2, op=NEW, body=None):
        return self.extrude(self.circles(name, centres, dia), z1, z2, op, body, name=name)

    def round_corners(self, body, corners, radius):
        """Rounds the upright edges at these places."""
        want = [(self.val(a), self.val(b)) for a, b in corners]
        col = core.ObjectCollection.create()
        for e in body.edges:
            s, t = e.startVertex.geometry, e.endVertex.geometry
            if abs(s.x - t.x) < 1e-5 and abs(s.y - t.y) < 1e-5 and \
                    any(abs(s.x - x) < 1e-4 and abs(s.y - y) < 1e-4 for x, y in want):
                col.add(e)
        inp = self.c.features.filletFeatures.createInput()
        inp.edgeSetInputs.addConstantRadiusEdgeSet(col, VI(radius), False)
        self.c.features.filletFeatures.add(inp).name = "Rounded corners"

    def slots(self, name, body, x, y, length, count):
        """A row of upright slots, SLOT_STEP apart, starting at x."""
        f = self.box(name, f"{x} - SLOT_W / 2", f"{x} + SLOT_W / 2", f"{y} - {length} / 2", f"{y} + {length} / 2",
                     "COVER_IN_Z - 1 mm", "COVER_OUT_Z + 1 mm", CUT, body)
        col = core.ObjectCollection.create()
        col.add(f)
        pf = self.c.features.rectangularPatternFeatures
        inp = pf.createInput(col, self.c.xConstructionAxis, VI(str(count)), VI("SLOT_STEP"),
                             fusion.PatternDistanceType.SpacingPatternDistanceType)
        pf.add(inp).name = name + " row"


# --- Stand-ins for things we do not make -------------------------------------------
def store_frame(d):
    p = Part(d, "REF store frame (guess)")
    o = [(f"{s}(FRAME_W / 2 + FRAME_BORDER)", f"{t}(FRAME_H / 2 + FRAME_BORDER)")
         for s, t in (("-", "-"), ("", "-"), ("", ""), ("-", ""))]
    inner = [(f"{s}FRAME_W / 2", f"{t}FRAME_H / 2") for s, t in (("-", "-"), ("", "-"), ("", ""), ("-", ""))]
    lip = [(f"{s}(FRAME_W / 2 - FRAME_LIP)", f"{t}(FRAME_H / 2 - FRAME_LIP)")
           for s, t in (("-", "-"), ("", "-"), ("", ""), ("-", ""))]
    f = p.extrude(p.polys("Sides", [o, inner]), "FRAME_FRONT_Z", "FRAME_BACK_Z", loops=2)
    p.extrude(p.polys("Lip", [o, lip]), "FRAME_FRONT_Z - 5 mm", "FRAME_FRONT_Z", JOIN, f.bodies.item(0), 2)
    return p


def _neutral_copy(photo):
    """Fusion keeps the full path of a picture in the f3d file, and ours would show a user name."""
    folder = pathlib.Path("/tmp" if os.name == "posix" else tempfile.gettempdir()) / "photo-frame-sample"
    folder.mkdir(exist_ok=True)
    return shutil.copyfile(photo, str(folder / photo.name))


def screen(d):
    p = Part(d, "REF screen")
    p.box("Glass", "-SCREEN_W / 2", "SCREEN_W / 2", "-SCREEN_H / 2", "SCREEN_H / 2", "0 mm", "SCREEN_GLASS_T")
    b = p.box("Metal back", "SCREEN_METAL_X1", "SCREEN_METAL_X2", "-SCREEN_METAL_H / 2", "SCREEN_METAL_H / 2",
              "SCREEN_GLASS_T", "SCREEN_BODY_T").bodies.item(0)
    posts = [(x, y) for n in ("CORNER", "MIDDLE") for x in (f"POST_{n}_X1", f"POST_{n}_X2")
             for y in (f"POST_{n}_Y", f"-POST_{n}_Y")]
    p.rods("Screw posts", posts, "5 mm", "SCREEN_BODY_T", "SCREEN_T", JOIN, b)
    # Thin sheets with a sample photo, only to judge the look. One of the two is shown.
    for way in ("landscape", "portrait"):
        b = p.box(f"Picture {way}", "-WINDOW_W / 2", "WINDOW_W / 2", "-WINDOW_H / 2", "WINDOW_H / 2",
                  "-0.05 mm", "0 mm").bodies.item(0)
        face = min(b.faces, key=lambda q: q.centroid.z)
        inp = p.c.decals.createInput(_neutral_copy(HERE / f"sample-{way}.png"), [face], face.centroid)
        inp.isChainFaces = False
        # Seen from the front, x runs to the left. The lengths of the axes are the photo's size.
        m = core.Matrix3D.create()
        m.setWithCoordinateSystem(face.centroid, core.Vector3D.create(-p.val("WINDOW_W"), 0, 0),
                                  core.Vector3D.create(0, p.val("WINDOW_H"), 0), core.Vector3D.create(0, 0, -1))
        inp.transform = m
        p.c.decals.add(inp).name = f"Sample photo {way}"
        b.isLightBulbOn = way == "landscape"
    return p


def board(d):
    p = Part(d, "REF main board")
    at = lambda v: f"BOARD_X + {v}"   # noqa: E731  along the board
    up = lambda v: f"BOARD_Y + {v}"   # noqa: E731  across it
    b = p.box("Circuit board", "BOARD_X", "BOARD_END_X", "BOARD_Y", "BOARD_TOP_Y", "BOARD_Z", "PCB_BACK_Z")
    b = b.bodies.item(0)
    front = lambda t: f"BOARD_Z - {t}"   # noqa: E731
    p.box("USB-C socket", at("64.87 mm"), at("BOARD_USB_END"), up("5.7 mm"), up("15.28 mm"), front("3.25 mm"), "BOARD_Z")
    p.box("Display socket", at("47.03 mm"), at("50.53 mm"), up("2.24 mm"), up("18.76 mm"),
          front("BOARD_RIBBON_Z"), "BOARD_Z")
    p.box("Power socket", at("19.4 mm"), at("23 mm"), up("5.44 mm"), up("15.59 mm"), front("BOARD_TOP_T"), "BOARD_Z")
    p.box("Wi-Fi module", at("0.05 mm"), at("16.65 mm"), up("3.9 mm"), up("17.1 mm"), front("2.46 mm"), "BOARD_Z")
    p.box("Main chip", at("35.75 mm"), at("45.75 mm"), up("5.5 mm"), up("15.5 mm"), "PCB_BACK_Z", "PCB_BACK_Z + 2 mm")
    p.box("Speaker socket", at("12.85 mm"), at("18.05 mm"), up("6.64 mm"), up("14.29 mm"),
          "PCB_BACK_Z", "PCB_BACK_Z + BOARD_BOTTOM_T")
    p.box("Card slot", at("55.45 mm"), at("CARD_MOUTH_Y"), up("CARD_SLOT_X1"), up("CARD_SLOT_X2"),
          "PCB_BACK_Z", "PCB_BACK_Z + CARD_SLOT_T")
    p.box("microSD card", at("CARD_MOUTH_Y"), at("(CARD_MOUTH_Y - CARD_INSERTED + CARD_L)"),
          "BOARD_MID_Y - 5.5 mm", "BOARD_MID_Y + 5.5 mm", "CARD_Z - 0.5 mm", "CARD_Z + 0.5 mm")
    p.box("USB-C plug", at("BOARD_USB_END"), at("(BOARD_USB_END + USB_PLUG_L)"), "BOARD_MID_Y - 6 mm",
          "BOARD_MID_Y + 6 mm", "BOARD_Z - BOARD_USB_Z - 3.5 mm", "BOARD_Z - BOARD_USB_Z + 3.5 mm")
    return p


def rect(w, h):
    return [(f"-{w} / 2", f"-{h} / 2"), (f"{w} / 2", f"-{h} / 2"), (f"{w} / 2", f"{h} / 2"), (f"-{w} / 2", f"{h} / 2")]


# --- Parts we make ----------------------------------------------------------------
def mat(d):
    p = Part(d, "Mat")
    p.extrude(p.polys("Mat", [rect("FRAME_W", "FRAME_H"), rect("WINDOW_W", "WINDOW_H")]), "-MAT_T", "0 mm", loops=2)
    return p


def mat_half(d, side):
    """Only for people who want to print the mat. Tape the two halves together at the back."""
    s = "-" if side == "A" else ""
    p = Part(d, f"Mat to print {side}")
    x0, x1, xw = f"{s}JOINT_PLAY / 2", f"{s}(FRAME_W / 2 - 0.5 mm)", f"{s}WINDOW_W / 2"
    y1, yw = "(FRAME_H / 2 - 0.5 mm)", "WINDOW_H / 2"
    p.extrude(p.polys(f"Mat half {side}", [[(x0, f"-{y1}"), (x1, f"-{y1}"), (x1, y1), (x0, y1),
                                            (x0, yw), (xw, yw), (xw, f"-{yw}"), (x0, f"-{yw}")]]), "-MAT_T", "0 mm")
    return p


def screw_places(d, param, small):
    """Screws on the small (A) or the large (B) side of a joint."""
    val = {q.name: q.value for q in d.userParameters}
    out = []
    for row, y in (("TOP", "SCREW_Y"), ("BOTTOM", "-SCREW_Y")):
        i = 1
        while f"SCREW_{row}_X{i}" in val:
            n = f"SCREW_{row}_X{i}"
            if (val[n] < val[param]) == small:
                out.append((n, y))
            i += 1
    return out


def holder(d, side):
    small = side == "A"
    p = Part(d, f"Holder {side}")
    s = "-" if small else ""
    j = "RING_SPLIT_X " + ("- JOINT_PLAY" if small else "+ JOINT_PLAY")
    out, inn = f"{s}RING_W / 2", f"{s}POCKET_W / 2"
    body = p.extrude(p.polys("Outline", [[(j, "-RING_H / 2"), (out, "-RING_H / 2"), (out, "RING_H / 2"), (j, "RING_H / 2"),
                                          (j, "POCKET_H / 2"), (inn, "POCKET_H / 2"), (inn, "-POCKET_H / 2"),
                                          (j, "-POCKET_H / 2")]]), "0 mm", "COVER_IN_Z", name=f"Holder {side}").bodies.item(0)
    # Hollow out the strips above and below the screen. The front stays closed.
    a = f"{j} {'-' if small else '+'} RING_INNER_WALL"
    b = f"{s}(RING_W / 2 - RING_INNER_WALL)"
    lo, hi = "(POCKET_H / 2 + RING_INNER_WALL)", "(RING_H / 2 - RING_WALL)"
    x1, x2 = (b, a) if small else (a, b)
    p.boxes("Hollow strips", [(x1, x2, lo, hi), (x1, x2, f"-{hi}", f"-{lo}")], "RING_FLOOR", "COVER_IN_Z", CUT, body)
    e = "(POCKET_H / 2 - 0.5 mm)"
    p.boxes("Low walls by the screen", [(x1, x2, e, f"{lo} + 0.01 mm"), (x1, x2, f"-{lo} - 0.01 mm", f"-{e}")],
            "RING_INNER_TOP", "COVER_IN_Z", CUT, body)
    if not small:
        p.box("Cable gap", "CABLE_GAP_X1", "CABLE_GAP_X2", f"-{lo} - 0.01 mm", f"-{e}", "RING_FLOOR", "RING_INNER_TOP", CUT, body)
        wall = "-(RING_H / 2 - RING_WALL) - 0.2 mm"
        in_wall = "-(POCKET_H / 2 + RING_INNER_WALL) + 0.2 mm"
        end, bx = "BOARD_END_X", "BOARD_X"
        # Ledges that the board lies on, along both long edges.
        p.boxes("Board ledges", [
            (f"{bx} - 2 mm", f"{end} + 2 mm", wall, "BOARD_Y + BOARD_LEDGE"),
            (f"{bx} - 2 mm", f"{bx} + 13 mm", "BOARD_TOP_Y - BOARD_LEDGE", in_wall),
            (f"{end} - 18 mm", f"{end} + 2 mm", "BOARD_TOP_Y - BOARD_LEDGE", in_wall)],
            "RING_FLOOR", "BOARD_Z", JOIN, body)
        # Rims that stop it from sliding, level with its back. The card passes above them.
        # They start at the floor, so nothing hangs in the air while printing.
        p.boxes("Board rims", [
            (f"{bx} - 2 mm", f"{bx} - BOARD_PLAY", wall, "BOARD_Y + 4 mm"),
            (f"{end} + BOARD_PLAY", f"{end} + 2 mm", wall, "BOARD_Y + 3.4 mm"),
            (f"{bx} - 2 mm", f"{bx} - BOARD_PLAY", "BOARD_TOP_Y - 4 mm", in_wall),
            (f"{end} + BOARD_PLAY", f"{end} + 2 mm", "BOARD_TOP_Y - 3.4 mm", in_wall)],
            "RING_FLOOR", "PCB_BACK_Z", JOIN, body)
        p.boxes("Board side rims", [
            (f"{bx} - 1 mm", f"{bx} + 13 mm", "BOARD_TOP_Y + BOARD_PLAY", in_wall),
            (f"{end} - 18 mm", f"{end} + 1 mm", "BOARD_TOP_Y + BOARD_PLAY", in_wall)],
            "BOARD_Z", "PCB_BACK_Z", JOIN, body)
    places = screw_places(d, "RING_SPLIT_X", small)
    p.rods("Screw posts", places, "BOSS_D", "RING_FLOOR", "COVER_IN_Z", JOIN, body)
    p.rods("Screw holes M3", places, "PILOT_D", "COVER_IN_Z - PILOT_DEPTH", "COVER_IN_Z", CUT, body)
    p.round_corners(body, [(out, "RING_H / 2"), (out, "-RING_H / 2")], "CORNER_R")
    return p


def cover(d, side):
    small = side == "A"
    p = Part(d, f"Cover {side}")
    s = "-" if small else ""
    j = "COVER_SPLIT_X " + ("- JOINT_PLAY" if small else "+ JOINT_PLAY")
    out = f"{s}RING_W / 2"
    body = p.box(f"Cover {side}", *((out, j) if small else (j, out)), "-RING_H / 2", "RING_H / 2",
                 "COVER_IN_Z", "COVER_OUT_Z").bodies.item(0)
    post = [("POST_CORNER_X2" if small else "POST_CORNER_X1", y) for y in ("POST_CORNER_Y", "-POST_CORNER_Y")]
    p.rods("Spacers to the screen", post, "BOSS_D", "SCREEN_T", "COVER_IN_Z", JOIN, body)
    p.rods("Screw holes M2.5", post, "M25_HOLE", "SCREEN_T - 1 mm", "COVER_OUT_Z + 1 mm", CUT, body)
    p.rods("Screw holes M3", screw_places(d, "COVER_SPLIT_X", small), "M3_HOLE",
           "COVER_IN_Z - 1 mm", "COVER_OUT_Z + 1 mm", CUT, body)
    r1, r2 = (f"{j} - 2 mm", j) if small else (j, f"{j} + 2 mm")
    p.box("Stiffening rib", r1, r2, "-60 mm", "60 mm", "COVER_IN_Z - 4 mm", "COVER_IN_Z", JOIN, body)
    if small:
        p.slots("Slots above", body, "-112 mm", "42 mm", "SLOT_L", 8)
        p.slots("Slots below", body, "-112 mm", "-42 mm", "SLOT_L", 8)
    else:
        p.slots("Slots above left", body, "-36 mm", "42 mm", "SLOT_L", 3)
        p.slots("Slots above right", body, "52 mm", "42 mm", "SLOT_L", 8)
        p.slots("Slots below", body, "-36 mm", "-42 mm", "SLOT_L", 19)
        p.slots("Slots at the board", body, "4 mm", "BOARD_MID_Y", "15 mm", 6)
        p.box("Card and USB-C opening", "CARD_WIN_X1", "CARD_WIN_X2", "CARD_WIN_Y1", "CARD_WIN_Y2",
              "COVER_IN_Z - 1 mm", "COVER_OUT_Z + 1 mm", CUT, body)
        p.boxes("Cable tie slots", [("101.5 mm", "103.5 mm", f"BOARD_MID_Y {t} 5 mm - 2 mm", f"BOARD_MID_Y {t} 5 mm + 2 mm")
                                    for t in "-+"], "COVER_IN_Z - 1 mm", "COVER_OUT_Z + 1 mm", CUT, body)
        p.boxes("Ribs that hold the board", [
            (x1, x2, y1, y2) for x1, x2 in (("BOARD_X + 2 mm", "BOARD_X + 12 mm"), ("36 mm", "46 mm"))
            for y1, y2 in (("BOARD_Y + 0.1 mm", "BOARD_Y + 1.4 mm"), ("BOARD_TOP_Y - 1.4 mm", "BOARD_TOP_Y - 0.1 mm"))],
            "PCB_BACK_Z + RIB_PLAY", "COVER_IN_Z", JOIN, body)
        # Four nuts for the stand, pressed in from the inside.
        nuts = [(f"MOUNT_X {a} MOUNT_PITCH / 2", f"MOUNT_Y {b} MOUNT_PITCH / 2") for a in "-+" for b in "-+"]
        p.rods("Nut holders", nuts, "NUT_AF / cos(30 deg) + 3 mm", "COVER_IN_Z - NUT_T - 0.4 mm", "COVER_IN_Z", JOIN, body)
        hexes = []
        for x, y in nuts:
            q, h = "NUT_AF / cos(30 deg) / 2", "NUT_AF / 2"
            hexes.append([(f"{x} + {q}", y), (f"{x} + {q} / 2", f"{y} + {h}"), (f"{x} - {q} / 2", f"{y} + {h}"),
                          (f"{x} - {q}", y), (f"{x} - {q} / 2", f"{y} - {h}"), (f"{x} + {q} / 2", f"{y} - {h}")])
        p.extrude(p.polys("Nut pockets", hexes), "COVER_IN_Z - NUT_T - 0.4 mm", "COVER_IN_Z", CUT, body)
        p.rods("Stand screw holes", nuts, "M3_HOLE", "COVER_IN_Z - 1 mm", "COVER_OUT_Z + 1 mm", CUT, body)
    p.round_corners(body, [(out, "RING_H / 2"), (out, "-RING_H / 2")], "CORNER_R")
    return p


def stand(d):
    """Fits in landscape and, turned a quarter, in portrait. Printed lying on its side."""
    p = Part(d, "Stand")
    table = lambda w: f"STAND_DOWN - ({w} + STICKS_OUT) * tan(STAND_LEAN)"   # noqa: E731
    z = lambda w: f"COVER_OUT_Z + {w}"                                        # noqa: E731
    pts = [("-26 mm", "0 mm"), ("33 mm", "0 mm"), (table("STAND_REACH"), "STAND_REACH"),
           (table("(STAND_REACH + STAND_FOOT)"), "STAND_REACH + STAND_FOOT"), ("27 mm", "STAND_PLATE_T"),
           ("-26 mm", "STAND_PLATE_T")]
    sk = p.polys("Side view", [[(f"MOUNT_Y - ({v})", z(w)) for v, w in pts]], "yz")
    body = p.extrude(sk, "MOUNT_X - STAND_W / 2", "MOUNT_X + STAND_W / 2", name="Stand").bodies.item(0)
    holes = [(f"MOUNT_X {a} MOUNT_PITCH / 2", f"MOUNT_Y {b} MOUNT_PITCH / 2") for a in "-+" for b in "-+"]
    p.rods("Screw holes", holes, "M3_HOLE", "COVER_OUT_Z - 1 mm", "COVER_OUT_Z + STAND_PLATE_T + 0.5 mm", CUT, body)
    return p


def clip(d):
    """Holds the cover in the store frame. Works while the cover sticks out (STICKS_OUT above 0)."""
    m = core.Matrix3D.create()
    m.translation = core.Vector3D.create(-8, 0, 0)
    p = Part(d, "Frame clip", m)
    y0, zc, zf = "FRAME_H / 2", "COVER_OUT_Z", "FRAME_BACK_Z"
    sk = p.polys("Side view", [[(f"{y0} - CLIP_TAB", zc), (y0, zc), (y0, zf), (f"{y0} + CLIP_FOOT", zf),
                                (f"{y0} + CLIP_FOOT", f"{zf} + CLIP_T"), (f"{y0} + CLIP_T", f"{zf} + CLIP_T"),
                                (f"{y0} + CLIP_T", f"{zc} + CLIP_T"), (f"{y0} - CLIP_TAB", f"{zc} + CLIP_T")]], "yz")
    body = p.extrude(sk, "-CLIP_W / 2", "CLIP_W / 2", name="Frame clip").bodies.item(0)
    p.rods("Wood screw hole", [("0 mm", f"{y0} + 8.5 mm")], "CLIP_HOLE", f"{zf} - 1 mm", f"{zf} + CLIP_T + 1 mm", CUT, body)
    occ = d.rootComponent.occurrences
    for x, turn in ((8, False), (-8, True), (11.2, True)):
        m = core.Matrix3D.create()
        if turn:
            m.setToRotation(3.141592653589793, core.Vector3D.create(0, 0, 1), core.Point3D.create(0, 0, 0))
        m.translation = core.Vector3D.create(x, 0, 0)
        occ.addExistingComponent(p.c, m)
    return p


# --- Build --------------------------------------------------------------------
COLOURS = {"REF store frame (guess)": (92, 66, 48), "Mat": (245, 243, 238), "Mat to print A": (245, 243, 238),
           "Mat to print B": (235, 233, 228), "Holder A": (170, 178, 186), "Holder B": (150, 160, 170),
           "Cover A": (70, 78, 88), "Cover B": (84, 93, 104), "Stand": (70, 78, 88), "Frame clip": (200, 140, 60)}
BODY_COLOURS = {"Glass": (12, 12, 14), "Metal back": (200, 204, 208), "Picture landscape": (240, 240, 240), "Picture portrait": (240, 240, 240),
                "Circuit board": (30, 110, 70), "microSD card": (210, 60, 50), "USB-C plug": (235, 235, 235)}


def paint(d):
    app = core.Application.get()
    base = None
    for lib in app.materialLibraries:
        for a in lib.appearances:
            if a.name in ("Plastic - Matte (White)", "Plastic - Matte (Generic)", "Plastic - Matte (Gray)"):
                base = a
                break
        if base:
            break
    if not base:
        return "no base appearance found"
    made = {}

    def colour(rgb):
        if rgb not in made:
            n = "Frame %d %d %d" % rgb
            a = d.appearances.itemByName(n) or d.appearances.addByCopy(base, n)
            for q in a.appearanceProperties:
                cp = core.ColorProperty.cast(q)
                if cp and not cp.isReadOnly:
                    cp.value = core.Color.create(*rgb, 255)
            made[rgb] = a
        return made[rgb]

    for c in d.allComponents:
        for b in c.bRepBodies:
            rgb = BODY_COLOURS.get(b.name) or COLOURS.get(c.name) or (120, 120, 120)
            b.appearance = colour(rgb)
    return base.name


def clear(d):
    """Empties the design, but only if this script made it."""
    ours = [q for q in d.userParameters if q.comment.startswith(MARK)]
    if d.rootComponent.occurrences.count == 0 and not ours and d.timeline.count == 0:
        return
    if not ours:
        raise RuntimeError("This design was not made by this script. Open an empty design first.")
    d.timeline.moveToBeginning()
    d.timeline.deleteAllAfterMarker()
    left = list(d.userParameters)
    while left:     # a parameter can only go once nothing uses it
        rest = [q for q in left if not q.deleteMe()]
        if len(rest) == len(left):
            raise RuntimeError(f"could not remove {[q.name for q in rest][:5]}")
        left = rest


def build():
    d = fusion.Design.cast(core.Application.get().activeProduct)
    if not d:
        raise RuntimeError("Open an empty design first.")
    clear(d)
    d.designType = fusion.DesignTypes.ParametricDesignType
    # New designs start as a "part", which can hold only one component.
    if d.designIntent == fusion.DesignIntentTypes.PartDesignIntentType:
        d.designIntent = fusion.DesignIntentTypes.HybridDesignIntentType
    add_parameters(d)
    parts = [store_frame(d), mat(d), screen(d), board(d), holder(d, "A"), holder(d, "B"),
             cover(d, "A"), cover(d, "B"), stand(d), clip(d), mat_half(d, "A"), mat_half(d, "B")]
    for q in parts[-2:]:
        q.occ.isLightBulbOn = False
    # A second copy of the stand, in its portrait place. Hidden.
    mx, my = (d.userParameters.itemByName(n).value for n in ("MOUNT_X", "MOUNT_Y"))
    m = core.Matrix3D.create()
    m.setToRotation(1.5707963267948966, core.Vector3D.create(0, 0, 1), core.Point3D.create(mx, my, 0))
    d.rootComponent.occurrences.addExistingComponent(parts[8].c, m).isLightBulbOn = False
    print("colours:", paint(d))
    report(d)
    return d


def report(d):
    bad = [(t.name, t.errorOrWarningMessage) for t in d.timeline
           if t.healthState != fusion.FeatureHealthStates.HealthyFeatureHealthState]
    print("timeline", d.timeline.count, "problems", bad)
    for c in d.allComponents:
        if c == d.rootComponent:
            continue
        sizes = []
        for b in c.bRepBodies:
            q = b.boundingBox
            sizes.append("%s %.1f x %.1f x %.1f" % (b.name, *((getattr(q.maxPoint, a) - getattr(q.minPoint, a)) * 10
                                                              for a in "xyz")))
        print(c.name, "|", "; ".join(sizes))


# --- Pictures -------------------------------------------------------------------
REFS = ("REF store frame (guess)", "REF screen", "REF main board")
VIEWS = {  # file name: (looking from, up, looking at in mm, height shown in mm, parts, stand place)
    "front-landscape": ((-0.35, 0.18, -1), (0, 1, 0), (0, -5, 0), 300, None, "landscape"),
    "front-portrait": ((-0.10, -0.40, -1), (-1, 0, 0), (5, 0, 0), 340, None, "portrait"),
    "back-landscape": ((0.45, 0.25, 1), (0, 1, 0), (0, -10, 10), 320, None, "landscape"),
    "back-portrait": ((-0.25, 0.45, 1), (-1, 0, 0), (10, 0, 10), 350, None, "portrait"),
    "card-opening": ((0.25, 0.35, 1), (0, 1, 0), (70, -86, 14), 75, None, None),
    "inside": ((0.25, 0.30, 1), (0, 1, 0), (0, 0, 5), 270,
               ("REF store frame (guess)", "Mat", "REF screen", "REF main board", "Holder A", "Holder B"), None),
}


def pictures(folder, names=None, size=(1600, 1200)):
    app = core.Application.get()
    d = fusion.Design.cast(app.activeProduct)
    root, vp = d.rootComponent, app.activeViewport
    style, before = vp.visualStyle, [(o, o.isLightBulbOn) for o in root.occurrences]
    vp.visualStyle = core.VisualStyles.ShadedWithVisibleEdgesOnlyVisualStyle
    grid = [q for q in core.ListControlDefinition.cast(app.userInterface.commandDefinitions.itemById(
        "ViewLayoutGridCommand").controlDefinition).listItems if q.name == "Layout Grid"][0]
    grid_before, grid.isSelected = grid.isSelected, False
    photos = {b.name: b for c in d.allComponents for b in c.bRepBodies if b.name.startswith("Picture ")}
    for name in names or VIEWS:
        eye, up, at, high, parts, place = VIEWS[name]
        stands = 0
        for o in root.occurrences:
            n = o.component.name
            if n == "Stand":
                stands += 1
                on = place == ("landscape" if stands == 1 else "portrait")
            else:
                on = n in parts if parts else not n.startswith("Mat to print")
            o.isLightBulbOn = on
        for n, b in photos.items():
            b.isLightBulbOn = n == ("Picture portrait" if place == "portrait" else "Picture landscape")
        cam = vp.camera
        cam.isSmoothTransition = False
        cam.cameraType = core.CameraTypes.OrthographicCameraType
        t = core.Point3D.create(*(v / 10 for v in at))
        cam.target = t
        cam.eye = core.Point3D.create(t.x + eye[0] * 60, t.y + eye[1] * 60, t.z + eye[2] * 60)
        cam.upVector = core.Vector3D.create(*up)
        cam.setExtents(high / 10 * size[0] / size[1], high / 10)
        vp.camera = cam
        vp.refresh()
        adsk_events()
        opt = core.SaveImageFileOptions.create(str(pathlib.Path(folder) / f"{name}.png"))
        opt.width, opt.height = size
        opt.isAntiAliased, opt.isBackgroundTransparent = True, False
        print(name, vp.saveAsImageFileWithOptions(opt))
    for o, on in before:
        o.isLightBulbOn = on
    for n, b in photos.items():
        b.isLightBulbOn = n == "Picture landscape"
    grid.isSelected = grid_before
    vp.visualStyle = style


def adsk_events():
    import adsk
    adsk.doEvents()
