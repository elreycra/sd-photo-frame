"""Looks for parts in each other's way. Run inside Fusion, with the model from build.py open.

still()        compares every part with every other one, in landscape and in portrait, with the
               USB-C cable in place, standing and on a wall
ribbon(screen, board, cache)   the wide cable from the screen to the board, in its loose loops. Waveshare's
               models are optional, see real()
grip()         looks for screw holes that something cuts open, and for screws that are too long
moves()        builds the frame step by step, takes the card out and turns the leg
real(screen, board)   the same parts against Waveshare's own 3D models. Download both files
               yourself, they are Waveshare's and not part of this repo. Links are in ../NOTES.md
Prints overlaps above half a cubic mm. The springy tip of the leg presses on the back on purpose.
"""
import importlib.util
import math
import os
import pathlib

import adsk.core as core
import adsk.fusion as fusion

HERE = pathlib.Path(__file__).resolve().parent
RAILS = ("Rail top", "Rail bottom", "Rail left", "Rail right")
OURS = RAILS + ("Back left", "Back right", "Board tray", "Disc", "Leg")


def _module(name):
    spec = importlib.util.spec_from_file_location(f"frame_{name}", HERE / f"{name}.py")
    m = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(m)
    return m


def _matrix(rows):
    m = core.Matrix3D.create()
    for i, r in enumerate(rows):
        for j, v in enumerate(r):
            m.setCell(i, j, v)
    return m


class Kit:
    """Loose copies of all parts of the open model, to move around freely. Millimetres."""

    def __init__(self):
        self.tm = fusion.TemporaryBRepManager.get()
        self.d = fusion.Design.cast(core.Application.get().activeProduct)
        self.size = {q.name: q.value * 10 for q in self.d.userParameters}
        self.parts = {c.name: [(b.name, self.tm.copy(b)) for b in c.bRepBodies] for c in self.d.allComponents if c != self.d.rootComponent}
        loose = self.parts.pop("REF card and plug")
        self.parts["card"], self.parts["plug"] = [q for q in loose if "SD" in q[0]], [q for q in loose if "USB" in q[0]]
        z, s = self.size["BACK_Z"], self.size
        self.parts["screw heads"] = [("head", self.rod((x, y, z), (x, y, z + s["SCREW_HEAD_T"]), s["SCREW_HEAD_D"])) for x, y in self.screws()]

    def screws(self):
        s = self.size
        return [(s[f"POST_CORNER_X_{i}"], k * s["POST_CORNER_Y"]) for i in (1, 2) for k in (1, -1)] + \
               [(s["POST_MIDDLE_X_2"], s["POST_MIDDLE_Y"]), (s["POST_MIDDLE_X_2"], -s["POST_MIDDLE_Y"]), (s["POST_MIDDLE_X_1"], -s["POST_MIDDLE_Y"])]

    def rod(self, a, b, d):
        p = [core.Point3D.create(*(v / 10 for v in q)) for q in (a, b)]
        return self.tm.createCylinderOrCone(p[0], d / 20, p[1], d / 20)

    def tube(self, pts, d):
        out = [self.rod(a, b, d) for a, b in zip(pts, pts[1:])]
        return out + [self.tm.createSphere(core.Point3D.create(*(v / 10 for v in a)), d / 20) for a in pts[1:-1]]

    def moved(self, name, x=0, y=0, z=0, turn=0):
        """turn is around the middle of the disc."""
        c, s, u, v = math.cos(math.radians(turn)), math.sin(math.radians(turn)), self.size["HUB_X"] / 10, self.size["HUB_Y"] / 10
        m = _matrix([[c, -s, 0, u - c * u + s * v + x / 10], [s, c, 0, v - s * u - c * v + y / 10], [0, 0, 1, z / 10]])
        out = []
        for n, b in self.parts[name]:
            b = self.tm.copy(b)
            self.tm.transform(b, m)
            out.append((n, b))
        return out

    def clash(self, a_list, b_list):
        v = 0.0
        for _, a in a_list:
            for _, b in b_list:
                if a.boundingBox.intersects(b.boundingBox):
                    t = self.tm.copy(a)
                    if not self.tm.booleanOperation(t, b, fusion.BooleanTypes.IntersectionBooleanType):
                        raise RuntimeError("could not compare")
                    v += t.volume * 1000 if t.faces.count else 0
        return v

    def path(self, what, name, places, others, least=0.5):
        """Moves one part along places, each a dict for moved()."""
        found = {}
        for q in places:
            now = self.moved(name, **q)
            for o in others:
                v = self.clash(now, self.parts[o])
                if v > least and v > found.get(o, (0,))[0]:
                    found[o] = (round(v, 1), q)
        print(f"{what}:", found or "free")
        return found


def grip():
    """Plastic around every screw, from the thread up to the head, and the room below its tip. Below 95 percent a hole is cut open."""
    k, weak, short = Kit(), [], []
    z1, z2 = k.size["TAB_Z"] + 0.1, k.size["BACK_Z"] - 0.1
    for x, y in k.screws():
        ring = k.rod((x, y, z1), (x, y, z2), k.size["SCREW_HEAD_D"])
        k.tm.booleanOperation(ring, k.rod((x, y, z1), (x, y, z2), k.size["SCREW_HOLE"]), fusion.BooleanTypes.DifferenceBooleanType)
        full = ring.volume * 1000
        part = sum(k.clash([("ring", ring)], k.parts[o]) for o in OURS if o not in ("Leg", "Disc")) / full * 100
        seat, r = k.size["BACK_Z"] + 2, (k.size["SCREW_HOLE"] + k.size["SCREW_HEAD_D"]) / 40      # where the head comes to rest
        spots = [core.Point3D.create(x / 10 + r * a, y / 10 + r * b, 0) for a, b in ((1, 0), (-1, 0), (0, 1), (0, -1))]
        bodies = [b for o in OURS if o not in ("Leg", "Disc") for _, b in k.parts[o]]

        def plastic_at(z):
            for q in spots:
                q.z = z / 10
            return any(b.pointContainment(q) == fusion.PointContainment.PointInsidePointContainment for b in bodies for q in spots)
        while seat > z1 and not plastic_at(seat - 0.01):
            seat -= 0.02
        room = k.size["SCREEN_THREAD"] - (k.size["SCREW_L"] - (seat - k.size["SCREEN_T"]))
        thin = room - 2 * 0.2 - (k.size["TAB_Z"] - k.size["SCREEN_T"])                             # both layers 0.2 mm thinner, no play left
        print(f"Screw at ({x:.1f}, {y:.1f}): plastic around it {part:.0f} %, {seat - k.size['SCREEN_T']:.1f} mm to the post, {room:.1f} mm below its tip, {thin:.1f} mm if the plastic prints 0.2 mm thinner")
        weak += [(x, y)] if part < 95 else []
        short += [(x, y)] if thin < 0.3 else []
    print("Screw holes cut open:", weak or "none")
    print("Screws with less than 0.3 mm below their tip:", short or "none")


def ribbon(screen=None, board=None, cache=None, least=0.05):
    """The wide cable on its way from the screen to the board, with RIBBON_AIR on both sides."""
    k, R = Kit(), _module("ribbon")
    kinds = {n: [b for _, b in k.parts[n]] for n in (*RAILS, "Back left", "Back right", "Board tray", "Disc", "card", "plug", "REF screen", "REF main board")}
    if screen:
        kinds["Waveshare's screen"] = [b for _, b in bought(k, "screen", screen, cache)]
    if board:
        kinds["Waveshare's board"] = [b for _, b in bought(k, "board", board, cache)]

    def room(b):
        a, z = b.boundingBox.minPoint, b.boundingBox.maxPoint
        return (a.x, a.y, a.z, z.x, z.y, z.z)
    for name, band in (("as drawn", R.way()), ("all of it used, first loop further out", R.full())):
        pieces = []
        for p, along, wide, up, size, broad in band.pieces():
            way = [core.Vector3D.create(*q) for q in (along, wide)]
            box = core.OrientedBoundingBox3D.create(core.Point3D.create(*(q / 10 for q in p)), *way, size / 10, broad / 10, (k.size["RIBBON_T"] + 2 * k.size["RIBBON_AIR"]) / 10)
            b = k.tm.createBox(box)
            pieces.append((p, b, room(b)))

        def hits(bodies):
            v, at = 0.0, []
            for b, r in [(b, room(b)) for b in bodies]:
                for p, piece, q in pieces:
                    if all(q[i] < r[i + 3] and r[i] < q[i + 3] for i in range(3)):
                        x = k.clash([("cable", piece)], [("part", b)])
                        if x > 1e-4:
                            v += x
                            at.append(p)
            return round(v, 2), at
        found = {}
        for n, bodies in kinds.items():
            v, at = hits(bodies)
            if v > least:
                found[n] = (v, [(round(min(p[i] for p in at)), round(max(p[i] for p in at))) for i in range(3)])
        print(f"Wide cable, {name}, {band.length:.0f} mm of {k.size['RIBBON_L']:.0f} mm, smallest bend {k.size['RIBBON_R']:.1f} mm, {len(pieces)} pieces against {', '.join(kinds)}:", found or "free")
        print("   Control, back 5 mm too close:", "found, the check works" if hits([b for _, b in k.moved("Back right", z=-5)])[0] > least else "NOT FOUND, the check is broken")


def still(least=0.5):
    k, st = Kit(), _module("stand")
    names = list(k.parts)
    found = [(a, b, round(k.clash(k.parts[a], k.parts[b]), 1)) for i, a in enumerate(names) for b in names[i + 1:]]
    print("All parts, landscape:", [q for q in found if q[2] > least] or "free")
    for way, turn in (("landscape", 0), ("portrait", 90)):
        wire = [("cable", b) for b in k.tube(st.standing(way)[1:], k.size["CABLE_D"])]
        stand = k.moved("Leg", turn=turn) + k.moved("Disc", turn=turn)
        found = [(o, round(k.clash(wire, k.parts[o]), 1)) for o in names if o not in ("Leg", "Disc", "plug")] + [("leg", round(k.clash(wire, stand), 1))]
        print(f"Cable, standing in {way}:", [q for q in found if q[1] > least] or "free")
        wire = [("cable", b) for b in k.tube(st.on_wall(way)[1:], k.size["CABLE_D"])]
        found = [(o, round(k.clash(wire, k.parts[o]), 1)) for o in names if o not in ("Leg", "plug")]
        print(f"Cable, on a wall in {way}:", [q for q in found if q[1] > least] or "free")
        far = max(q[2] for q in st.on_wall(way)) + k.size["CABLE_D"] / 2
        print(f"   it ends {k.size['RIM_Z'] - far:.1f} mm before the wall")


def moves():
    k = Kit()
    k.path("2 Tray into the bottom rail, from the inside", "Board tray", [dict(y=y) for y in range(0, 31, 3)], ("Rail bottom",))
    low = ("Rail bottom", "Board tray")
    k.path("3 Screen goes into the long rails, which lie 2 mm too far apart", "REF screen", [dict(y=2, z=z) for z in range(0, 25, 2)], low)
    k.path("3 Rails pushed together", "REF screen", [dict(y=y / 4) for y in range(0, 9)], low)
    for side, s in (("right", 1), ("left", -1)):
        k.path(f"4 Rail {side} slides in", f"Rail {side}", [dict(x=s * x) for x in range(0, 45, 3)], ("REF screen", "Rail top", "Rail bottom", "Board tray"))
    # All rails are in place. The board slides in at a slant of 45 degrees, its lower edge under the lip, then folds down.
    # Above about 55 degrees it would hit the tray and the bottom rail.
    pivot = (k.size["BOARD_Y"], k.size["PCB_BACK_Z"])
    worst = {}
    for angle, out in [(45, d) for d in range(16, 0, -2)] + [(a, 0) for a in range(45, -1, -3)]:
        c, s = math.cos(math.radians(angle)), math.sin(math.radians(angle))
        y0, z0 = (q / 10 for q in pivot)
        m = _matrix([[1, 0, 0, 0], [0, c, -s, y0 - c * y0 + s * z0 + c * out / 10], [0, s, c, z0 - s * y0 - c * z0 + s * out / 10]])
        for n, b in k.parts["REF main board"]:
            b = k.tm.copy(b)
            k.tm.transform(b, m)
            for o in ("Board tray", *RAILS, "REF screen"):
                v = k.clash([(n, b)], k.parts[o])
                if v > 0.5 and v > worst.get((o, n), (0,))[0]:
                    worst[(o, n)] = (round(v, 1), angle, out)
    print("5 Board slides into the tray at a slant and folds down, all rails in place:", worst or "free")
    k.path("1 Disc into the right back, the three nubs give way", "Disc", [dict(z=-z / 2) for z in range(0, 12)], ("Back right",), 0.1)
    fixed = ("REF screen", *RAILS, "Board tray", "REF main board", "card")
    for side in ("left", "right"):
        k.path(f"6 Back {side} goes on", f"Back {side}", [dict(z=z) for z in range(0, 25, 2)], fixed)
    down = k.size["SLIDE"] - 0.1
    k.path("8 Leg goes into the disc", "Leg", [dict(y=-down, z=z / 2) for z in range(0, 20)], ("Disc",), 0.1)
    k.path("8 Leg slides up, over the catch", "Leg", [dict(y=-down * q / 8) for q in range(0, 9)], ("Disc",), 0.1)
    every = tuple(q for q in k.parts if q not in ("Leg", "Disc"))
    k.path("9 Disc turns", "Disc", [dict(turn=a) for a in range(0, 91, 10)], every)
    k.path("9 Leg turns, only its tip presses on the back", "Leg", [dict(turn=a) for a in range(0, 91, 10)], every)
    k.path("Card comes out, plug in place", "card", [dict(x=x) for x in range(0, 7)] + [dict(x=6, z=z) for z in range(2, 20, 2)], tuple(q for q in k.parts if q not in ("card", "REF main board")))
    s = k.size
    x, y, z = s["BOARD_X"] + s["CARD_MOUTH_Y"] + 5, s["BOARD_MID_Y"], s["CARD_Z"] + 0.5
    for what, tip in (("card in", 0), ("card pulled out 6 mm", 6)):
        finger = [("finger", k.tube([(x + tip, y, z + 7.5), (x + tip + 12, y + 2, z + 25), (x + tip + 30, y + 4, z + 60)], 15)[i]) for i in range(3)]
        found = {o: round(k.clash(finger, k.parts[o]), 1) for o in OURS[:7]}
        print(f"Finger of 15 mm on the {what}:", {o: v for o, v in found.items() if v > 0.5} or "free")


def _load(path, m, cache):
    """All solids of a STEP file as (name, body), turned into our axes. The second run reads a cache."""
    app, tm = core.Application.get(), fusion.TemporaryBRepManager.get()
    kept = os.path.join(cache, os.path.basename(path))
    if os.path.exists(kept + ".names"):
        got = list(zip(open(kept + ".names").read().split("\n"), list(tm.createFromFile(kept + ".smt"))))
    else:
        doc = app.importManager.importToNewDocument(app.importManager.createSTEPImportOptions(path))
        try:
            root = fusion.Design.cast(doc.products.itemByProductType("DesignProductType")).rootComponent
            got = [(root.name, tm.copy(b)) for b in root.bRepBodies] + [(o.component.name, tm.copy(b)) for o in root.allOccurrences for b in o.bRepBodies]
        finally:
            doc.close(False)
        if not tm.exportToFile([b for _, b in got], kept + ".smt"):
            raise RuntimeError("could not write the cache")
        open(kept + ".names", "w").write("\n".join(n for n, _ in got))
    for _, b in got:
        tm.transform(b, m)
    return got


def bought(k, which, path, cache):
    """Waveshare's own model of the "screen" or the "board", in its place in the frame."""
    s = {n: v / 10 for n, v in k.size.items()}
    if which == "screen":
        return _load(path, _matrix([[0, -1, 0, 0], [-1, 0, 0, 0], [0, 0, -1, 0.48]]), cache)
    return [q for q in _load(path, _matrix([[0, 1, 0, s["BOARD_X"]], [1, 0, 0, s["BOARD_Y"]], [0, 0, -1, s["BOARD_Z"]]]), cache)
            if "PIN_HEADER" not in q[0].upper()]                        # we use the version without pins


def real(which, path, cache):
    """which is "screen" or "board"."""
    k = Kit()
    theirs = bought(k, which, path, cache)
    print(len(theirs), "solids in Waveshare's model of the", which)
    for o in OURS:
        found = [(n[-30:], round(k.clash([(n, b)], k.parts[o]), 2)) for n, b in theirs]
        print(f"   {o}:", [q for q in found if q[1] > 0.05] or "free")
    wrong = k.clash(theirs, k.moved("Board tray", z=3))
    print("   Control, tray 3 mm too far back:", "found, the check works" if wrong > 1 or which == "screen" else "NOT FOUND, the check is broken")
