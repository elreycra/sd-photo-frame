#!/usr/bin/env python3
"""A stand-in for the photo frame, so the apps can be tried without hardware.

It follows sections 1 to 3 of docs/interfaces.md and docs/home-api.md. It is
stricter than the real frame on purpose: a picture that breaks section 2 is refused,
so mistakes in an app show up here. Only Python 3.9 or later is needed.

    python3 fake_frame.py            for an iPhone simulator or Android emulator here
    python3 fake_frame.py --lan      also for real phones on the same Wi-Fi

Open http://127.0.0.1:8080/fake to see the screen and to cause trouble.
"""
import argparse
import base64
import binascii
import hashlib
import html
import io
import json
import os
import pathlib
import re
import secrets
import shutil
import signal
import socket
import struct
import subprocess
import sys
import tempfile
import threading
import time
from datetime import datetime, timezone
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs, unquote, urlsplit

import qr

try:
    import zoneinfo
    TIME_ZONES = zoneinfo.available_timezones()
except ImportError:
    TIME_ZONES = set()
if not TIME_ZONES:  # some computers have no list, so only look at the form
    TIME_ZONES = type("AnyName", (), {"__contains__": lambda _, v: bool(re.fullmatch(r"[A-Za-z0-9_+-]+(/[A-Za-z0-9_+-]+){0,2}", v))})()

MAX_BYTES = 30_000_000      # section 2, "keep full size"
NORMAL_BYTES = 4_000_000    # section 2
NORMAL_SIDE = 2560
START_SETTINGS = {
    "name": "Fake frame", "hangs": "landscape",
    "slideshow": {"seconds": 30, "order": "shuffled"},
    "schedule": {"enabled": False, "on": "07:00", "off": "22:00"},
    "timeZone": "UTC", "brightness": 80,
}


class ApiError(Exception):
    def __init__(self, status, code, message, **more):
        super().__init__(message)
        self.status, self.body = status, {"error": {"code": code, "message": message, **more}}


def now():
    return datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")


# --- JPEG headers ---------------------------------------------------------------

def read_jpeg(data):
    """Facts from the header, or None if this is not a JPEG."""
    if data[:2] != b"\xff\xd8":
        return None
    out = {"rotation": 1, "location": False, "profile": None}
    i = 2
    while i + 4 <= len(data):
        if data[i] != 0xFF:
            return None
        marker, length = data[i + 1], struct.unpack(">H", data[i + 2:i + 4])[0]
        if marker == 0xFF:
            i += 1
            continue
        body = data[i + 4:i + 2 + length]
        if 0xC0 <= marker <= 0xCF and marker not in (0xC4, 0xC8, 0xCC):
            if len(body) < 6:
                return None
            height, width, parts = struct.unpack(">HHB", body[1:6])
            out.update(baseline=marker == 0xC0, width=width, height=height,
                       sampling=[body[7 + 3 * k] for k in range(parts) if 7 + 3 * k < len(body)])
            return out
        if marker == 0xE1 and body[:6] == b"Exif\0\0":
            read_exif(body[6:], out)
        if marker == 0xE2 and body[:12] == b"ICC_PROFILE\0":
            out["profile"] = (out["profile"] or b"") + body[14:]
        i += 2 + length
    return None


def read_exif(t, out):
    try:
        e = "<" if t[:2] == b"II" else ">"
        table = struct.unpack(e + "I", t[4:8])[0]
        for k in range(struct.unpack(e + "H", t[table:table + 2])[0]):
            entry = t[table + 2 + 12 * k:table + 14 + 12 * k]
            tag = struct.unpack(e + "H", entry[:2])[0]
            if tag == 0x8825:
                out["location"] = True
            if tag == 0x0112:
                out["rotation"] = struct.unpack(e + "H", entry[8:10])[0]
    except struct.error:
        pass


def problems(data):
    """Everything in this file that section 2 of the interfaces does not allow."""
    info = read_jpeg(data)
    if info is None:
        return ["it is not a JPEG"]
    found = []
    if not info["baseline"]:
        found.append("it is progressive, not baseline")
    if info["sampling"] != [0x22, 0x11, 0x11]:
        found.append("its colours are not stored as 4:2:0")
    if info["rotation"] != 1:
        found.append("it still needs turning")
    if info["location"]:
        found.append("it says where it was taken")
    if info["profile"] is not None:
        flat = info["profile"].replace(b"\0", b"")
        if b"sRGB" not in flat:
            found.append("it is not sRGB")
    if max(info["width"], info["height"]) <= NORMAL_SIDE and len(data) > NORMAL_BYTES:
        found.append("it is over 4 MB at normal size")
    if not data.rstrip(b"\0").endswith(b"\xff\xd9"):
        found.append("its end is missing")
    return found


def thumbnail(path):
    """About 320 pixels. Uses Pillow or macOS's sips, else the photo itself."""
    try:
        from PIL import Image, ImageOps
        with Image.open(path) as im:
            im.draft("RGB", (640, 640))
            im = ImageOps.exif_transpose(im).convert("RGB")
            im.thumbnail((320, 320))
            out = io.BytesIO()
            im.save(out, "JPEG", quality=80)
            return out.getvalue()
    except ImportError:
        pass
    if shutil.which("sips"):
        with tempfile.TemporaryDirectory() as d:
            small = os.path.join(d, "t.jpg")
            done = subprocess.run(["sips", "-Z", "320", str(path), "--out", small], capture_output=True)
            if done.returncode == 0:
                return pathlib.Path(small).read_bytes()
    return pathlib.Path(path).read_bytes()


# --- The frame ------------------------------------------------------------------

class Frame:
    def __init__(self, card, card_bytes=32_000_000_000, lenient=False, code=None):
        self.card = pathlib.Path(card)
        self.card_bytes = card_bytes
        self.lenient = lenient
        self.lock = threading.RLock()
        # Deleting in the app deletes here, so never start on a folder with someone's own photos.
        if self.card.exists() and any(self.card.iterdir()) and not (self.card / ".frame").is_dir():
            raise SystemExit(f"{self.card} already has files in it and is not a fake card. "
                             "Use a new folder, start once, then copy photos into it.")
        (self.card / ".frame/tmp").mkdir(parents=True, exist_ok=True)
        # The real frame keeps these on its chip, never on the card. So does this one: beside
        # the card folder, not in it.
        self.memory = self.card.with_name(self.card.name + "-memory.json")
        saved = json.loads(self.memory.read_text()) if self.memory.exists() else {}
        self.id = saved.get("id") or secrets.token_hex(3)
        self.tokens = set(saved.get("tokens", []))
        self.settings = {**json.loads(json.dumps(START_SETTINGS)), **saved.get("settings", {})}
        self.code = code or self.new_code()
        self.wrong = 0
        self.card_state = "ok"
        self.button_until = 0
        self.address = "photoframe.local"
        self.thumbs = {}
        self.log = []
        self.trouble = {"offline": False, "bytesPerSecond": 0, "dropNext": 0, "loseAnswer": 0, "freeBytes": None}
        for leftover in (self.card / ".frame/tmp").iterdir():
            leftover.unlink()
        self.scan()
        self.save_memory()

    @staticmethod
    def new_code():
        return f"{secrets.randbelow(1_000_000):06d}"

    def link(self):
        """What the code on the frame's screen holds."""
        return f"http://{self.address}/#c={self.code}"

    @staticmethod
    def hash_token(token):
        return hashlib.sha256(token.encode()).hexdigest()

    def save_memory(self):
        self.memory.write_text(json.dumps({"id": self.id, "tokens": sorted(self.tokens), "settings": self.settings}, indent=1))

    def note(self, text):
        self.log = (self.log + [f"{datetime.now():%H:%M:%S}  {text}"])[-200:]
        print(self.log[-1], flush=True)

    # --- the card ---

    def scan(self):
        try:
            notes = json.loads((self.card / ".frame/library.json").read_text())
        except (OSError, ValueError):
            notes = {}
        self.photos, self.skipped = {}, {}
        for path in sorted(self.card.rglob("*")):
            rel = path.relative_to(self.card)
            if any(p.startswith(".") for p in rel.parts) or not path.is_file():
                continue
            self.look_at(path, rel.as_posix(), notes.get(rel.as_posix(), {}))

    def look_at(self, path, rel, meta):
        data = path.read_bytes()
        info = read_jpeg(data)
        if info is None or not info["width"]:
            kind = "png" if data[:4] == b"\x89PNG" else "heic" if data[4:8] == b"ftyp" else \
                "damaged" if rel.lower().endswith((".jpg", ".jpeg")) else "other_type"
            self.skipped[rel] = kind
            return None
        w, h = info["width"], info["height"]
        received = re.fullmatch(r"photos/\d{4}-\d\d/(\d{8})-(\d{6})-[0-9a-f]{8}\.jpg", rel)
        pid = hashlib.sha256(rel.encode()).hexdigest()[:16]
        photo = {"id": pid, "name": path.name, "album": pathlib.PurePosixPath(rel).parent.as_posix(),
                 "width": h if info["rotation"] >= 5 else w, "height": w if info["rotation"] >= 5 else h,
                 "bytes": len(data), "caption": meta.get("caption", ""), "sender": meta.get("sender", "")}
        if received:
            photo["receivedAt"] = datetime.strptime("".join(received.groups()), "%Y%m%d%H%M%S").strftime("%Y-%m-%dT%H:%M:%SZ")
        if meta.get("takenAt"):
            photo["takenAt"] = meta["takenAt"]
        self.photos[pid] = {**photo, "_path": path, "_rel": rel}
        return pid

    def ordered(self):
        mine = [p for p in self.photos.values() if "receivedAt" in p]
        rest = [p for p in self.photos.values() if "receivedAt" not in p]
        return sorted(mine, key=lambda p: p["_rel"], reverse=True) + sorted(rest, key=lambda p: p["_rel"])

    def free(self):
        if self.trouble["freeBytes"] is not None:
            return self.trouble["freeBytes"]
        return max(0, self.card_bytes - sum(p["bytes"] for p in self.photos.values()))

    def need_card(self):
        if self.card_state != "ok":
            raise ApiError(503, "card_missing", f"the card is {self.card_state}")

    def save_notes(self):
        notes = {p["_rel"]: {k: p[k] for k in ("takenAt", "caption", "sender") if p.get(k)} for p in self.photos.values()}
        tmp = self.card / ".frame/tmp/library.json"
        tmp.write_text(json.dumps(notes, indent=1))
        tmp.replace(self.card / ".frame/library.json")

    def add(self, tmp, data, meta):
        with self.lock:
            self.need_card()
            wrong = problems(data)
            if wrong:
                self.note("PROBLEM with a photo: " + ", ".join(wrong))
                if not self.lenient or read_jpeg(data) is None:
                    raise ApiError(422, "not_showable", "; ".join(wrong))
            digest = hashlib.sha256(data).hexdigest()
            for p in self.photos.values():
                if digest[:8] in p["name"] and p["_path"].read_bytes() == data:
                    self.note(f"Got {p['name']} again, kept once")
                    return 200, {"id": p["id"], "duplicate": True}
            t = datetime.now(timezone.utc)
            rel = f"photos/{t:%Y-%m}/{t:%Y%m%d-%H%M%S}-{digest[:8]}.jpg"
            path = self.card / rel
            path.parent.mkdir(parents=True, exist_ok=True)
            tmp.replace(path)
            pid = self.look_at(path, rel, meta)
            self.save_notes()
            p = self.photos[pid]
            self.note(f"Saved {p['width']}x{p['height']}, {p['bytes'] / 1e6:.2f} MB, from {p['sender'] or 'someone'}")
            return 201, {"id": pid, "duplicate": False}

    def delete(self, pid):
        with self.lock:
            self.need_card()
            p = self.photos.pop(pid, None)
            if p is None:
                raise ApiError(404, "not_found", "no such photo")
            p["_path"].unlink(missing_ok=True)
            self.thumbs.pop(pid, None)
            self.save_notes()
            self.note(f"Deleted {p['name']}")

    # --- everything else ---

    def pair(self, body):
        with self.lock:
            if not isinstance(body, dict) or str(body.get("code", "")) != self.code:
                self.wrong += 1
                if self.wrong >= 5:
                    self.code, self.wrong = self.new_code(), 0
                    self.note(f"5 wrong tries. The new code is {self.code}")
                    raise ApiError(403, "code_changed", "the code on the frame has changed")
                raise ApiError(403, "wrong_code", "that is not the code on the frame")
            self.wrong = 0
            token = secrets.token_urlsafe(32)
            self.tokens.add(self.hash_token(token))
            self.save_memory()
            self.note(f"Joined: {body.get('device') or 'a phone'}")
            return {"token": token, "frame": {"id": self.id, "name": self.settings["name"]}}

    def status(self):
        with self.lock:
            if self.card_state == "waiting_for_button" and time.time() > self.button_until:
                self.card_state = "ok"
            ok = self.card_state == "ok"
            counts = {}
            for why in self.skipped.values():
                counts[why] = counts.get(why, 0) + 1
            return {
                "id": self.id, "name": self.settings["name"], "version": "0.1.0-fake",
                "card": {"state": self.card_state, "totalBytes": self.card_bytes if ok else 0,
                         "freeBytes": self.free() if ok else 0, "photos": len(self.photos) if ok else 0},
                "wifi": {"ssid": "Fake Wi-Fi", "rssi": -52}, "mailbox": {"state": "off"},
                "skipped": [{"why": w, "count": n} for w, n in sorted(counts.items())] if ok else [],
                "display": {"width": 1280, "height": 800, "hangs": self.settings["hangs"]},
            }

    def change_settings(self, change):
        clock = lambda v: isinstance(v, str) and re.fullmatch(r"([01]\d|2[0-3]):[0-5]\d", v)
        whole = lambda a, b: lambda v: type(v) is int and a <= v <= b
        text = lambda n: lambda v: isinstance(v, str) and 0 < len(v.encode()) <= n
        rules = {
            "name": text(64), "hangs": lambda v: v in ("landscape", "portrait"), "brightness": whole(1, 100), 
            "timeZone": lambda v: isinstance(v, str) and v in TIME_ZONES,
            "slideshow": {"seconds": whole(5, 86400), "order": lambda v: v in ("shuffled", "in_order")},
            "schedule": {"enabled": lambda v: type(v) is bool, "on": clock, "off": clock},
        }

        def merge(old, new, rules, where=""):
            if not isinstance(new, dict):
                raise ApiError(400, "bad_request", f"{where or 'settings'} must be an object")
            out = dict(old)
            for key, value in new.items():
                rule = rules.get(key)
                if rule is None:
                    continue
                if isinstance(rule, dict):
                    out[key] = merge(old[key], value, rule, key + ".")
                elif rule(value):
                    out[key] = value
                else:
                    raise ApiError(400, "bad_request", f"{where}{key} cannot be {value!r}")
            return out

        with self.lock:
            self.settings = merge(self.settings, change, rules)
            self.save_memory()
            self.note("Settings changed: " + json.dumps(change))
            return self.settings

    def reset_invite(self):
        with self.lock:
            token = secrets.token_urlsafe(32)
            self.tokens = {self.hash_token(token)}
            self.save_memory()
            self.note("Invite reset. All other phones have to join again")
            return {"token": token}

    def ask_format(self, body):
        with self.lock:
            if not isinstance(body, dict) or body.get("confirm") != "ERASE":
                raise ApiError(400, "bad_request", 'needs {"confirm":"ERASE"}')
            self.card_state, self.button_until = "waiting_for_button", time.time() + 30
            self.note("Asked to erase the card. Press the button within 30 seconds")

    def press_button(self):
        """Erases only what is inside the card folder, and only after both steps."""
        with self.lock:
            if self.card_state != "waiting_for_button" or time.time() > self.button_until:
                return False
            for item in self.card.iterdir():
                shutil.rmtree(item) if item.is_dir() and not item.is_symlink() else item.unlink()
            (self.card / ".frame/tmp").mkdir(parents=True)
            self.card_state = "ok"
            self.scan()
            self.note("Card erased")
            return True


# --- HTTP -----------------------------------------------------------------------

class Handler(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"
    server_version = "PhotoFrame/fake"
    sys_version = ""
    timeout = 60

    @property
    def frame(self):
        return self.server.frame

    def log_message(self, *args):
        pass

    def do_GET(self): self.run("GET")
    def do_POST(self): self.run("POST")
    def do_PUT(self): self.run("PUT")
    def do_DELETE(self): self.run("DELETE")

    def run(self, method):
        self.left = 0
        url = urlsplit(self.path)
        path, query = url.path, parse_qs(url.query)
        try:
            if self.frame.trouble["offline"] and not path.startswith("/fake"):
                return self.hang_up()
            size = self.headers.get("Content-Length", "0")
            if not size.isdigit():
                raise ApiError(400, "bad_request", "bad Content-Length")
            self.left = int(size)
            self.route(method, path, query)
        except ApiError as e:
            self.skip_body()
            self.send_json(e.status, e.body)
        except (BrokenPipeError, ConnectionResetError, socket.timeout):
            self.close_connection = True

    def route(self, method, path, query):
        f = self.frame
        if path == "/" and method == "GET":
            return self.send(200, "text/html; charset=utf-8", b"<!doctype html><title>Photo frame</title><h1>Photo frame</h1><p>Use the Photo Frame app to send photos here.")
        if path.startswith("/fake"):
            return self.fake(method, path, query)
        if not path.startswith("/api/v1/"):
            raise ApiError(404, "not_found", "no such address")
        call = path[len("/api/v1/"):]
        if (method, call) == ("POST", "pair"):
            return self.send_json(200, f.pair(self.read_json()))
        token = self.headers.get("Authorization", "")
        if not token.startswith("Bearer ") or f.hash_token(token[7:]) not in f.tokens:
            raise ApiError(401, "bad_token", "join the frame first")
        if (method, call) == ("GET", "status"):
            return self.send_json(200, f.status())
        if (method, call) == ("GET", "photos"):
            return self.list_photos(query)
        if (method, call) == ("POST", "photos"):
            return self.receive()
        if (method, call) == ("GET", "settings"):
            return self.send_json(200, f.settings)
        if (method, call) == ("PUT", "settings"):
            return self.send_json(200, f.change_settings(self.read_json()))
        if (method, call) == ("POST", "invite/reset"):
            return self.send_json(200, f.reset_invite())
        if (method, call) == ("POST", "card/format"):
            f.ask_format(self.read_json())
            return self.send_json(202, {"state": "waiting_for_button"})
        if call.startswith("photos/"):
            pid = unquote(call[7:])
            if method == "DELETE":
                f.delete(pid)
                return self.send(204, None, b"")
            if method == "GET":
                return self.send_photo(pid, query.get("size") == ["thumb"])
        raise ApiError(404, "not_found", "no such call")

    # --- photos ---

    def list_photos(self, query):
        f = self.frame
        f.need_card()
        try:
            limit = int(query.get("limit", ["100"])[0])
        except ValueError:
            limit = 0
        if not 1 <= limit <= 100:
            raise ApiError(400, "bad_request", "limit must be 1 to 100")
        with f.lock:
            photos = f.ordered()
        after = query.get("after", [None])[0]
        if after is not None:
            at = next((i for i, p in enumerate(photos) if p["id"] == after), None)
            if at is None:
                raise ApiError(404, "not_found", "the photo in 'after' is gone, start again")
            photos = photos[at + 1:]
        page = photos[:limit]
        self.send_json(200, {"photos": [{k: v for k, v in p.items() if k[0] != "_"} for p in page],
                             "next": page[-1]["id"] if len(photos) > limit else None})

    def send_photo(self, pid, small):
        f = self.frame
        f.need_card()
        p = f.photos.get(pid)
        if p is None:
            raise ApiError(404, "not_found", "no such photo")
        if not small:
            return self.send(200, "image/jpeg", p["_path"].read_bytes())
        if pid not in f.thumbs:
            f.thumbs[pid] = thumbnail(p["_path"])
        self.send(200, "image/jpeg", f.thumbs[pid])

    def receive(self):
        f = self.frame
        f.need_card()
        size = self.left
        if size == 0:
            raise ApiError(400, "bad_request", "no photo, or no Content-Length")
        if size > MAX_BYTES:
            raise ApiError(413, "too_large", "over 30 MB")
        if size > f.free():
            raise ApiError(507, "card_full", "not enough space on the card")
        meta = self.read_meta()
        with f.lock:
            drop, lose = f.trouble["dropNext"] > 0, f.trouble["loseAnswer"] > 0
            f.trouble["dropNext"] -= drop
            if not drop:
                f.trouble["loseAnswer"] -= lose
        handle, name = tempfile.mkstemp(dir=f.card / ".frame/tmp", suffix=".jpg")
        tmp = pathlib.Path(name)
        try:
            with os.fdopen(handle, "wb") as out:
                while self.left:
                    part = self.read_some(16384)
                    if not part:
                        f.note("The connection was lost in the middle of a photo")
                        self.close_connection = True
                        return
                    out.write(part)
                    if drop and self.left < size / 2:
                        f.note("Dropped the connection on purpose")
                        return self.hang_up()
                    rate = f.trouble["bytesPerSecond"]
                    if rate:
                        time.sleep(len(part) / rate)
            status, answer = f.add(tmp, tmp.read_bytes(), meta)
        finally:
            tmp.unlink(missing_ok=True)
        if lose and not drop:
            f.note("Saved it, but lost the answer on purpose")
            return self.hang_up()
        self.send_json(status, answer)

    def read_meta(self):
        text = self.headers.get("X-Photo-Meta", "")
        if not text:
            return {}
        try:
            if len(text) > 2048 or not re.fullmatch(r"[A-Za-z0-9_-]+", text):
                raise ValueError("not base64url without '=', or over 2048 characters")
            meta = json.loads(base64.urlsafe_b64decode(text + "=" * (-len(text) % 4)))
            if not isinstance(meta, dict) or any(not isinstance(meta.get(k, ""), str) for k in ("takenAt", "caption", "sender")):
                raise ValueError("not an object with texts")
            if meta.get("takenAt"):
                datetime.strptime(meta["takenAt"], "%Y-%m-%dT%H:%M:%SZ")
            return meta
        except (ValueError, binascii.Error) as e:
            raise ApiError(400, "bad_request", f"X-Photo-Meta: {e}")

    # --- only in the fake one ---

    def fake(self, method, path, query):
        f = self.frame
        if not self.client_address[0].startswith("127."):
            raise ApiError(404, "not_found", "only on the computer itself")
        if method == "POST" and self.headers.get("Origin", "").split("//")[-1] not in ("", self.headers.get("Host", "")):
            raise ApiError(403, "bad_request", "only from this page")
        if (method, path) == ("GET", "/fake"):
            return self.send(200, "text/html; charset=utf-8", fake_page(f).encode())
        if (method, path) == ("GET", "/fake/state"):
            with f.lock:
                return self.send_json(200, {"code": f.code, "link": f.link(), "hangs": f.settings["hangs"], "trouble": f.trouble, "cardState": f.card_state, "log": f.log,
                                            "photos": [p["id"] for p in f.ordered()]})
        if (method, path) == ("GET", "/fake/photo"):
            return self.send_photo(query.get("id", [""])[0], False)
        if (method, path) == ("POST", "/fake/button"):
            return self.send_json(200, {"erased": f.press_button()})
        if (method, path) == ("POST", "/fake/set"):
            change = self.read_json()
            with f.lock:
                if not isinstance(change, dict):
                    raise ApiError(400, "bad_request", "needs an object")
                if "cardState" in change:
                    f.card_state = str(change.pop("cardState"))
                if change.pop("forgetPhones", False):
                    f.tokens.clear()
                    f.save_memory()
                unknown = set(change) - set(f.trouble)
                if unknown:
                    raise ApiError(400, "bad_request", f"unknown: {sorted(unknown)}")
                f.trouble.update(change)
                f.note("Trouble: " + json.dumps(f.trouble) + f", card {f.card_state}")
                return self.send_json(200, {"trouble": f.trouble, "cardState": f.card_state})
        raise ApiError(404, "not_found", "no such page")

    # --- small helpers ---

    def read_some(self, n):
        part = self.rfile.read(min(n, self.left))
        self.left -= len(part)
        return part

    def read_json(self):
        if self.left > 65536:
            raise ApiError(413, "too_large", "too much JSON")
        try:
            return json.loads(self.read_some(self.left) or b"{}")
        except ValueError:
            raise ApiError(400, "bad_request", "that is not JSON")

    def skip_body(self):
        """Reads what is left, so the phone gets the answer and not a broken connection."""
        if self.left > 2 * MAX_BYTES:
            self.close_connection = True
            return
        while self.left and self.read_some(65536):
            pass

    def hang_up(self):
        self.close_connection = True
        try:
            # Closing with zero wait sends a reset, like a frame that lost power.
            self.connection.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, struct.pack("ii", 1, 0))
            self.connection.shutdown(socket.SHUT_RDWR)
        except OSError:
            pass

    def send_json(self, status, body):
        self.send(status, "application/json; charset=utf-8", json.dumps(body, ensure_ascii=False).encode())

    def send(self, status, kind, body):
        self.send_response(status)
        if kind:
            self.send_header("Content-Type", kind)
        if status != 204:
            self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body)


def fake_page(f):
    tall = f.settings["hangs"] == "portrait"
    w, h = (500, 800) if tall else (800, 500)
    photos = f.ordered()
    # "contain" on black is the placing rule of section 3.
    pictures = "".join(f'<figure><div class=screen><img src="/fake/photo?id={p["id"]}" alt=""></div>'
                       f'<figcaption>{html.escape(p["name"])}, {p["width"]}x{p["height"]}</figcaption></figure>' for p in photos[:20])

    def button(label, change):
        return f"<button onclick='go(\"/fake/set\",{html.escape(json.dumps(change))})'>{label}</button>"

    return f"""<!doctype html><meta name=viewport content="width=device-width"><title>Fake frame</title>
<style>body{{font:16px system-ui;margin:24px;max-width:900px;background:#e9e4db;color:#222}}
.screen{{width:{w}px;height:{h}px;background:#000;max-width:100%}}img{{width:100%;height:100%;object-fit:contain;display:block}}
figure{{margin:0 0 24px}}button{{font:inherit;padding:8px 12px;margin:0 6px 8px 0}}b.code{{font-size:40px;letter-spacing:.15em}}pre{{white-space:pre-wrap}}</style>
<h1>{html.escape(f.settings["name"])}</h1><p>Code to join: <b class=code>{f.code}</b></p><p>{qr.svg(f.link())}<br>{html.escape(f.link())}</p>
<p>Turned to <b>{f.settings["hangs"]}</b>. Card: {f.card_state}, {len(f.photos)} photos. Now: {html.escape(json.dumps(f.trouble))}</p>
<h2>Cause trouble</h2><p>
{button("Frame off", {"offline": True})}{button("Frame on", {"offline": False})}{button("Slow Wi-Fi", {"bytesPerSecond": 300000})}{button("Normal Wi-Fi", {"bytesPerSecond": 0})}
{button("Drop the next photo", {"dropNext": 1})}{button("Lose the next answer", {"loseAnswer": 1})}{button("Card full", {"freeBytes": 1000})}{button("Card not full", {"freeBytes": None})}
{button("Pull the card", {"cardState": "missing"})}{button("Put it back", {"cardState": "ok"})}{button("Forget all phones", {"forgetPhones": True})}
<button onclick='go("/fake/button",{{}})'>Press the button on the frame</button></p>
<h2>On the screen, newest first</h2>{pictures or "<p>No photos yet."}
<h2>Log</h2><pre>{html.escape(chr(10).join(reversed(f.log)))}</pre>
<script>async function go(u,b){{await fetch(u,{{method:"POST",headers:{{"Content-Type":"application/json"}},body:JSON.stringify(b)}});location.reload()}}
// Follows the frame by itself, so that a change made in the app shows at once.
let seen;setInterval(async()=>{{try{{const s=await(await fetch("/fake/state")).text();if(seen&&s!==seen)location.reload();seen=s}}catch{{}}}},1000)</script>"""


# --- Start ----------------------------------------------------------------------

class Server(ThreadingHTTPServer):
    daemon_threads = True

    def __init__(self, address, frame):
        super().__init__(address, Handler)
        self.frame = frame

    def handle_error(self, request, client_address):
        if not isinstance(sys.exc_info()[1], (ConnectionError, socket.timeout)):
            super().handle_error(request, client_address)


def lan_address():
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
        try:
            s.connect(("192.0.2.1", 9))  # sends nothing, only picks the network card
            return s.getsockname()[0]
        except OSError:
            return None


def announce(frame, port, address, only_here):
    """Says "photoframe.local is here" with the tool that comes with macOS."""
    if not shutil.which("dns-sd"):
        print("Not announced: this needs dns-sd, which comes with macOS. Type the address in the app.")
        return None
    command = ["dns-sd"] + (["-lo"] if only_here else [])
    command += ["-P", frame.settings["name"], "_photoframe._tcp", "local", str(port), "photoframe.local", address,
                f"id={frame.id}", f"name={frame.settings['name']}", "api=1"]
    return subprocess.Popen(command, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def main():
    here = pathlib.Path(__file__).resolve().parent
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--port", type=int, default=8080, help="0 picks a free one")
    a.add_argument("--lan", action="store_true", help="let real phones on this Wi-Fi reach it")
    a.add_argument("--card", default=here / "card", help="folder that plays the SD card")
    a.add_argument("--card-size", type=float, default=32, help="size of that card in GB")
    a.add_argument("--code", help="use these 6 digits for joining")
    a.add_argument("--lenient", action="store_true", help="accept pictures that break section 2, and only complain")
    a.add_argument("--no-announce", action="store_true", help="do not use mDNS")
    o = a.parse_args()
    if o.code and not re.fullmatch(r"\d{6}", o.code):
        a.error("--code needs 6 digits")
    frame = Frame(o.card, int(o.card_size * 1e9), o.lenient, o.code)
    server = Server(("0.0.0.0" if o.lan else "127.0.0.1", o.port), frame)
    port = server.server_address[1]
    address = (lan_address() if o.lan else None) or "127.0.0.1"
    helper = None if o.no_announce else announce(frame, port, address, not o.lan)
    # The name only works if it was announced.
    frame.address = ("photoframe.local" if helper else address) + (f":{port}" if port != 80 else "")
    print(f"Fake frame ready at http://{address}:{port}", flush=True)
    print(f"Code to join: {frame.code}. See the screen at http://127.0.0.1:{port}/fake", flush=True)
    if not o.lan:
        print(f"Android emulator: type 10.0.2.2:{port}. For real phones start it with --lan", flush=True)
    signal.signal(signal.SIGTERM, lambda *_: sys.exit(0))
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        if helper:
            helper.terminate()


if __name__ == "__main__":
    main()
