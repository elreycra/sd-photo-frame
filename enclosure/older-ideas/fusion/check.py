"""Checks the model in Fusion against Waveshare's own 3D models.

Download both files yourself, they are Waveshare's and not part of this repo. Links are in
../NOTES.md. Then run real_parts(screen_file, board_file) inside Fusion, with the model
from build.py open. The files open as temporary documents, which are closed again.

Opening Waveshare's files is the slow part. Give a cache folder outside this repo and the
second run skips it. Fusion runs one script at a time, so run the steps one by one:
real_parts(..., steps=("screen",)), then "board", then "pushed".
"""
import math
import os
import time

import adsk.core as core
import adsk.fusion as fusion


def _matrix(rows):
    m = core.Matrix3D.create()
    for i, r in enumerate(rows):
        for j, v in enumerate(r):
            m.setCell(i, j, v)
    return m


def _load(path, m, cache=None):
    """All solids of a STEP file as (name, body), turned into our axes."""
    app, tm = core.Application.get(), fusion.TemporaryBRepManager.get()
    kept = os.path.join(cache, os.path.basename(path)) if cache else None
    if kept and os.path.exists(kept + ".names"):
        names = open(kept + ".names").read().split("\n")
        bodies = list(tm.createFromFile(kept + ".smt"))
        if len(names) != len(bodies):
            raise RuntimeError("the cache is damaged, delete it")
        for b in bodies:
            tm.transform(b, m)
        return list(zip(names, bodies))
    doc = app.importManager.importToNewDocument(app.importManager.createSTEPImportOptions(path))
    got = []
    try:
        root = fusion.Design.cast(doc.products.itemByProductType("DesignProductType")).rootComponent
        bodies = [(root.name, b) for b in root.bRepBodies]
        bodies += [(o.component.name, b) for o in root.allOccurrences for b in o.bRepBodies]
        got = [(n, tm.copy(b)) for n, b in bodies]
    finally:
        doc.close(False)
    if kept:
        if not tm.exportToFile([b for _, b in got], kept + ".smt"):
            raise RuntimeError("could not write the cache")
        open(kept + ".names", "w").write("\n".join(n for n, _ in got))
    for _, b in got:
        tm.transform(b, m)
    return got


def _box(body, shift=(0, 0, 0)):
    b = body.boundingBox
    lo, hi = b.minPoint, b.maxPoint
    s = [v / 10 for v in shift]
    return (lo.x + s[0], lo.y + s[1], lo.z + s[2], hi.x + s[0], hi.y + s[1], hi.z + s[2])


def _near(a, b):
    return all(a[i] <= b[i + 3] and b[i] <= a[i + 3] for i in range(3))


def _clashes(a_list, b_list, shift=(0, 0, 0), least=0.001):
    """Overlaps above `least` cubic mm. shift moves the first list, in mm."""
    tm, found = fusion.TemporaryBRepManager.get(), []
    m = core.Matrix3D.create()
    m.translation = core.Vector3D.create(*(v / 10 for v in shift))
    boxes = [(nb, b, _box(b)) for nb, b in b_list]
    for na, a in a_list:
        here, total = _box(a, shift), {}
        for nb, b, box in boxes:
            if not _near(here, box):        # cheap test first, most pairs stop here
                continue
            t = tm.copy(a)
            if any(shift):
                tm.transform(t, m)
            if not tm.booleanOperation(t, b, fusion.BooleanTypes.IntersectionBooleanType):
                raise RuntimeError(f"could not compare {na} and {nb}")
            if t.faces.count:
                total[nb] = total.get(nb, 0) + t.volume * 1000
        found += [(na[-36:], nb, round(v, 3)) for nb, v in total.items() if v > least]
    return found


def our_bodies(design, refs=False):
    tm = fusion.TemporaryBRepManager.get()
    return [(o.component.name, tm.copy(b)) for o in design.rootComponent.occurrences for b in o.bRepBodies
            if not o.component.name.startswith("Mat to") and not b.name.startswith("Picture")
            and (refs or not o.component.name.startswith("REF"))]


def real_parts(screen_file, board_file, cache=None, steps=("screen", "board", "pushed")):
    app = core.Application.get()
    main = app.activeDocument
    d = fusion.Design.cast(app.activeProduct)
    size = {q.name: q.value for q in d.userParameters}
    ours, start = our_bodies(d), time.time()

    def say(*what):
        print(f"[{time.time() - start:.0f} s]", *what)

    # From Waveshare's axes to ours. See params.py for how both parts lie.
    board = _load(board_file, _matrix([[0, 1, 0, size["BOARD_X"]], [1, 0, 0, size["BOARD_Y"]], [0, 0, -1, size["BOARD_Z"]]]), cache)
    board = [q for q in board if "PIN_HEADER" not in q[0].upper()]     # we use the version without pins
    parts = [q for q in board if not q[0].startswith("BOARD-")]        # everything soldered onto it
    say(len(board), "board solids ready")
    if "screen" in steps:
        screen = _load(screen_file, _matrix([[0, -1, 0, 0], [-1, 0, 0, 0], [0, 0, -1, 0.48]]), cache)
        say(len(screen), "screen solids ready")
        say("screen:", _clashes(screen, ours) or "no clashes")
        say("board and screen:", _clashes(board, screen) or "no clashes")
    main.activate()
    if "board" in steps:
        say("board:", _clashes(board, ours) or "no clashes")
        moved = _clashes(board, ours, (0, 0, -3))
        say("control, board 3 mm too far forward:", f"{len(moved)} clashes, as it should" if moved else "NOT CAUGHT, check is broken")
    if "pushed" in steps:
        play, ours = size["BOARD_PLAY"] * 10, _around(ours, parts)
        say("near the board:", sorted({n for n, _ in ours}), "in", len(ours), "cells")
        for s in ((play, 0, 0), (-play, 0, 0), (0, play, 0), (0, -play, 0), (0, 0, size["RIB_PLAY"] * 10)):
            say("soldered parts with the board pushed", s, ":", _clashes(parts, ours, s) or "no clashes")
        say("control, pushed 2 mm too far:", _clashes(parts, ours, (2, 0, 0)) or "NOT CAUGHT, check is broken")
    say("open documents:", [app.documents.item(i).name for i in range(app.documents.count)])


def _around(bodies, others, spare=4, cell=6):
    """The piece of each body near the others, `spare` mm further on every side, cut into
    cells of `cell` mm. Same answer for small moves, but most pairs can then be skipped on
    their boxes alone instead of comparing every part with a whole holder."""
    tm, out = fusion.TemporaryBRepManager.get(), []
    all_b = [_box(b) for _, b in others]
    lo = [min(b[i] for b in all_b) - spare / 10 for i in range(3)]
    hi = [max(b[i + 3] for b in all_b) + spare / 10 for i in range(3)]

    def cut(body, lo, hi):
        t = tm.copy(body)
        block = tm.createBox(core.OrientedBoundingBox3D.create(
            core.Point3D.create(*((lo[i] + hi[i]) / 2 for i in range(3))), core.Vector3D.create(1, 0, 0),
            core.Vector3D.create(0, 1, 0), *(hi[i] - lo[i] for i in range(3))))
        if not tm.booleanOperation(t, block, fusion.BooleanTypes.IntersectionBooleanType):
            raise RuntimeError("could not cut a part")
        return t if t.faces.count else None

    nx, ny = (math.ceil((hi[i] - lo[i]) * 10 / cell) for i in (0, 1))
    dx, dy = (hi[0] - lo[0]) / nx, (hi[1] - lo[1]) / ny
    for n, b in bodies:
        near = cut(b, lo, hi) if _near(_box(b), (*lo, *hi)) else None
        if not near:
            continue
        pieces, full = [], near.volume
        for i in range(nx):
            for j in range(ny):
                q = cut(near, (lo[0] + i * dx, lo[1] + j * dy, lo[2]), (lo[0] + (i + 1) * dx, lo[1] + (j + 1) * dy, hi[2]))
                if q:
                    pieces.append((n, q))
        if abs(sum(q.volume for _, q in pieces) - full) > 1e-6 * full:
            raise RuntimeError(f"the cells of {n} do not add up")
        out += pieces
    return out


def own_parts():
    """Our parts and the stand-ins against each other, and every part in one piece."""
    d = fusion.Design.cast(core.Application.get().activeProduct)
    for c in d.allComponents:
        for b in c.bRepBodies:
            if b.lumps.count != 1 or not b.isSolid:
                print("NOT IN ONE PIECE:", c.name, b.name)
    all_b = our_bodies(d, True)
    found = []
    for i, a in enumerate(all_b):
        rest = [q for q in all_b[i + 1:] if not (a[0] == "Stand" and q[0] == "Stand")]
        found += _clashes([a], rest)
    print("own parts:", len(all_b), "bodies,", found or "no clashes")
    return not found


def other_sizes(cases):
    """Changes parameters in Fusion, looks for trouble, and puts them back."""
    d = fusion.Design.cast(core.Application.get().activeProduct)
    ok = fusion.FeatureHealthStates.HealthyFeatureHealthState

    def change(values):
        if not d.modifyParameters([d.userParameters.itemByName(n) for n in values],
                                  [core.ValueInput.createByString(v) for v in values.values()]):
            raise RuntimeError(f"Fusion did not accept {values}")

    for case in cases:
        before = {n: d.userParameters.itemByName(n).expression for n in case}
        change(case)
        bad = [(t.name, t.errorOrWarningMessage) for t in d.timeline if t.healthState != ok]
        print(case, "| broken steps:", bad or "none", end=" | ")
        own_parts()
        change(before)
