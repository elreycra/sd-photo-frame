"""Turns the STL files the way they should be printed, and checks them. Plain Python.

Run  python3 stl.py  to check everything in ../print: closed surface, fits the printer,
lies flat on the bed, and nothing that would need supports.
"""
import importlib.util
import math
import pathlib
import struct
import sys
from collections import Counter

HERE = pathlib.Path(__file__).resolve().parent
# How each part lies on the printer, from our axes to the printer's axes.
FRONT_DOWN = lambda x, y, z: (x, y, z)       # noqa: E731
BACK_DOWN = lambda x, y, z: (x, -y, -z)      # noqa: E731
ON_ITS_SIDE = lambda x, y, z: (y, z, x)      # noqa: E731
PARTS = {"Holder A": FRONT_DOWN, "Holder B": FRONT_DOWN, "Cover A": BACK_DOWN, "Cover B": BACK_DOWN,
         "Stand": ON_ITS_SIDE, "Frame clip": ON_ITS_SIDE, "Mat to print A": FRONT_DOWN, "Mat to print B": FRONT_DOWN}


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
    out = [b"DIY photo frame, millimetres".ljust(80, b" "), struct.pack("<I", len(triangles))]
    for t in triangles:
        out.append(struct.pack("<12fH", *_normal(t)[0], *t[0], *t[1], *t[2], 0))
    pathlib.Path(path).write_bytes(b"".join(out))


def lay_down(part, triangles):
    turned = [tuple(PARTS[part](*p) for p in t) for t in triangles]
    low = [min(p[i] for t in turned for p in t) for i in range(3)]
    return [tuple(tuple(p[i] - low[i] for i in range(3)) for p in t) for t in turned]


def _spots(triangles):
    """Groups triangles that touch each other. Returns the corner points of each group."""
    groups = []
    for t in triangles:
        own, rest = set(t), []
        for g in groups:
            if g & own:
                own |= g
            else:
                rest.append(g)
        groups = rest + [own]
    return groups


def check(path, bed):
    """Prints one line per file. Returns a list of problems."""
    tri, bad = read(path), []
    key = lambda p: tuple(round(q, 4) for q in p)      # noqa: E731
    edges = Counter()
    volume = flat = 0.0
    hanging = []
    for t in tri:
        k = [key(p) for p in t]
        for i in range(3):
            edges[(k[i], k[(i + 1) % 3])] += 1
        a, b, c = t
        volume += (a[0] * (b[1] * c[2] - b[2] * c[1]) - a[1] * (b[0] * c[2] - b[2] * c[0])
                   + a[2] * (b[0] * c[1] - b[1] * c[0])) / 6
        n, area = _normal(t)
        if n[2] < -0.999 and max(p[2] for p in t) < 0.01:
            flat += area
        elif n[2] < -math.sin(math.radians(46)):         # steeper than 45 degrees, hangs in the air
            hanging.append(k)
    open_edges = sum(1 for (a, b), n in edges.items() if a != b and edges.get((b, a), 0) != n)
    size = [max(p[i] for t in tri for p in t) for i in range(3)]
    if open_edges:
        bad.append(f"{open_edges} open edges")
    if volume <= 0:
        bad.append("inside out")
    if size[0] > bed or size[1] > bed:
        bad.append("too large for the printer")
    if flat < 50:
        bad.append(f"only {flat:.0f} mm2 on the bed")
    arches = 0
    for spot in _spots(hanging):
        (x, y, z), low = ([max(p[i] for p in spot) - min(p[i] for p in spot) for i in range(3)], min(p[2] for p in spot))
        if z > 0.2 and min(x, y) <= 4:       # the round top of a small hole prints fine
            arches += 1
        else:
            bad.append(f"hangs in the air at height {low:.1f}, {x:.1f} x {y:.1f}")
    print(f"{path.name:20} {size[0]:6.1f} x {size[1]:6.1f} x {size[2]:5.1f}  {volume / 1000:6.1f} cm3  "
          f"{flat / 100:6.1f} cm2 on the bed  {'; '.join(bad) or 'ok'}"
          + (f", {arches} round hole tops" if arches else ""))
    return bad


if __name__ == "__main__":
    spec = importlib.util.spec_from_file_location("frame_params", HERE.parent / "params.py")
    sizes = importlib.util.module_from_spec(spec)
    sys.dont_write_bytecode = True
    spec.loader.exec_module(sizes)
    missing = [p for p in PARTS if not (HERE.parent / "print" / f"{file_name(p)}.stl").exists()]
    found = [check(HERE.parent / "print" / f"{file_name(p)}.stl", sizes.PRINT_BED) for p in PARTS if p not in missing]
    if missing:
        print("missing:", missing)
    sys.exit(1 if missing or any(found) else 0)
