"""Does the frame stand safely both ways up, and does the cable have room? Plain Python.

Run  python3 stand.py . It holds the sizes of the back and the stand that looks.py draws.
Axes as in ../unit.py, in millimetres. In portrait the -x side, with the USB-C plug, is down.
"""
import importlib.util
import math
import pathlib

HERE = pathlib.Path(__file__).resolve().parent
_spec = importlib.util.spec_from_file_location("frame_unit", HERE.parent / "unit.py")
U = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(U)

LEAN = 15.0             # CHOICE degrees that a standing frame leans back
REACH = 110.0           # CHOICE how far the leg stands behind the back
LEG_W = 40.0            # CHOICE
BACK_Z = 26.5           # CHOICE outside of our back. Also leaves room for the unit's own cover
# The stand sits equally far from the table both ways up.
LEG_AT = (-(U.WINDOW_W - U.WINDOW_H) / 4, (U.WINDOW_W - U.WINDOW_H) / 4)
UNIT_MID = 6.0          # GUESS  how far the unit's centre of mass lies behind its glass

# border, foot_z, rail_z, plastic in grams (numbers() in looks.py).
# From foot_z to rail_z, the back edge of the rails, all four sides slope inwards by LEAN. So a
# standing frame rests on its whole edge, which keeps it from falling forwards.
LOOKS = {"classic": (34.0, -2.3, 20.0, 290), "slim": (20.8, -1.5, 14.5, 210), "corners": (34.0, -2.3, 20.0, 300)}


def size(look):
    b = LOOKS[look][0]
    return U.WINDOW_W + 2 * b, U.WINDOW_H + 2 * b


def feet(look, way, lean=None, reach=None, leg_w=None):
    """Where it touches the table, as (sideways, away from the viewer) and the centre of mass."""
    lean, reach, leg_w = lean or LEAN, reach or REACH, leg_w or LEG_W
    _, foot, rail, plastic = LOOKS[look]
    w, h = size(look)
    wide, high = (w, h) if way == "landscape" else (h, w)
    c, s = math.cos(math.radians(lean)), math.sin(math.radians(lean))
    world = lambda v, z: (v * s + z * c, v * c - z * s)       # (away, up) of a point v up the frame     # noqa: E731
    front, floor = world(-high / 2, foot)
    leg_away, leg_up = world(-high / 2 + (BACK_Z + reach - foot) * math.tan(math.radians(lean)), BACK_Z + reach)
    assert abs(leg_up - floor) < 1e-6
    # Sideways from behind: x in landscape, -y in portrait.
    side, mid, tall = (LEG_AT[0], *U.UNIT_AT) if way == "landscape" else (-LEG_AT[1], -U.UNIT_AT[1], U.UNIT_AT[0])
    poly = [(-wide / 2, front), (wide / 2, front), (side + leg_w / 2, leg_away), (side - leg_w / 2, leg_away)]
    mass = plastic + U.WEIGHT_G
    k = U.WEIGHT_G / mass
    away, up = world(k * tall, k * UNIT_MID + (1 - k) * rail * 0.6)
    return poly, (k * mid, away, up - floor), mass, world, floor, (wide, high)


def push_to_tip(look, way, **how):
    """Smallest push on the picture that tips it, in newton. Also from behind, at the top edge."""
    poly, (cx, cy, _), mass, world, floor, (_, high) = feet(look, way, **how)
    lean = how.get("lean") or LEAN
    weight = mass / 1000 * 9.81
    pw, ph = (U.PICTURE_W, U.PICTURE_H) if way == "landscape" else (U.PICTURE_H, U.PICTURE_W)

    def least(px, v, z, direction):
        """Balance around every edge of the footprint for a push at right angles to the glass."""
        away, up = world(v, z)
        up -= floor
        fy, fz = direction * math.cos(math.radians(lean)), -direction * math.sin(math.radians(lean))
        best = math.inf
        for (x1, y1), (x2, y2) in zip(poly, poly[1:] + poly[:1]):
            n = math.hypot(x2 - x1, y2 - y1)
            nx, ny = (y1 - y2) / n, (x2 - x1) / n               # points into the footprint
            inside = (cx - x1) * nx + (cy - y1) * ny            # how far the weight is from this edge
            assert inside > 0, f"{look} {way} falls over by itself"
            # Sideways the push turns it over this edge, downwards it holds it in place.
            over = -fy * ny * up + fz * ((px - x1) * nx + (away - y1) * ny)
            if over > 0:
                best = min(best, weight * inside / over)
        return best

    touch = min(least(x * pw / 2, v * ph / 2, 0, 1) for x in (-1, 0, 1) for v in (-1, 0, 1))
    behind = min(least(x, high / 2, 0, -1) for x in (-pw / 2, 0, pw / 2))
    return touch, behind, weight


def cable():
    """Straight on from the plug, then in one curve out through the gap beside the back."""
    end = U.USB_X - U.PLUG_L
    return dict(end=end, out=end - U.CABLE_R, y=U.USB_Y[U.USB_USED], z=U.USB_Z)


def _radius(a, b, c):
    """Radius of the circle through three points."""
    ab, bc, ca = math.dist(a, b), math.dist(b, c), math.dist(c, a)
    u, v = [b[i] - a[i] for i in range(3)], [c[i] - a[i] for i in range(3)]
    area2 = math.hypot(u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
    return math.inf if area2 < 1e-9 else ab * bc * ca / (2 * area2)


def cable_path(look, way, steps=14):
    """Points along the cable of a standing frame: out of the plug, one curve past the back, then
    down onto the table without touching the frame or the leg."""
    _, foot, _, _ = LOOKS[look]
    t, c, s = (f(math.radians(LEAN)) for f in (math.tan, math.cos, math.sin))
    high = size(look)[1 if way == "landscape" else 0]
    q = cable()
    curve = [(q["end"] - U.CABLE_R * math.sin(math.radians(a)), q["y"], q["z"] + U.CABLE_R * (1 - math.cos(math.radians(a)))) for a in range(0, 91, 10)]
    # From here on: sideways, up the frame, behind the glass.
    x, y, w0 = curve[-1]
    u0, v0 = (x, y) if way == "landscape" else (-y, x)
    side = -1 if way == "landscape" else 1                              # away from the leg
    table = lambda w: -high / 2 + (w - foot) * t + U.CABLE_D / 2 / c    # noqa: E731
    best = None
    for far in range(30, 111, 10):
        for aside in (4, 10, 18):               # mostly straight back, so it hides behind the frame
            end = (u0 + side * aside, table(w0 + far), w0 + far)
            k = math.hypot(0.9, 0.15)
            d1 = (side * 0.15 / k, 0.9 / k * s, 0.9 / k * c)
            for h0 in (10, 20, 30, 45, 60):
                for h1 in (10, 20, 30, 45, 60):
                    p = [(u0, v0, w0), (u0, v0, w0 + h0), tuple(end[i] - d1[i] * h1 for i in range(3)), end]
                    pts = []
                    for i in range(steps + 1):
                        r = i / steps
                        f = ((1 - r) ** 3, 3 * r * (1 - r) ** 2, 3 * r * r * (1 - r), r ** 3)
                        pts.append(tuple(sum(f[j] * p[j][n] for j in range(4)) for n in range(3)))
                    if min((v - table(w)) * c for _, v, w in pts) < -0.05:
                        continue                                        # would go through the table
                    tight = min(_radius(*pts[i:i + 3]) for i in range(len(pts) - 2))
                    score = min(tight, 60) - far * 0.05
                    if best is None or score > best[0]:
                        best = (score, tight, pts)
    pts = best[2] if way == "landscape" else [(v, -u, w) for u, v, w in best[2]]
    cable_path.tightest = min(U.CABLE_R, best[1])
    return curve + pts[1:]


if __name__ == "__main__":
    print(f"Leans {LEAN:.0f} degrees, leg reaches {REACH:.0f} mm, {LEG_W:.0f} mm wide, stand at {LEG_AT[0]:.1f}, {LEG_AT[1]:.1f}")
    for look in LOOKS:
        poly = feet(look, "landscape")[0]
        print(f"{look:8} {size(look)[0]:.1f} x {size(look)[1]:.1f} mm, feet {poly[2][1] - poly[0][1]:.0f} mm apart from front to back")
        for way in ("landscape", "portrait"):
            touch, behind, weight = push_to_tip(look, way)
            cable_path(look, way)
            print(f"{look:8} {way:9}  weighs {weight / 9.81 * 1000:.0f} g, tips at {touch:.1f} N on the picture, {behind:.1f} N from behind at the top, "
                  f"slides at about {0.2 * weight:.1f} to {0.4 * weight:.1f} N, tightest cable bend {cable_path.tightest:.0f} mm")
        gap = size(look)[0] / 2 + cable()["out"] - U.CABLE_D / 2
        print(f"{look:8} in portrait the cable leaves {gap:.0f} mm above the table")
