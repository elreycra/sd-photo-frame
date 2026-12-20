"""Looks for walls that are too thin to print, layer by layer, the way a slicer sees the files.
Needs Pillow (pip install pillow), no Fusion. Run  python3 walls.py  for every file in
../classic/stl, or  python3 walls.py tray disc  for some of them. It takes a few minutes.

A nozzle of 0.4 mm lays lines about 0.45 mm wide. A wall under 0.85 mm is one line or less: it
prints weak or not at all. Sharp tips and single layers are left out, because they do not carry
anything. Places are given as the file lies on the printer, from its lower left corner.
"""
import importlib.util
import math
import pathlib
import sys

from PIL import Image, ImageChops, ImageDraw, ImageFilter

HERE = pathlib.Path(__file__).resolve().parent
PIXEL, LAYER = 0.1, 0.2          # mm
THIN = 0.85                      # mm, two lines of a 0.4 mm nozzle
LAYERS, AREA = 5, 1.0            # a wall counts from this many layers and this many mm2 in each


def _stl():
    sys.dont_write_bytecode = True
    spec = importlib.util.spec_from_file_location("frame_stl", HERE / "stl.py")
    m = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(m)
    return m


def outlines(triangles, z):
    """Closed outlines of the part at this height. Solid lies on the left, so holes run the other way round."""
    ends = {}
    for t in triangles:
        above = [p[2] > z for p in t]
        if all(above) or not any(above):
            continue
        cut = []
        for i in range(3):
            p, q = t[i], t[(i + 1) % 3]
            if above[i] != above[(i + 1) % 3]:
                f = (z - p[2]) / (q[2] - p[2])
                cut.append((p[0] + f * (q[0] - p[0]), p[1] + f * (q[1] - p[1])))
        e, f = [t[1][i] - t[0][i] for i in range(3)], [t[2][i] - t[0][i] for i in range(3)]
        n = (e[1] * f[2] - e[2] * f[1], e[2] * f[0] - e[0] * f[2])
        a, b = cut
        if (b[0] - a[0]) * n[1] - (b[1] - a[1]) * n[0] > 0:
            a, b = b, a
        key = (round(a[0], 3), round(a[1], 3))
        if key != (round(b[0], 3), round(b[1], 3)):
            ends.setdefault(key, []).append(b)
    loops = []
    while ends:
        first = at = next(iter(ends))
        loop = []
        while at in ends:
            b = ends[at].pop()
            if not ends[at]:
                del ends[at]
            loop.append(b)
            at = (round(b[0], 3), round(b[1], 3))
            if at == first:
                break
        else:
            raise ValueError(f"the outline at height {z:.2f} is not closed")
        loops.append(loop)
    return loops


def _area(loop):
    return sum(a[0] * b[1] - b[0] * a[1] for a, b in zip(loop, loop[1:] + loop[:1])) / 2


def picture(loops, size):
    img = Image.new("L", size, 0)
    d = ImageDraw.Draw(img)
    for lp in sorted(loops, key=lambda q: -abs(_area(q))):         # large ones first, so a hole is cut out of its own solid
        d.polygon([(p[0] / PIXEL + 10, p[1] / PIXEL + 10) for p in lp], fill=255 if _area(lp) > 0 else 0)
    return img


def _shrink(img, n):
    for _ in range(n):
        img = img.filter(ImageFilter.MinFilter(3))
    return img


def _grow(img, n):
    for _ in range(n):
        img = img.filter(ImageFilter.MaxFilter(3))
    return img


def thin(img):
    """What goes away when the picture shrinks by half of THIN and grows again."""
    n = int(THIN / PIXEL / 2)
    gone = ImageChops.subtract(img, _grow(_shrink(img, n), n))
    return _grow(_shrink(gone, 1), 1)                               # without the crumbs along slanted edges


def _cells(img, cell=10):
    small = img.resize((max(1, img.size[0] // cell), max(1, img.size[1] // cell)), Image.BOX)
    w = small.size[0]
    return {(i % w, i // w): q / 255 * cell * cell * PIXEL * PIXEL for i, q in enumerate(small.tobytes()) if q}


def _groups(cells):
    """Joins cells that touch: (area, cells, first layer, last layer, layers), largest first."""
    left, out = dict(cells), []
    while left:
        k, v = left.popitem()
        todo, got, area, seen = [k], [k], v[0], set(v[1])
        while todo:
            cx, cy = todo.pop()
            for q in ((cx + i, cy + j) for i in (-1, 0, 1) for j in (-1, 0, 1)):
                if q in left:
                    w = left.pop(q)
                    area, seen = area + w[0], seen | set(w[1])
                    todo.append(q)
                    got.append(q)
        out.append((area, got, min(seen), max(seen), len(seen)))
    return sorted(out, reverse=True)


def check(path, turn=None, quiet=False):
    """Returns the thin walls of one file as (mm2 of layers, x1, x2, y1, y2, from height, to height)."""
    stl = _stl()
    tri = stl.read(path)
    if turn:                                                        # a long rail lies at a slant on the bed. Straight is easier to measure
        tri = stl.lay_down(None, tri, turn)
    top = [max(p[i] for t in tri for p in t) for i in range(3)]
    size = (int(top[0] / PIXEL) + 21, int(top[1] / PIXEL) + 21)
    spans = [(min(p[2] for p in t), max(p[2] for p in t), t) for t in tri]
    found = {}
    for i in range(int(math.ceil(top[2] / LAYER))):
        z = (i + 0.5) * LAYER + 0.001                               # just off the middle of the layer, so no face lies in the cut
        here = [t for lo, hi, t in spans if lo < z < hi]
        for cell, a in _cells(thin(picture(outlines(here, z), size))).items():
            q = found.setdefault(cell, [0.0, []])
            q[0] += a
            q[1].append(i)
    walls = []
    for area, cells, first, last, layers in _groups(found):
        if layers >= LAYERS and area / layers >= AREA:
            xs, ys = [c[0] for c in cells], [c[1] for c in cells]
            walls.append((area, min(xs) - 1, max(xs), min(ys) - 1, max(ys), first * LAYER, (last + 1) * LAYER))
    if not quiet:
        print(f"{pathlib.Path(path).name:18} {len(walls) or 'no'} wall{'' if len(walls) == 1 else 's'} under {THIN} mm")
        for w in walls:
            print(f"      {w[0] / (w[6] - w[5]) * LAYER:5.1f} mm2 in each layer, at x {w[1]:.0f} to {w[2]:.0f}, y {w[3]:.0f} to {w[4]:.0f}, from height {w[5]:.1f} to {w[6]:.1f}")
    return walls


if __name__ == "__main__":
    stl = _stl()
    straight = {"rail-top": lambda x, y, z: ((x + y) * stl.Q, (y - x) * stl.Q, z), "rail-bottom": lambda x, y, z: ((x + y) * stl.Q, (y - x) * stl.Q, z)}
    wrong = 0
    for path in sorted(stl.FILES.glob("*.stl")):
        if len(sys.argv) > 1 and not any(q in path.stem for q in sys.argv[1:]):
            continue
        wrong += len(check(path, straight.get(path.stem)))
    sys.exit(1 if wrong else 0)
