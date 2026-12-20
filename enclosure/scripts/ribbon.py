"""The way of the wide flat cable from the screen to the board. Plain Python, run  python3 ribbon.py

The cable is a band that bends but does not stretch. It leaves the screen's socket to the right,
makes a loose loop, runs down to the tray, makes a second loop under the board and goes up into
the DISPLAY socket. The same face of it points the same way at both ends. Its contacts are on opposite
faces, so the two sockets must have theirs on opposite sides. See NOTES.md, "Cables".
"""
import importlib.util
import math
import pathlib


def _module(name):
    spec = importlib.util.spec_from_file_location(f"frame_{name}", pathlib.Path(__file__).resolve().parent / f"{name}.py")
    m = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(m)
    return m


P = _module("stl").P


def _cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def _add(*v):
    return tuple(sum(q) for q in zip(*v))


def _mul(k, a):
    return tuple(k * q for q in a)


def _dot(a, b):
    return sum(x * y for x, y in zip(a, b))


class Band:
    """bends: (s, angle between bend line and cable, radius, how far it bends, +1 or -1). s is measured along the middle."""

    def __init__(self, start, along, wide, width, length, bends):
        self.start, self.along, self.wide, self.up = start, along, wide, _cross(along, wide)
        self.width, self.length, self.bends = width, length, bends

    def at(self, s, v=0.0):
        """Place of the point s along and v across, and the directions along, wide and up there."""
        p, t, w = (s, v, 0.0), (1.0, 0.0, 0.0), (0.0, 1.0, 0.0)
        for s0, deg, r, turn, side in reversed(self.bends):
            c, k = math.cos(math.radians(deg)), math.sin(math.radians(deg))
            axis, e, up = (c, k, 0.0), (k, -c, 0.0), (0.0, 0.0, float(side))
            q = (s - s0) * k - v * c                            # how far the point lies behind the bend line
            if q <= 0:
                continue
            a = min(q / r, math.radians(turn))
            ca, sa = math.cos(a), math.sin(a)

            def spin(d):
                x, y, z = _dot(d, axis), _dot(d, e), _dot(d, up)
                return _add(_mul(x, axis), _mul(y * ca - z * sa, e), _mul(y * sa + z * ca, up))
            foot = (s0, 0.0, 0.0)
            rest = _add(p, _mul(-1.0, _add(foot, _mul(r * a, e))))
            p = _add(foot, _mul(r * sa, e), _mul(r * (1 - ca), up), spin(rest))
            t, w = spin(t), spin(w)

        def real(d):
            return _add(_mul(d[0], self.along), _mul(d[1], self.wide), _mul(d[2], self.up))
        return _add(self.start, real(p)), real(t), real(w), real(_cross(t, w))

    def pieces(self, short=0.8, long=10.0, strips=3):
        """The band as small flat pieces: (middle, along, wide, up, length, width). Long ones where it is straight."""
        out, wide = [], self.width / strips
        for j in range(strips):
            v, s = (j + 0.5) * wide - self.width / 2, 0.0
            while s < self.length - 1e-6:
                size = min(short, self.length - s)
                first = self.at(s + 1e-4, v)[3]
                while size < min(long, self.length - s) and _dot(first, self.at(s + size + short, v)[3]) > 0.999999 and _dot(self.at(s + 1e-4, v)[1], self.at(s + size + short, v)[1]) > 0.999999:
                    size = min(size + short, self.length - s)
                out.append((*self.at(s + size / 2, v), size, wide))
                s += size
        return out


def _solve(f, v):
    for _ in range(60):
        e = f(v)
        if max(map(abs, e)) < 1e-7:
            return v
        n = len(v)
        a = [[(f([v[k] + (1e-4 if k == j else 0) for k in range(n)])[i] - e[i]) / 1e-4 for j in range(n)] + [-e[i]] for i in range(n)]
        for i in range(n):
            q = max(range(i, n), key=lambda r: abs(a[r][i]))
            a[i], a[q] = a[q], a[i]
            for r in range(n):
                if r != i:
                    g = a[r][i] / a[i][i]
                    a[r] = [x - g * y for x, y in zip(a[r], a[i])]
        step = [a[i][n] / a[i][i] for i in range(n)]
        k = min(1.0, 8 / max(map(abs, step)))
        v = [x + k * y for x, y in zip(v, step)]
    raise RuntimeError("the cable does not reach the board")


def way(x1=P.RIBBON_X1):
    """The cable in the finished frame. x1 is the middle of the first loop."""
    r, x = P.RIBBON_R, P.SCREEN_SLOT_X
    quarter = r * math.pi / 2
    first = P.RIBBON_END + quarter + x1 - x - r
    side = P.BOARD_Z - P.BOARD_RIBBON_Z                                     # open end of the board's socket
    over = P.RIBBON_LOW_Z + 2 * r                                           # height where it enters the tray
    ridge = P.SCREEN_RIDGE_Z + P.RIBBON_T / 2 + 2 * P.RIBBON_AIR + 0.1      # height where it crosses the ridge
    top = P.SCREEN_SOCKET_Z + P.RIBBON_END + r - 2 * r                      # height after the first loop

    def band(v, length=400.0):
        turn, second, last = v
        def dip(middle, high):                                              # two soft bends that lower the cable  # noqa: E306
            a = math.acos(1 - abs(high) / 12)
            return [(middle - 6 * a, 90, 6, math.degrees(a), 1 if high > 0 else -1), (middle, 90, 6, math.degrees(a), -1 if high > 0 else 1)]
        return Band((x, P.SCREEN_RIBBON[1], P.SCREEN_SOCKET_Z), (0.0, 0.0, 1.0), (0.0, 1.0, 0.0), P.RIBBON_W, length,
                    [(P.RIBBON_END, 90, r, 90, -1), (first, turn, r, 180, -1), *dip(second - 46, top - ridge), *dip(second - 16.5, ridge - over),
                     (second, turn, r, 180, 1), (last, 90, r, 90, 1)])

    def miss(v):
        end, along, _, _ = band(v).at(v[2] + quarter + 0.01)
        return end[0] - (P.BOARD_X + P.BOARD_SLOT_Y), end[1] - P.BOARD_MID_Y, v[1] - v[2] + P.RIBBON_UNDER
    v = _solve(miss, [58.0, 140.0, 140.0 + P.RIBBON_UNDER])
    end = v[2] + quarter
    b = band(v)
    b.end = side - b.at(end)[0][2]                                          # straight piece left at the board
    b.length = end + b.end
    return b


def full():
    """The same way with no cable left over: the first loop reaches further out. 3 mm sit in each socket."""
    low, high, want = P.RIBBON_X1, P.RIBBON_X1 + 30, P.RIBBON_L - 2 * 3
    while high - low > 0.01:
        middle = (low + high) / 2
        low, high = (middle, high) if way(middle).length < want else (low, middle)
    return way(low)


if __name__ == "__main__":
    b = way()
    for s in range(0, int(b.length) + 1, 8):
        print(f"{s:4} mm along: x {b.at(s)[0][0]:6.1f}  y {b.at(s)[0][1]:6.1f}  z {b.at(s)[0][2]:5.1f}")
    print(f"length {b.length:.0f} mm, smallest bend {min(q[2] for q in b.bends):.1f} mm, straight end at the board {b.end:.1f} mm")
