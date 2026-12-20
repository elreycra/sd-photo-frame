"""Does the frame stand safely both ways up, and does the cable have room? Plain Python.

Run  python3 stand.py . It holds the sizes of the stand that looks.py draws.

Axes as in ../params.py, in millimetres. In portrait the +x side, with the USB-C plug, is down.
"""
import importlib.util
import math
import pathlib

HERE = pathlib.Path(__file__).resolve().parent
_spec = importlib.util.spec_from_file_location("frame_params", HERE.parent / "params.py")
P = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(P)

LEAN = 15.0             # CHOICE degrees that a standing frame leans back
REACH = 110.0           # CHOICE how far the leg stands behind the frame
LEG_W = 40.0            # CHOICE
LEG_AT = (P.WINDOW_W - P.WINDOW_H) / 4      # DERIVED x and y of the stand. Equally far from the table both ways
CABLE_D = 4.0           # GUESS  thickness of a USB-C cable
CABLE_R = 25.0          # CHOICE the cable is never bent tighter than this
PLUG_L = 24.0           # GUESS  stiff part of a straight USB-C plug outside the socket
SCREEN_G = 400.0        # GUESS  Waveshare lists 493 g, maybe with the box. Lighter tips more easily
BOARD_G = 20.0          # GUESS

# border, foot_z, back_z, plastic in grams (numbers() in looks.py), board x, y, z.
# From foot_z to the back, all four sides slope inwards by LEAN. So a standing frame rests on
# its whole edge and not only on the back of it, which keeps it from falling forwards.
LOOKS = {"classic": (34.0, -2.3, 17.0, 330, (-10.0, -93.8, 8.0)),
         "slim": (18.8, -1.5, 20.3, 220, (-113.5, -62.0, 12.3)),
         "corners": (34.0, -2.3, 17.0, 345, (-10.0, -93.8, 8.0))}


def feet(look, way, lean=None, reach=None, leg_w=None):
    """Where it touches the table, as (sideways, away from the viewer) and the centre of mass."""
    lean, reach, leg_w = lean or LEAN, reach or REACH, leg_w or LEG_W
    border, foot, back, plastic, _ = LOOKS[look]
    w, h = P.WINDOW_W + 2 * border, P.WINDOW_H + 2 * border
    wide, high = (w, h) if way == "landscape" else (h, w)
    c, s = math.cos(math.radians(lean)), math.sin(math.radians(lean))
    world = lambda v, z: (v * s + z * c, v * c - z * s)       # (away, up) of a point v up the frame     # noqa: E731
    front, floor = world(-high / 2, foot)
    leg_away, leg_up = world(-high / 2 + (back + reach - foot) * math.tan(math.radians(lean)), back + reach)
    assert abs(leg_up - floor) < 1e-6
    side = LEG_AT                           # the stand is off centre by the same amount both ways
    poly = [(-wide / 2, front), (wide / 2, front), (side + leg_w / 2, leg_away), (side - leg_w / 2, leg_away)]
    mass = plastic + SCREEN_G + BOARD_G
    away, up = world(0, (plastic * back * 0.5 + SCREEN_G * 4 + BOARD_G * back * 0.6) / mass)
    return poly, (0.0, away, up - floor), mass, world, floor, (wide, high)


def push_to_tip(look, way, **how):
    """Smallest push on the picture that tips it, in newton. Also from behind, at the top edge."""
    poly, (cx, cy, _), mass, world, floor, (_, high) = feet(look, way, **how)
    lean = how.get("lean") or LEAN
    weight = mass / 1000 * 9.81
    pw, ph = (P.PICTURE_W, P.PICTURE_H) if way == "landscape" else (P.PICTURE_H, P.PICTURE_W)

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


def cable(look):
    """Straight on from the plug, then in one curve out through the back."""
    border, _, back, _, (bx, _, bz) = LOOKS[look]
    end = bx + P.BOARD_USB_END + PLUG_L
    start = bz - P.BOARD_USB_Z
    rise = back - start + CABLE_D / 2                           # the cable has to clear the back
    run = math.sqrt(CABLE_R ** 2 - (CABLE_R - rise) ** 2)
    out = end + run + CABLE_D / 2                               # the channel in the back has to reach this x
    w = P.WINDOW_W + 2 * border
    return dict(end=end, channel=out, above_table=w / 2 - (end + CABLE_R + CABLE_D / 2), left_at_edge=w / 2 - out)


def _radius(a, b, c):
    """Radius of the circle through three points."""
    ab, bc, ca = math.dist(a, b), math.dist(b, c), math.dist(c, a)
    u, v = [b[i] - a[i] for i in range(3)], [c[i] - a[i] for i in range(3)]
    area2 = math.hypot(u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
    return math.inf if area2 < 1e-9 else ab * bc * ca / (2 * area2)


def cable_path(look, way, steps=14):
    """Points along the cable of a standing frame: out of the plug, one curve through the back,
    then down onto the table without touching the frame or the leg."""
    border, foot, back, _, (bx, by, bz) = LOOKS[look]
    t, c, s = (f(math.radians(LEAN)) for f in (math.tan, math.cos, math.sin))
    high = (P.WINDOW_H if way == "landscape" else P.WINDOW_W) + 2 * border
    x0, y0, z0 = cable(look)["end"], by + P.BOARD_W / 2, bz - P.BOARD_USB_Z
    curve = [(x0 + CABLE_R * math.sin(math.radians(q)), y0, z0 + CABLE_R * (1 - math.cos(math.radians(q)))) for q in range(0, 91, 10)]
    # From here on: sideways, up the frame, behind the glass.
    here = curve[-1]
    u0, v0, w0 = (here[0], here[1], here[2]) if way == "landscape" else (here[1], -here[0], here[2])
    side = 1 if way == "landscape" and look != "slim" else -1           # away from the leg
    table = lambda w: -high / 2 + (w - foot) * t + CABLE_D / 2 / c      # noqa: E731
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
                        q = i / steps
                        f = ((1 - q) ** 3, 3 * q * (1 - q) ** 2, 3 * q * q * (1 - q), q ** 3)
                        pts.append(tuple(sum(f[j] * p[j][n] for j in range(4)) for n in range(3)))
                    if min((v - table(w)) * c for _, v, w in pts) < -0.05:
                        continue                                        # would go through the table
                    tight = min(_radius(*pts[i:i + 3]) for i in range(len(pts) - 2))
                    score = min(tight, 60) - far * 0.05
                    if best is None or score > best[0]:
                        best = (score, tight, pts)
    pts = best[2] if way == "landscape" else [(-v, u, w) for u, v, w in best[2]]
    cable_path.tightest = min(CABLE_R, best[1])
    return curve + pts[1:]


if __name__ == "__main__":
    print(f"Leans {LEAN:.0f} degrees, leg reaches {REACH:.0f} mm, {LEG_W:.0f} mm wide")
    for look in LOOKS:
        for way in ("landscape", "portrait"):
            t, b, weight = push_to_tip(look, way)
            print(f"{look:8} {way:9}  weighs {weight / 9.81 * 1000:.0f} g, tips at {t:.1f} N on the picture, "
                  f"{b:.1f} N from behind at the top, slides at about {0.2 * weight:.1f} to {0.4 * weight:.1f} N")
        c = cable(look)
        print(f"{look:8} cable: channel up to x = {c['channel']:.0f}, {c['left_at_edge']:.0f} mm before the edge. "
              f"In portrait the cable stays {c['above_table']:.0f} mm above the table")
        for way in ("landscape", "portrait"):
            cable_path(look, way)
            print(f"{look:8} {way:9}  tightest bend in the cable: {cable_path.tightest:.0f} mm")
