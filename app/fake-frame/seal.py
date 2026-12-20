"""Seals and opens mailbox items, section 5 of docs/interfaces.md.

Only for the fake frame and its tests. Uses the `cryptography` package if it is there. If not,
the slow version below does the same, so nothing has to be installed. It takes a few seconds
for a photo and is not safe against someone who can measure time. Never use it in an app.
"""
import json
import re
import secrets
import struct
from datetime import datetime

try:
    from cryptography.exceptions import InvalidTag
    from cryptography.hazmat.primitives.ciphers.aead import AESGCM
except ImportError:
    AESGCM = None

VERSION = b"\x01"


class CannotOpen(Exception):
    """The reason is one of the words in docs/test-vectors/README.md."""


def seal(key, text, photo, iv=None):
    """`text` is the JSON as bytes. The IV is only given in tests."""
    iv = iv or secrets.token_bytes(12)
    plain = struct.pack(">I", len(text)) + text + photo
    return VERSION + iv + _gcm(key, iv, plain, VERSION)


def open_item(key, item):
    """Gives (fields, photo). A missing field is an empty text."""
    if len(item) < 29:
        raise CannotOpen("too_short")
    if item[:1] != VERSION:
        raise CannotOpen("bad_version")
    plain = _ungcm(key, item[1:13], item[13:], VERSION)
    if plain is None:
        raise CannotOpen("auth_failed")
    size = struct.unpack(">I", plain[:4])[0] if len(plain) >= 4 else -1
    if size < 0 or size > len(plain) - 4 or size == len(plain) - 4:     # no length, or no photo after the JSON
        raise CannotOpen("bad_format")
    try:
        fields = json.loads(plain[4:4 + size].decode("utf-8"))
    except ValueError:
        raise CannotOpen("bad_format") from None
    if not isinstance(fields, dict):
        raise CannotOpen("bad_format")
    texts = {k: fields[k] if isinstance(fields.get(k), str) else "" for k in ("takenAt", "caption", "sender")}
    texts["takenAt"] = _when(texts["takenAt"])
    return texts, plain[4 + size:]


def _when(text):
    text = re.sub(r"\.\d+Z$", "Z", text)
    try:
        datetime.strptime(text, "%Y-%m-%dT%H:%M:%SZ")
        return text
    except ValueError:
        return ""


# --- AES-256-GCM ----------------------------------------------------------------

def _gcm(key, iv, plain, extra):
    if AESGCM:
        return AESGCM(key).encrypt(iv, plain, extra)
    return slow_encrypt(key, iv, plain, extra)


def _ungcm(key, iv, sealed, extra):
    if not AESGCM:
        return slow_decrypt(key, iv, sealed, extra)
    try:
        return AESGCM(key).decrypt(iv, sealed, extra)
    except InvalidTag:
        return None


def _make_tables():
    """The S-box and the four tables that join it with the mixing step."""
    power, log, x = [0] * 255, [0] * 256, 1
    for i in range(255):
        power[i], log[x] = x, i
        x ^= x << 1 ^ (0x11B if x & 0x80 else 0)
    box = []
    for v in range(256):
        b = power[-log[v] % 255] if v else 0
        box.append(b ^ _turn8(b, 1) ^ _turn8(b, 2) ^ _turn8(b, 3) ^ _turn8(b, 4) ^ 0x63)
    double = [v << 1 ^ (0x11B if v & 0x80 else 0) for v in range(256)]
    first = [double[s] << 24 | s << 16 | s << 8 | double[s] ^ s for s in box]
    return box, [[v >> 8 * n | (v << 32 - 8 * n) & 0xFFFFFFFF for v in first] for n in range(4)]


def _turn8(b, n):
    return (b << n | b >> 8 - n) & 0xFF


BOX, (T0, T1, T2, T3) = _make_tables()


def _round_keys(key):
    w = list(struct.unpack(">8I", key))
    part = lambda v: BOX[v >> 24] << 24 | BOX[v >> 16 & 255] << 16 | BOX[v >> 8 & 255] << 8 | BOX[v & 255]
    r = 1
    for i in range(8, 60):
        t = w[-1]
        if i % 8 == 0:
            t = part((t << 8 | t >> 24) & 0xFFFFFFFF) ^ r << 24
            r <<= 1
        elif i % 8 == 4:
            t = part(t)
        w.append(w[i - 8] ^ t)
    return w


def _block(w, a, b, c, d):
    a ^= w[0]; b ^= w[1]; c ^= w[2]; d ^= w[3]
    for i in range(4, 56, 4):
        a, b, c, d = (T0[a >> 24] ^ T1[b >> 16 & 255] ^ T2[c >> 8 & 255] ^ T3[d & 255] ^ w[i],
                      T0[b >> 24] ^ T1[c >> 16 & 255] ^ T2[d >> 8 & 255] ^ T3[a & 255] ^ w[i + 1],
                      T0[c >> 24] ^ T1[d >> 16 & 255] ^ T2[a >> 8 & 255] ^ T3[b & 255] ^ w[i + 2],
                      T0[d >> 24] ^ T1[a >> 16 & 255] ^ T2[b >> 8 & 255] ^ T3[c & 255] ^ w[i + 3])
    last = lambda p, q, r, s, k: (BOX[p >> 24] << 24 | BOX[q >> 16 & 255] << 16 | BOX[r >> 8 & 255] << 8 | BOX[s & 255]) ^ k
    return last(a, b, c, d, w[56]), last(b, c, d, a, w[57]), last(c, d, a, b, w[58]), last(d, a, b, c, w[59])


def _stream(w, iv, data):
    """Counter mode from 2 on. 1 belongs to the tag."""
    n = struct.unpack(">3I", iv)
    blocks = (len(data) + 15) // 16
    words = []
    for i in range(blocks):
        words += _block(w, *n, i + 2)
    stream = struct.pack(f">{4 * blocks}I", *words)[:len(data)]
    return (int.from_bytes(data, "big") ^ int.from_bytes(stream, "big")).to_bytes(len(data), "big")


def _tag(w, iv, sealed, extra):
    h = int.from_bytes(struct.pack(">4I", *_block(w, 0, 0, 0, 0)), "big")
    tables, v = [], h
    for _ in range(16):                     # one table per byte of a block
        one = [0] * 256
        bit = 128
        while bit:
            one[bit] = v
            v = v >> 1 ^ (0xE1 << 120 if v & 1 else 0)
            bit >>= 1
        for i in range(256):
            low = i & -i
            if i != low:
                one[i] = one[i ^ low] ^ one[low]
        tables.append(one)
    pad = lambda b: b + bytes(-len(b) % 16)
    data = pad(extra) + pad(sealed) + struct.pack(">QQ", 8 * len(extra), 8 * len(sealed))
    y = 0
    for i in range(0, len(data), 16):
        mixed = y ^ int.from_bytes(data[i:i + 16], "big")
        y = 0
        for table, byte in zip(tables, mixed.to_bytes(16, "big")):
            y ^= table[byte]
    first = int.from_bytes(struct.pack(">4I", *_block(w, *struct.unpack(">3I", iv), 1)), "big")
    return (y ^ first).to_bytes(16, "big")


def slow_encrypt(key, iv, plain, extra):
    w = _round_keys(key)
    sealed = _stream(w, iv, plain)
    return sealed + _tag(w, iv, sealed, extra)


def slow_decrypt(key, iv, sealed, extra):
    w = _round_keys(key)
    if not secrets.compare_digest(_tag(w, iv, sealed[:-16], extra), sealed[-16:]):
        return None
    return _stream(w, iv, sealed[:-16])
