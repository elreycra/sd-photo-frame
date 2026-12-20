"""Turns the STL files the way they should be printed, checks them, and estimates the plastic.
Plain Python, no Fusion needed. Run  python3 stl.py  to check every file in ../classic/stl.

The estimate assumes two walls (three for the parts in STRONG) and 15 percent filling.
It is not a slicer.
"""
import importlib.util
import math
import pathlib
import struct
import sys
from collections import Counter, defaultdict

HERE = pathlib.Path(__file__).resolve().parent
FILES = HERE.parent / "classic" / "stl"


def sizes():
    sys.dont_write_bytecode = True
    spec = importlib.util.spec_from_file_location("frame_params", HERE.parent / "params.py")
    m = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(m)
    return m


P = sizes()
C, S = math.cos(math.radians(P.LEAN)), math.sin(math.radians(P.LEAN))
Q = math.sqrt(0.5)

# How each part lies on the printer, from our axes to the printer's. The rails lie on their
# sloping outside. The long ones go from corner to corner of the bed.
FRONT_DOWN = lambda x, y, z: (x, y, z)       # noqa: E731
BACK_DOWN = lambda x, y, z: (x, -y, -z)      # noqa: E731
ON_ITS_SIDE = lambda x, y, z: (y, z, x)      # noqa: E731


def _rail(side, across=True):
    def turn(x, y, z):
        a, b, up = {"bottom": (-x, y * S + z * C, y * C - z * S), "top": (x, -y * S + z * C, -y * C - z * S),
                    "right": (-y, -x * S + z * C, -x * C - z * S), "left": (y, x * S + z * C, x * C - z * S)}[side]
        return ((a - b) * Q, (a + b) * Q, up) if across and side in ("top", "bottom") else (a, b, up)
    return turn


PARTS = {"Rail top": _rail("top"), "Rail bottom": _rail("bottom"), "Rail left": _rail("left"), "Rail right": _rail("right"),
         "Back left": BACK_DOWN, "Back right": BACK_DOWN, "Board tray": FRONT_DOWN, "Disc": BACK_DOWN, "Leg": ON_ITS_SIDE}
STRONG = ("Rail left", "Rail right", "Disc", "Leg")        # printed with three walls, because they carry the load
TESTS = {"Test corner A": _rail("top", False), "Test corner B": _rail("right"), "Test leg": ON_ITS_SIDE, "Test block": FRONT_DOWN}
SWAP = P.SEAM * C - (P.COVE_Z - P.FOOT_Z) * S        # height of the line where the light edge starts


def file_name(part):
    return part.lower().replace(" ", "-")


def read(path):
    data = pathlib.Path(path).read_bytes()
    n = struct.unpack_from("<I", data, 80)[0]
    if len(data) != 84 + 50 * n:
        raise ValueError(f"{path} is not a binary STL")
    out = []
    for i in range(n):
        v = struct.unpack_from("<9f", data, 84 + 50 * i + 12)
        out.append((v[0:3], v[3:6], v[6:9]))
    return out


def _normal(t):
    a, b, c = t
    u, v = [b[i] - a[i] for i in range(3)], [c[i] - a[i] for i in range(3)]
    n = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
    size = math.sqrt(sum(q * q for q in n))
    return (tuple(q / size for q in n) if size else (0.0, 0.0, 0.0)), size / 2


def write(triangles, path):
    out = [b"SD Photo Frame, Classic, millimetres, CC BY 4.0".ljust(80, b" "), struct.pack("<I", len(triangles))]
    for t in triangles:
        out.append(struct.pack("<12fH", *_normal(t)[0], *t[0], *t[1], *t[2], 0))
    pathlib.Path(path).write_bytes(b"".join(out))


def lay_down(part, triangles, turn=None):
    turned = [tuple((turn or PARTS[part])(*p) for p in t) for t in triangles]
    low = [min(p[i] for t in turned for p in t) for i in range(3)]
    return [tuple(tuple(p[i] - low[i] for i in range(3)) for p in t) for t in turned]


def volume(triangles, above=None):
    """Volume in mm3, or only what lies above a height."""
    total = 0.0
    for t in triangles:
        if above is None:
            a, b, c = t
            total += (a[0] * (b[1] * c[2] - b[2] * c[1]) - a[1] * (b[0] * c[2] - b[2] * c[0]) + a[2] * (b[0] * c[1] - b[1] * c[0])) / 6
            continue
        keep = []
        for i in range(3):
            p, q = t[i], t[(i + 1) % 3]
            if p[2] >= above:
                keep.append(p)
            if (p[2] > above) != (q[2] > above) and p[2] != q[2]:
                f = (above - p[2]) / (q[2] - p[2])
                keep.append(tuple(p[j] + f * (q[j] - p[j]) for j in range(3)))
        for i in range(1, len(keep) - 1):
            n, area = _normal((keep[0], keep[i], keep[i + 1]))
            total += area * n[2] * ((keep[0][2] + keep[i][2] + keep[i + 1][2]) / 3 - above)
    return total


def plastic(triangles, strong=False):
    """Plastic that a printer would use, in cm3: two or three walls and 15 percent filling."""
    v, skin = volume(triangles), sum(_normal(t)[1] for t in triangles) * (1.3 if strong else 0.9)
    return (min(v, skin) + 0.15 * max(0.0, v - skin)) / 1000


def _groups(cells):
    """Groups triangles that share a corner. Returns the corner points of each group."""
    parent = list(range(len(cells)))

    def root(i):
        while parent[i] != i:
            parent[i] = parent[parent[i]]
            i = parent[i]
        return i
    seen = {}
    for i, k in enumerate(cells):
        for p in k:
            if p in seen:
                parent[root(i)] = root(seen[p])
            seen[p] = i
    out = defaultdict(list)
    for i, k in enumerate(cells):
        out[root(i)].append(k)
    return list(out.values())


def check(path, bed, quiet=False):
    """Prints one line per file. Returns a list of problems."""
    tri, bad = read(path), []
    key = lambda p: tuple(round(q, 3) for q in p)      # noqa: E731
    edges, hanging, flat = Counter(), [], 0.0
    for t in tri:
        k = [key(p) for p in t]
        for i in range(3):
            edges[(k[i], k[(i + 1) % 3])] += 1
        n, area = _normal(t)
        if n[2] < -0.999 and max(p[2] for p in t) < 0.02:
            flat += area
        elif n[2] < -math.sin(math.radians(46)) and area > 1e-4:         # flatter than 45 degrees, hangs in the air
            hanging.append(k)
    open_edges = sum(1 for (a, b), n in edges.items() if a != b and edges.get((b, a), 0) != n)
    size = [max(p[i] for t in tri for p in t) for i in range(3)]
    v = volume(tri)
    if open_edges:
        bad.append(f"{open_edges} open edges")
    if v <= 0:
        bad.append("inside out")
    if size[0] > bed or size[1] > bed:
        bad.append("too large for the printer")
    if min(p[2] for t in tri for p in t) < -1e-6 or flat < 50:
        bad.append(f"only {flat:.0f} mm2 on the bed")
    bridges = []
    for group in _groups(hanging):
        pts = {p for k in group for p in k}
        low, high = min(p[2] for p in pts), max(p[2] for p in pts)
        # Narrowest way across, over all directions on the bed.
        span = min(max(p[0] * math.cos(a) + p[1] * math.sin(a) for p in pts) - min(p[0] * math.cos(a) + p[1] * math.sin(a) for p in pts)
                   for a in (math.radians(q) for q in range(0, 180, 5)))
        bridges.append((round(span, 1), round(low, 1), round(high - low, 1), tuple(round(sum(p[i] for p in pts) / len(pts)) for i in range(2))))
    bridges.sort(reverse=True)
    if not quiet:
        print(f"{path.name:22} {size[0]:6.1f} x {size[1]:6.1f} x {size[2]:5.1f}  {v / 1000:5.1f} cm3 if solid  "
              f"{flat / 100:6.1f} cm2 on the bed  {'; '.join(bad) or 'closed, flat, fits'}")
    return bad, bridges


def table(density=1.27):
    """Plastic and time for every part. Grams are for PETG."""
    total = defaultdict(float)
    for part in PARTS:
        tri = read(FILES / f"{file_name(part)}.stl")
        all_of_it = plastic(tri, part in STRONG)
        light = all_of_it * volume(tri, SWAP) / volume(tri) if part.startswith("Rail") else 0.0
        total["all"] += all_of_it
        total["light"] += light
        print(f"{part:12} {all_of_it * density:5.0f} g, of that {light * density:3.0f} g light   "
              f"{all_of_it * 1000 / 11 / 3600:4.1f} h on a fast printer, {all_of_it * 1000 / 4.5 / 3600:4.1f} h on an older one")
    print(f"{'Together':12} {total['all'] * density:5.0f} g, of that {total['light'] * density:3.0f} g light   "
          f"{total['all'] * 1000 / 11 / 3600:4.1f} h on a fast printer, {total['all'] * 1000 / 4.5 / 3600:4.1f} h on an older one")
    return total


if __name__ == "__main__":
    wrong = 0
    for path in sorted(FILES.glob("**/*.stl")):
        problems, hangs = check(path, P.PRINT_BED)
        wrong += len(problems)
        for q in hangs[:6] if "-v" in sys.argv else []:
            print(f"      hangs over {q[0]} mm at height {q[1]}, around {q[3]}")
    print(f"Swap the filament of the rails at a height of {SWAP:.1f} mm")
    table()
    sys.exit(1 if wrong else 0)
