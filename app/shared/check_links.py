#!/usr/bin/env python3
"""Reads links.json and invites.json with a third, independent reader.

The apps have their own. This one only makes sure that the examples agree with the rules
in app-design.md and sending-from-away.md. Needs Python 3.9 or later and nothing else.
"""
import base64
import json
import pathlib
import re
import sys
from urllib.parse import unquote

HOST = r"[a-z0-9](?:[a-z0-9-]{0,61}[a-z0-9])?"
ADDRESS = re.compile(rf"(https?)://({HOST}(?:\.{HOST})+)(?::(\d{{1,5}}))?", re.I)
TRIAL_HOSTS = ("127.0.0.1", "10.0.2.2")     # the fake mailbox, for debug builds


def mailbox(text, debug):
    """The address in its one normal form, or None."""
    m = ADDRESS.fullmatch(text)
    if not m:
        return None
    scheme, host, port = m[1].lower(), m[2].lower(), m[3]
    if scheme == "http" and not (debug and host in TRIAL_HOSTS):
        return None
    if port is not None and not 1 <= int(port) <= 65535:
        return None
    usual = {"https": 443, "http": 80}[scheme]
    return f"{scheme}://{host}" + (f":{int(port)}" if port and int(port) != usual else "")


def typed_address(text, debug=False):
    text = text.strip()
    if "://" not in text:
        text = "https://" + text
    return mailbox(text[:-1] if text.endswith("/") else text, debug)


def password(text):
    text = text.strip()
    return text if re.fullmatch(r"[ -~]{16,200}", text) else None


def invite(text, debug=False):
    front, mark, rest = text.strip().partition("#")
    fields = {}
    for part in rest.split("&"):
        name, _, value = part.partition("=")
        if name in fields:
            return None
        fields[name] = value
    if re.fullmatch(r"photoframe://join/?", front, re.I):
        where = unquote(fields.get("u", ""))
        where = where if "://" in where else "https://" + where
    else:
        where = front[:-1] if front.endswith("/") else front
    url = mailbox(where, debug)
    box, token, key = (fields.get(k, "") for k in "btk")
    if not mark or url is None or not re.fullmatch(r"[A-Za-z0-9_-]{22,100}", box) or not re.fullmatch(r"[A-Za-z0-9_-]{22,128}", token):
        return None
    if not re.fullmatch(r"[A-Za-z0-9_-]{43}", key) or len(base64.urlsafe_b64decode(key + "=")) != 32:
        return None
    size = re.fullmatch(r"(\d{1,5})x(\d{1,5})", fields.get("d", ""))
    tall = size and int(size[1]) < int(size[2])
    return {"mailbox": url, "box": box, "token": token, "key": key, "hangs": "portrait" if tall else "landscape"}


def local(host):
    if host.endswith(".local"):
        return re.fullmatch(rf"{HOST}(?:\.{HOST})*\.local", host) is not None
    n = [int(x) for x in host.split(".")] if re.fullmatch(r"(0|[1-9]\d{0,2})(\.(0|[1-9]\d{0,2})){3}", host, re.A) else [256]
    return max(n) < 256 and (n[0] in (10, 127) or n[:2] in ([192, 168], [169, 254]) or n[0] == 172 and 16 <= n[1] <= 31)


def frame_code(text):
    m = re.fullmatch(r"http://([^/:@?#]+)(?::(\d{1,5}))?/?#c=(\d{6})", text, re.I | re.A)
    if not m or not local(m[1].lower()) or not 1 <= int(m[2] or 80) <= 65535:
        return None
    return {"host": m[1].lower(), "port": int(m[2] or 80), "code": m[3]}


def main():
    here = pathlib.Path(__file__).parent
    wrong, count = [], 0

    def expect(what, text, got, want):
        nonlocal count
        count += 1
        if got != want:
            wrong.append(f"{what} {text!r}\n   is    {got}\n   wants {want}")

    codes = json.loads((here / "links.json").read_text())
    for c in codes["good"]:
        expect("code", c["link"], frame_code(c["link"]), {k: c[k] for k in ("host", "port", "code")})
    for c in codes["bad"]:
        expect("code", c["link"], frame_code(c["link"]), None)

    d = json.loads((here / "invites.json").read_text())
    answer = ("mailbox", "box", "token", "key", "hangs")
    for kind, field, read, want in [("addresses", "typed", typed_address, lambda c: c["url"]),
                                    ("invites", "link", invite, lambda c: {k: c[k] for k in answer})]:
        for c in d[kind]["good"]:
            expect(kind, c[field], read(c[field], debug=True), want(c))
            expect(kind + " in a normal build", c[field], read(c[field]), None if c.get("debugOnly") else want(c))
        for c in d[kind]["bad"]:
            expect(kind, c[field], read(c[field], debug=True), None)
    for c in d["passwords"]["good"]:
        expect("password", c["typed"], password(c["typed"]), c["password"])
    for c in d["passwords"]["bad"]:
        expect("password", c["typed"], password(c["typed"]), None)

    if wrong:
        sys.exit("\n".join(wrong))
    print(f"links.json and invites.json follow the rules, {count} checks")


if __name__ == "__main__":
    main()
