#!/usr/bin/env python3
"""Writes the table of time zones into components/frame/src/pf_zones.c.

Phones send a name such as Europe/Madrid. The frame needs the rule behind it, such
as CET-1CEST,M3.5.0,M10.5.0/3. The last line of every file of the time zone database
(public domain, https://www.iana.org/time-zones) has that rule.

    python3 tools/make_zones.py [folder]      usually /usr/share/zoneinfo
"""
import pathlib
import sys

TOP = pathlib.Path(__file__).resolve().parent.parent
OUT = TOP / "components/frame/src/pf_zones.c"
folder = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else "/usr/share/zoneinfo").resolve()

zones = {}
for path in sorted(folder.rglob("*")):
    name = path.relative_to(folder).as_posix()
    if not path.is_file() or name.split("/")[0] in ("posix", "right", "posixrules", "Factory", "localtime"):
        continue
    data = path.read_bytes()
    if data[:4] != b"TZif":
        continue
    rule = data.rstrip(b"\n").rsplit(b"\n", 1)[-1].decode()
    assert rule and rule.isascii(), name
    zones[name] = rule

rules = sorted(set(zones.values()))
version = next((folder / n for n in ("+VERSION", "version") if (folder / n).exists()), None)
version = version.read_text().strip() if version else "unknown"
OUT.write_text(
    f"/* Made by tools/make_zones.py from the time zone database, version {version}.\n"
    " * Public domain, https://www.iana.org/time-zones. Do not edit. */\n"
    '#include "pf_clock.h"\n\n'
    f"const char *const pf_zone_rules[{len(rules)}] = {{\n" + "".join(f'    "{r}",\n' for r in rules) + "};\n\n"
    f"const size_t pf_zone_count = {len(zones)};\n"
    f"const pf_zone pf_zones[{len(zones)}] = {{\n"
    + "".join(f'    {{ "{n}", {rules.index(r)} }},\n' for n, r in sorted(zones.items())) + "};\n")
print(f"{len(zones)} names, {len(rules)} rules, version {version}")
