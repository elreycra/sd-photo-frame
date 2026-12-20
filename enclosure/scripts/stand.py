"""Does the frame stand safely both ways up, and do the cables have room? Plain Python.

Run  python3 stand.py . It needs the STL files, because it takes the plastic from them.
check.py uses the cable paths from here to look for parts in the way.
"""
import importlib.util
import math
import pathlib
import sys

HERE = pathlib.Path(__file__).resolve().parent


def _module(name):
    sys.dont_write_bytecode = True
    spec = importlib.util.spec_from_file_location(f"frame_{name}", HERE / f"{name}.py")
    m = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(m)
    return m


STL = _module("stl")
P = STL.P
T, C, S = (f(math.radians(P.LEAN)) for f in (math.tan, math.cos, math.sin))
SCREEN_G = 400.0        # GUESS  Waveshare lists 493 g, maybe with the box. Lighter tips more easily
BOARD_G = 20.0          # GUESS
WAYS = ("landscape", "portrait")


def weights():
    """(gram, x, y, z) of everything."""
    out = [(SCREEN_G, 0, 0, 4.0), (BOARD_G, P.BOARD_X + P.BOARD_L / 2, P.BOARD_MID_Y, P.BOARD_Z)]
    g = {p: STL.plastic(STL.read(STL.FILES / f"{STL.file_name(p)}.stl"), p in STL.STRONG) * 1.27 for p in STL.PARTS}
    mid, side = (P.BACK_IN_Z + P.BACK_Z) / 2, P.BORDER / 2
    return out + [(g["Rail top"], 0, P.OUT_H / 2 - side, 1), (g["Rail bottom"], 0, side - P.OUT_H / 2, 1), (g["Rail left"], side - P.OUT_W / 2, 0, 2),
                  (g["Rail right"], P.OUT_W / 2 - side, 0, 2), (g["Back left"], -75, 0, mid), (g["Back right"], 55, 10, mid),
                  (g["Board tray"], 25, P.BOARD_MID_Y, 6), (g["Disc"], P.HUB_X, P.HUB_Y, mid)], (g["Leg"], 40, 38)


def feet(way):
    """Where it touches the table, as (sideways, away from the viewer), the centre of mass and the weight."""
    parts, (leg, leg_down, leg_back) = weights()
    wide, high, hub = (P.OUT_W, P.OUT_H, P.HUB_X) if way == "landscape" else (P.OUT_H, P.OUT_W, P.HUB_Y)
    turn = (lambda x, y: (x, y)) if way == "landscape" else (lambda x, y: (y, -x))      # in portrait the +x side is down
    world = lambda v, z: (v * S + z * C, v * C - z * S)         # (away, up) of a point v up the frame     # noqa: E731
    places = [(g, *turn(x, y), z) for g, x, y, z in parts]
    u, v = turn(P.HUB_X, P.HUB_Y)
    places.append((leg, u, v - leg_down, P.BACK_Z + leg_back))
    mass = sum(q[0] for q in places)
    u, v, z = (sum(q[0] * q[i] for q in places) / mass for i in (1, 2, 3))
    floor = world(-high / 2, P.FOOT_Z)
    on_table = lambda z: world(-high / 2 + (z - P.FOOT_Z) * T, z)                         # noqa: E731
    assert abs(on_table(P.LEG_END_Z)[1] - floor[1]) < 1e-6
    back = on_table(P.LEG_END_Z)[0]
    poly = [(-wide / 2, floor[0]), (wide / 2, floor[0]), (hub + P.LEG_W / 2, back), (hub - P.LEG_W / 2, back)]
    away, up = world(v, z)
    return poly, (u, away, up - floor[1]), mass, world, floor[1], high


def push_to_tip(way):
    """Smallest push that tips it, in newton: on the picture, and from behind at the top edge."""
    poly, (cx, cy, _), mass, world, floor, high = feet(way)
    weight = mass / 1000 * 9.81
    pw, ph = (P.PICTURE_W, P.PICTURE_H) if way == "landscape" else (P.PICTURE_H, P.PICTURE_W)

    def least(px, v, z, direction):
        away, up = world(v, z)
        up -= floor
        fy, fz = direction * C, -direction * S
        best = math.inf
        for (x1, y1), (x2, y2) in zip(poly, poly[1:] + poly[:1]):
            n = math.hypot(x2 - x1, y2 - y1)
            nx, ny = (y1 - y2) / n, (x2 - x1) / n               # points into the footprint
            inside = (cx - x1) * nx + (cy - y1) * ny            # how far the weight is from this edge
            if inside <= 0:
                raise RuntimeError(f"{way}: falls over by itself")
            over = -fy * ny * up + fz * ((px - x1) * nx + (away - y1) * ny)
            if over > 0:
                best = min(best, weight * inside / over)
        return best

    touch = min(least(x * pw / 2, v * ph / 2, 0, 1) for x in (-1, 0, 1) for v in (-1, 0, 1))
    behind = min(least(x, high / 2, 0, -1) for x in (-pw / 2, 0, pw / 2))
    return touch, behind, weight, poly[2][1] - poly[0][1]


# --- USB-C cable ---------------------------------------------------------------------------
def _radius(a, b, c):
    """Radius of the circle through three points."""
    ab, bc, ca = math.dist(a, b), math.dist(b, c), math.dist(c, a)
    u, v = [b[i] - a[i] for i in range(3)], [c[i] - a[i] for i in range(3)]
    area2 = math.hypot(u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
    return math.inf if area2 < 1e-9 else ab * bc * ca / (2 * area2)


def _bezier(p, steps):
    for i in range(steps + 1):
        q = i / steps
        f = ((1 - q) ** 3, 3 * q * (1 - q) ** 2, 3 * q * q * (1 - q), q ** 3)
        yield tuple(sum(f[j] * p[j][n] for j in range(4)) for n in range(3))


def tightest(pts):
    return min(_radius(*pts[i:i + 3]) for i in range(len(pts) - 2))


def standing(way, steps=14):
    """Out of the plug, one curve out of the open corner, then down onto the table."""
    high = P.OUT_H if way == "landscape" else P.OUT_W
    x0, y0, z0 = P.PLUG_X + P.PLUG_L, P.BOARD_MID_Y, P.PLUG_Z
    r = P.CABLE_R + 2
    curve = [(x0 + r * math.sin(math.radians(q)), y0, z0 + r * (1 - math.cos(math.radians(q)))) for q in range(0, 91, 10)]
    here = curve[-1]
    u0, v0, w0 = here if way == "landscape" else (here[1], -here[0], here[2])
    side = 1 if way == "landscape" else -1              # away from the leg
    table = lambda w: -high / 2 + (w - P.FOOT_Z) * T + P.CABLE_D / 2 / C      # noqa: E731
    best = None
    for far in range(30, 111, 10):
        for aside in (4, 10, 18):
            end = (u0 + side * aside, table(w0 + far), w0 + far)
            k = math.hypot(0.9, 0.15)
            d1 = (side * 0.15 / k, 0.9 / k * S, 0.9 / k * C)
            for h0 in (10, 20, 30, 45, 60):
                for h1 in (10, 20, 30, 45, 60):
                    pts = list(_bezier([(u0, v0, w0), (u0, v0, w0 + h0), tuple(end[i] - d1[i] * h1 for i in range(3)), end], steps))
                    if min((v - table(w)) * C for _, v, w in pts) < -0.05:
                        continue
                    score = min(tightest(pts), 60) - far * 0.05
                    if best is None or score > best[0]:
                        best = (score, pts)
    pts = best[1] if way == "landscape" else [(-v, u, w) for u, v, w in best[1]]
    return curve + pts[1:]


def on_wall(way, steps=16):
    """Out of the plug and through the gap in the rail that is at the bottom."""
    a = (P.PLUG_X + P.PLUG_L, P.BOARD_MID_Y, P.PLUG_Z)
    best = None
    if way == "portrait":
        for h0 in range(14, 40, 4):
            for h1 in range(14, 40, 4):
                end = (P.OUT_W / 2 + 12, P.BOARD_MID_Y, P.RIM_Z - P.CABLE_D / 2 - 0.3)
                pts = list(_bezier([a, (a[0] + h0, a[1], a[2]), (end[0] - h1, end[1], end[2]), end], steps))
                best = max(best or (0, []), (tightest(pts), pts))
        return best[1] + [(P.OUT_W / 2 + 40, P.BOARD_MID_Y, P.RIM_Z - P.CABLE_D / 2 - 0.3)]
    for rise in (3, 4, 5, 6):
        for run in range(18, 30, 2):
            for h0 in range(6, 24, 3):
                for h1 in range(6, 24, 3):
                    end = (a[0] + run, -P.OUT_H / 2 - 4, a[2] + rise)
                    pts = list(_bezier([a, (a[0] + h0, a[1], a[2]), (end[0] - 1, end[1] + h1, end[2]), end], steps))
                    r = tightest(pts)
                    if r >= P.CABLE_R - 2:
                        best = max(best or (-99, []), (min(r, P.CABLE_R) + rise, pts))
    if best is None:
        raise RuntimeError("no path for the cable on a wall")
    x, y, z = best[1][-1]
    return best[1] + [(x, y - 30, z)]


# --- Cables inside ------------------------------------------------------------------------------
def inside():
    """Length that the two cables of the screen need. The ribbon folds once, flat on the metal."""
    fold = (P.TRAY_GAP[0] + P.TRAY_GAP[1]) / 2 + 4
    low = P.BOARD_Z - P.BOARD_RIBBON_Z - P.RIBBON_BEND
    socket = P.BOARD_X + P.BOARD_RIBBON_Y
    ribbon = [(socket, P.BOARD_MID_Y, P.BOARD_Z - P.BOARD_RIBBON_Z), (socket, P.BOARD_MID_Y, low), (fold, P.BOARD_MID_Y, low), (fold, P.TRAY_GLASS_Y - 2, low),
              (fold, P.TRAY_GLASS_Y + 3, P.SCREEN_BODY_T + 0.6), (fold, P.SCREEN_RIBBON[1], P.SCREEN_BODY_T + 0.6), (P.SCREEN_RIBBON[0], P.SCREEN_RIBBON[1], P.SCREEN_BODY_T + 0.6)]
    x = P.TRAY_GAP[0] + 5
    power = [(P.BOARD_X + P.BOARD_POWER_Y, P.BOARD_MID_Y, P.BOARD_Z - P.BOARD_TOP_T), (x, P.TRAY_GLASS_Y - 2, 4.0), (x, P.TRAY_GLASS_Y + 4, P.SCREEN_BODY_T + 1.5),
             (P.SCREEN_POWER[0] - 12, P.SCREEN_POWER[1], P.SCREEN_BODY_T + 1.5), (P.SCREEN_POWER[0], P.SCREEN_POWER[1], P.SCREEN_BODY_T + 1.5)]
    long = lambda p: sum(math.dist(a, b) for a, b in zip(p, p[1:])) + 10        # 10 for the bends     # noqa: E731
    return ribbon, long(ribbon), power, long(power)


if __name__ == "__main__":
    ok = True

    def say(what, value, least, unit="mm"):
        global ok
        good = value >= least
        ok &= good
        print(f"{'ok  ' if good else 'BAD '} {what}: {value:.1f} {unit}, wants at least {least:g}")

    for way in WAYS:
        touch, behind, weight, deep = push_to_tip(way)
        print(f"     {way}: weighs {weight / 9.81 * 1000:.0f} g, stands on {deep:.0f} mm of shelf, slides at about {0.2 * weight:.1f} to {0.4 * weight:.1f} N")
        say(f"Push on the picture that tips it, worst spot, {way}", touch, 2.4, "N")
        say(f"Push from behind at the top that tips it, {way}", behind, 0.8, "N")
        say(f"Tightest bend of the USB-C cable, standing, {way}", tightest(standing(way)), P.CABLE_R)
        say(f"Tightest bend of the USB-C cable, on a wall, {way}", tightest(on_wall(way)), P.CABLE_R - 2)
    _, ribbon, _, power = inside()
    say("Spare ribbon cable", P.RIBBON_L - ribbon, 10)
    say("Spare power cable", P.POWER_L - power, 10)
    grip = P.SCREW_L - (P.BACK_Z - P.SCREEN_T)
    say("Screw in the metal thread", grip, 2.5)
    say("Room below the tip of the screw", P.SCREEN_THREAD - grip, 0.5)
    say("Screw heads stay inside the rim", P.RIM_Z - P.BACK_Z - P.SCREW_HEAD_T, 0.2)
    say("Printed disc stays inside the rim", P.RIM_Z - P.DISC_OUT_Z - P.DISC_GAP, 0.2)
    say("Cable of the plug above the table, portrait", P.OUT_W / 2 - (P.PLUG_X + P.PLUG_L + P.CABLE_R + 2 + P.CABLE_D / 2), 10)
    sys.exit(0 if ok else 1)
