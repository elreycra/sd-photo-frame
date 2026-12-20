#!/usr/bin/env python3
"""Builds the software for both kinds of chip and writes what the web installer needs.

    . ~/esp/esp-idf-v6.0.3/export.sh
    python3 firmware/tools/make_installer.py OUT [CARD]

OUT gets manifest.json and the parts it names. Each part goes to its own place in the
flash, and none of them touches the settings, so a newer version keeps the Wi-Fi, the
phones and the mailbox. The manifest also says where the settings are, for a page that
offers to start fresh.

CARD gets the two files for an update from the memory card.

One program cannot run on both groups of the ESP32-P4, so there are two. Which chips
each one accepts is read from the program itself: it refuses to start on others.
"""
import hashlib
import json
import os
import pathlib
import shutil
import struct
import subprocess
import sys

TOP = pathlib.Path(__file__).resolve().parent.parent
BOARD = "waveshare_p4_wifi6_dsi_touch_a_10_1"
BUILDS = [
    ("old", "chip before 3.0", "chip-v1", "sdkconfig.defaults;sdkconfig.rev1"),
    ("new", "chip 3.0 or newer", "chip-v3", "sdkconfig.defaults"),
]
PARTS = [("bootloader", "bootloader"), ("partition-table", "partition-table"), ("start-record", "otadata"), ("photoframe", "app")]
SECTOR = 4096  # flash can only be erased in pieces of this size
ESP32_P4 = 18


def build(name, defaults):
    folder = TOP / f"build-{name}"
    idf = pathlib.Path(os.environ["IDF_PATH"]) / "tools/idf.py"
    options = [f"-DSDKCONFIG={folder}/sdkconfig", f"-DSDKCONFIG_DEFAULTS={defaults}", "-DIDF_TARGET=esp32p4"]
    for command in (
        [sys.executable, str(idf), "-B", str(folder), *options, "reconfigure"],
        ["ninja", "-C", str(folder), "-j", os.environ.get("JOBS", "4")],
    ):
        done = subprocess.run(command, cwd=TOP, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        if done.returncode:
            sys.exit(done.stdout[-4000:] + "\nThe build failed, see above.")
    return folder


def chips(image, what):
    """The lowest and the highest chip revision this image accepts, as major x 100 + minor."""
    magic, chip, low, high = struct.unpack_from("<B11xHxHH", image)
    assert magic == 0xE9 and chip == ESP32_P4, f"{what} is not a program for the ESP32-P4"
    return low, high


def partitions(table):
    found = {}
    for at in range(0, len(table), 32):
        if table[at : at + 2] != b"\xaa\x50":
            break
        offset, size = struct.unpack_from("<II", table, at + 4)
        found[table[at + 12 : at + 28].rstrip(b"\0").decode()] = (offset, size)
    return found


def check_places(parts, settings):
    """Nothing may run into something else, also not while whole sectors are erased."""
    used = sorted([(offset, offset - offset % SECTOR, -(-(offset + size) // SECTOR) * SECTOR, name) for name, offset, size in [*parts, ("settings", *settings)]])
    for (_, _, end, name), (_, begin, _, after) in zip(used, used[1:]):
        assert end <= begin, f"{name} runs into {after}"


def main(out, card=None):
    if not os.environ.get("IDF_PATH"):
        sys.exit("Load ESP-IDF first, see README.md")
    if " " in str(TOP):
        sys.exit(f"ESP-IDF cannot build in a folder with a space in its path: {TOP}")
    out = pathlib.Path(out)
    builds, versions, places = [], set(), set()
    for short, name, kind, defaults in BUILDS:
        folder = build(kind, defaults)
        # ESP-IDF's own list of what goes where.
        flash = json.loads((folder / "flasher_args.json").read_text())
        data = {part: (folder / flash[key]["file"]).read_bytes() for part, key in PARTS}
        offsets = {part: int(flash[key]["offset"], 0) for part, key in PARTS}

        table = partitions(data["partition-table"])
        assert offsets["photoframe"] == table["ota_0"][0] and len(data["photoframe"]) <= table["ota_0"][1]
        # An empty start record means: start the program in the first slot, the one we write.
        assert (offsets["start-record"], len(data["start-record"])) == table["otadata"] and set(data["start-record"]) == {0xFF}
        check_places([(part, offsets[part], len(data[part])) for part, _ in PARTS], table["nvs"])
        low, high = chips(data["photoframe"], "photoframe.bin")
        assert (low, high) == chips(data["bootloader"], "bootloader.bin")
        versions.add(data["photoframe"][48:80].rstrip(b"\0").decode())
        places.add(table["nvs"])

        (out / short).mkdir(parents=True, exist_ok=True)
        parts = []
        for part, _ in PARTS:
            file = f"{short}/{part}.bin"
            (out / file).write_bytes(data[part])
            parts.append({"file": file, "offset": offsets[part], "sha256": hashlib.sha256(data[part]).hexdigest()})
        builds.append({"name": name, "minRevision": low, "maxRevision": high, "parts": parts})
        if card:
            pathlib.Path(card).mkdir(parents=True, exist_ok=True)
            shutil.copyfile(folder / flash["app"]["file"], pathlib.Path(card) / f"photoframe-{kind}-update.bin")
        print(f"{name}: revisions {low} to {high}")
        for part, _ in PARTS:
            print(f"  {offsets[part]:#9x} {len(data[part]):9,} bytes  {short}/{part}.bin")
    (version,), ((offset, size),) = versions, places  # the same in both
    manifest = {"version": version, "board": BOARD, "settings": {"offset": offset, "size": size}, "builds": builds}
    (out / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")
    print(f"Version {version}. Settings: {size:,} bytes at {offset:#x}, not touched.")


if __name__ == "__main__":
    if len(sys.argv) not in (2, 3):
        sys.exit(__doc__)
    main(*sys.argv[1:])
