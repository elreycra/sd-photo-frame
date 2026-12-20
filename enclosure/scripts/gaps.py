"""Measures the smallest gap between every two parts of the built frame.
Needs Pillow (pip install pillow), no Fusion:  python3 gaps.py FOLDER

FOLDER comes from export.in_place(), made inside Fusion: every part as one STL file, in its place
in the frame. The script cuts the frame into flat slices along x, y and z, draws every part in each
slice and looks how far one has to grow until it touches the next. So it finds every pair of
parts that sits closer than 0.4 mm, also the ones nobody thought of. It takes a few minutes.

How to read it: 0.000 means the two parts touch. Other gaps are right to about 0.03 mm, and a
slanted gap reads up to a third smaller than it is. Compare each line with the play in
../params.py. Two bought parts are not compared with each other. The springy tip of the leg
presses on the back on purpose.
"""
import importlib.util
import pathlib
import sys

from PIL import ImageChops

HERE = pathlib.Path(__file__).resolve().parent
PIXEL, REACH = 0.025, 0.4                    # mm
STEP = {"x": 0.5, "y": 0.5, "z": 0.25}       # mm between two slices
BEHIND = 24.0                                # behind this the leg stands alone


def _module(name):
    sys.dont_write_bytecode = True
    spec = importlib.util.spec_from_file_location(f"frame_{name}", HERE / f"{name}.py")
    m = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(m)
    return m


def measure(folder, quiet=False):
    """Returns {(part, part): (smallest gap, axis, slice, place in the slice, largest overlap in mm2)}."""
    stl, walls = _module("stl"), _module("walls")
    walls.PIXEL = PIXEL
    parts = {p.stem: stl.read(p) for p in sorted(pathlib.Path(folder).glob("*.stl"))}
    if not parts:
        raise SystemExit(f"no STL files in {folder}. Make them with export.in_place()")
    best = {}
    for axis, name in enumerate("xyz"):
        # Turn the parts so that the slices lie across z. The other two axes keep their order.
        turned = {n: [tuple((p[(axis + 1) % 3], p[(axis + 2) % 3], p[axis]) for p in t) for t in tri] for n, tri in parts.items()}
        spans = {n: [(min(p[2] for p in t), max(p[2] for p in t), t) for t in tri] for n, tri in turned.items()}
        lo = min(q[0] for s in spans.values() for q in s)
        hi = max(q[1] for s in spans.values() for q in s)
        z = lo + 0.0137                      # an odd start, so no face lies in a slice
        while z < (min(hi, BEHIND) if name == "z" else hi):
            here = {}
            for n, s in spans.items():
                tri = [t for a, b, t in s if a < z < b]
                loops = walls.outlines(tri, z) if tri else []
                if loops:
                    us, vs = [p[0] for lp in loops for p in lp], [p[1] for lp in loops for p in lp]
                    here[n] = (loops, (min(us), min(vs), max(us), max(vs)))
            names = list(here)
            for i, a in enumerate(names):
                for b in names[i + 1:]:
                    if a.startswith("ref-") and b.startswith("ref-"):
                        continue
                    (la, ba), (lb, bb) = here[a], here[b]
                    m = REACH + 0.2
                    u1, v1, u2, v2 = max(ba[0], bb[0]) - m, max(ba[1], bb[1]) - m, min(ba[2], bb[2]) + m, min(ba[3], bb[3]) + m
                    if u2 <= u1 or v2 <= v1:
                        continue
                    size = (int((u2 - u1) / PIXEL) + 21, int((v2 - v1) / PIXEL) + 21)
                    moved = lambda loops: [[(p[0] - u1, p[1] - v1) for p in lp] for lp in loops]        # noqa: E731
                    ia, ib = walls.picture(moved(la), size), walls.picture(moved(lb), size)
                    if not ia.getbbox() or not ib.getbbox():
                        continue
                    both = ImageChops.darker(ia, ib)
                    over, steps, hit = both.histogram()[255] * PIXEL * PIXEL, 0, both.getbbox()
                    while not hit and steps * PIXEL < REACH:
                        ia = walls._grow(ia, 1)
                        steps += 1
                        hit = ImageChops.darker(ia, ib).getbbox()
                    if not hit:
                        continue
                    place = (round(u1 + ((hit[0] + hit[2]) / 2 - 10) * PIXEL, 1), round(v1 + ((hit[1] + hit[3]) / 2 - 10) * PIXEL, 1))
                    old = best.get((a, b), (9.0, "", 0.0, (), 0.0))
                    new = (steps * PIXEL, name, round(z, 2), place, over) if steps * PIXEL < old[0] else old
                    best[(a, b)] = (*new[:4], max(old[4], over))
            z += STEP[name]
        if not quiet:
            print(f"slices along {name} done", file=sys.stderr)
    return best


if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit(__doc__)
    found = measure(sys.argv[1])
    for (a, b), (gap, axis, z, place, over) in sorted(found.items(), key=lambda q: (q[1][0], q[0])):
        others = {"x": "y, z", "y": "z, x", "z": "x, y"}[axis]
        note = f", they overlap by up to {over:.1f} mm2 in a slice" if over > 1.5 else ""
        print(f"{a:16} {b:16} {gap:5.3f} mm   in the slice {axis} = {z}, at {others} = {place}{note}")
