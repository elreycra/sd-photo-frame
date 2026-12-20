#!/usr/bin/env python3
"""Puts new software into the installer.

    python3 installer/make.py IMAGES VERSION

IMAGES is the folder that firmware/tools/make-images.sh has filled. Each image is cut
into its parts and the settings of the frame are left out, so that installing a newer
version keeps the Wi-Fi and the phones.
"""
import hashlib
import json
import pathlib
import struct
import sys

START = 0x2000  # the image starts here in the flash
TABLE = 0x10000
HERE = pathlib.Path(__file__).parent / "firmware"
BUILDS = [
    ("old", "photoframe-chip-v1.bin", "chip 1.x", 100, 199),
    ("new", "photoframe-chip-v3.bin", "chip 3.0 or newer", 300, 399),
]


def partitions(image):
    """Reads the list of partitions out of the image: name -> (offset, size)."""
    found = {}
    at = TABLE - START
    while image[at : at + 2] == b"\xaa\x50":
        offset, size = struct.unpack_from("<II", image, at + 4)
        found[image[at + 12 : at + 28].split(b"\0")[0].decode()] = (offset, size)
        at += 32
    return found


def main(images, version):
    builds, settings = [], set()
    for folder, file, name, low, high in BUILDS:
        image = (pathlib.Path(images) / file).read_bytes()
        table = partitions(image)
        parts = []
        for part, offset, size in [
            ("bootloader", START, TABLE - START),
            ("partition-table", TABLE, 0x1000),
            ("start-record", *table["otadata"]),
            ("photoframe", *table["ota_0"]),
        ]:
            data = image[offset - START : offset - START + size]
            if part == "bootloader":
                data = data.rstrip(b"\xff")
                data += b"\xff" * (-len(data) % 16)
            assert data, part
            path = HERE / folder / f"{part}.bin"
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(data)
            parts.append({"file": f"{folder}/{part}.bin", "offset": offset, "sha256": hashlib.sha256(data).hexdigest()})
        settings.add(table["nvs"])
        builds.append({"name": name, "minRevision": low, "maxRevision": high, "parts": parts})
    ((offset, size),) = settings  # the same place in both
    manifest = {"version": version, "settings": {"offset": offset, "size": size}, "builds": builds}
    (HERE / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")


main(*sys.argv[1:])
