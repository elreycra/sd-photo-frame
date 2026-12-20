"""Draws the code to scan. Only what the fake frame needs: up to 53 bytes, in one size
(version 3, error correction L, 29x29 squares), following ISO/IEC 18004."""

SIZE, DATA, CHECK = 29, 55, 15


def _check_bytes(data):
    """Reed-Solomon over GF(256) with the polynomial 0x11D."""
    def times(a, b):
        out = 0
        while b:
            if b & 1:
                out ^= a
            a = a << 1 ^ (0x11D if a & 0x80 else 0)
            b >>= 1
        return out

    generator, root = [1], 1
    for _ in range(CHECK):
        generator = [a ^ times(b, root) for a, b in zip(generator + [0], [0] + generator)]
        root = times(root, 2)
    rest = list(data) + [0] * CHECK
    for i in range(len(data)):
        lead = rest[i]
        for k, g in enumerate(generator):
            rest[i + k] ^= times(g, lead)
    return rest[len(data):]


def squares(text):
    """Rows of True for black and False for white."""
    raw = text.encode()
    if len(raw) > DATA - 2:
        raise ValueError("too long for this code")
    bits = f"0100{len(raw):08b}" + "".join(f"{b:08b}" for b in raw) + "0000"
    data = [int(bits[i:i + 8], 2) for i in range(0, len(bits), 8)]
    data += [(0xEC, 0x11)[i % 2] for i in range(DATA - len(data))]
    stream = "".join(f"{b:08b}" for b in data + _check_bytes(data)) + "0" * 7

    grid = [[None] * SIZE for _ in range(SIZE)]

    def finder(top, left):
        for r in range(-1, 8):
            for c in range(-1, 8):
                if 0 <= top + r < SIZE and 0 <= left + c < SIZE:
                    grid[top + r][left + c] = max(abs(r - 3), abs(c - 3)) not in (2, 4)

    finder(0, 0), finder(0, SIZE - 7), finder(SIZE - 7, 0)
    for r in range(-2, 3):
        for c in range(-2, 3):
            grid[22 + r][22 + c] = max(abs(r), abs(c)) != 1
    for i in range(8, SIZE - 8):
        grid[6][i] = grid[i][6] = i % 2 == 0

    # Error correction L and mask 0, with their own check bits.
    kind = rest = 0b01000
    for _ in range(10):
        rest = rest << 1 ^ (rest >> 9) * 0x537
    form = (kind << 10 | rest) ^ 0x5412
    bit = lambda i: bool(form >> i & 1)
    for i in range(6):
        grid[i][8] = bit(i)
        grid[8][5 - i] = bit(9 + i)
    grid[7][8], grid[8][8], grid[8][7] = bit(6), bit(7), bit(8)
    for i in range(8):
        grid[8][SIZE - 1 - i] = bit(i)
    for i in range(8, 15):
        grid[SIZE - 15 + i][8] = bit(i)
    grid[SIZE - 8][8] = True

    at, up = 0, True
    for right in (28, 26, 24, 22, 20, 18, 16, 14, 12, 10, 8, 5, 3, 1):
        for r in range(SIZE - 1, -1, -1) if up else range(SIZE):
            for c in (right, right - 1):
                if grid[r][c] is None:
                    grid[r][c] = (stream[at] == "1") != ((r + c) % 2 == 0)
                    at += 1
        up = not up
    assert at == len(stream)
    return grid


def svg(text, pixels=232):
    """An image for a web page, with the white edge that scanners need."""
    edge = SIZE + 8
    path = "".join(f"M{c + 4} {r + 4}h1v1h-1z" for r, row in enumerate(squares(text)) for c, on in enumerate(row) if on)
    return (f'<svg xmlns="http://www.w3.org/2000/svg" width="{pixels}" height="{pixels}" viewBox="0 0 {edge} {edge}" '
            f'shape-rendering="crispEdges" role="img" aria-label="Code to scan"><rect width="{edge}" height="{edge}" fill="#fff"/>'
            f'<path d="{path}"/></svg>')
