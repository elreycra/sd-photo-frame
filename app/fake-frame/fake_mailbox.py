#!/usr/bin/env python3
"""A stand-in for the owner's mailbox, so that sending from away can be tried on one computer.

It follows section 4 of docs/interfaces.md. Like the fake frame it is stricter than the real
one: it refuses items that are not sealed, so a mistake in an app shows up here. It keeps
everything in memory and forgets it when it stops. Only Python 3.9 or later is needed.

Usually the fake frame starts it:   python3 fake_frame.py --mailbox
On its own:                         python3 fake_mailbox.py --password "at least 16 characters"
"""
import argparse
import hashlib
import hmac
import html
import json
import re
import secrets
import signal
import sys
import threading
from datetime import datetime, timedelta, timezone

import web
from web import ApiError

ITEM_BYTES = 5_000_000
BOX_BYTES = 1_000_000_000
BOX_ITEMS = 1_000
DAYS = 30


def good_password(text):
    """16 to 200 plain characters without a space at either end."""
    return isinstance(text, str) and re.fullmatch(r"[ -~]{16,200}", text) is not None and text == text.strip()


class Mailbox:
    def __init__(self, password):
        if not good_password(password):
            raise SystemExit("The password needs 16 to 200 letters, digits or normal signs, and no space at either end.")
        self.password = password
        self.lock = threading.RLock()
        self.boxes = {}         # name: {"sender": hash, "frame": hash, "items": {id: (bytes, when)}}
        self.seen = {}          # IV: hash of the item, to notice one that is used twice
        self.log = []
        self.trouble = {"offline": False, "bytesPerSecond": 0, "dropNext": 0, "loseAnswer": 0,
                        "full": False, "busy": 0, "wifiLogin": False, "days": 0}

    def note(self, text):
        self.log = (self.log + [f"{datetime.now():%H:%M:%S}  {text}"])[-200:]
        print("Mailbox: " + text, flush=True)

    def now(self):
        return datetime.now(timezone.utc) + timedelta(days=self.trouble["days"])

    def owner(self, token):
        if not hmac.compare_digest(token.encode(), self.password.encode()):
            raise ApiError(401, "bad_token", "that is not the password of this mailbox")

    def box(self, name, role, token):
        with self.lock:
            box = self.boxes.get(name)
            # Like the real one: a box that does not exist answers like a wrong token.
            if box is None or not hmac.compare_digest(hashlib.sha256(token.encode()).hexdigest(), box[role]):
                raise ApiError(401, "bad_token", f"not the {role} of this box")
            for key in [k for k, (_, when) in box["items"].items() if self.now() - when > timedelta(days=DAYS)]:
                del box["items"][key]
                self.note("Deleted an item that nobody collected for 30 days")
            return box

    def set_tokens(self, name, body):
        hashes = {k: body.get(k) for k in ("sender", "frame")} if isinstance(body, dict) else {}
        if not all(isinstance(v, str) and re.fullmatch(r"[0-9a-f]{64}", v) for v in hashes.values()) or len(set(hashes.values())) < 2:
            raise ApiError(400, "bad_request", "needs the hashes of both tokens, 64 hex digits each and not the same")
        with self.lock:
            new = name not in self.boxes
            self.boxes[name] = {**hashes, "items": {} if new else self.boxes[name]["items"]}
            self.note("Made a box" if new else "Took new tokens for a box. Old invites do not work any more, if they changed")

    def room(self, box, size):
        if size > ITEM_BYTES:
            raise ApiError(413, "too_large", "over 5 MB")
        full = len(box["items"]) >= BOX_ITEMS or sum(len(d) for d, _ in box["items"].values()) + size > BOX_BYTES
        if full or self.trouble["full"]:
            raise ApiError(507, "box_full", "the box is full until the frame collects")

    def add(self, box, data):
        with self.lock:
            self.room(box, len(data))
            wrong = None
            if len(data) < 29 or data[0] != 1:
                wrong = "it is not sealed as section 5 says"
            elif self.seen.setdefault(data[1:13], hashlib.sha256(data).digest()) != hashlib.sha256(data).digest():
                wrong = "its IV was used before for another item, which breaks the encryption"
            if wrong:
                self.note("PROBLEM with an item: " + wrong)
                raise ApiError(400, "bad_request", wrong)
            item = secrets.token_urlsafe(16)
            box["items"][item] = (data, self.now())
            self.note(f"Took an item of {len(data) / 1e6:.2f} MB. {len(box['items'])} waiting")
            return {"id": item}


class Handler(web.Handler):
    server_version = "PhotoMailbox/fake"

    @property
    def trouble(self):
        return self.server.mailbox.trouble

    def route(self, method, path, query):
        m = self.server.mailbox
        if path.startswith("/fake"):
            return self.fake(method, path)
        if m.trouble["wifiLogin"]:
            self.skip_body()
            return self.send_page("<!doctype html><title>Hotel Wi-Fi</title><h1>Welcome! Please sign in to use the Wi-Fi.</h1>")
        # What comes after the # must never be sent. So a key in an address is a mistake in an app.
        if re.search(r"[?&#]k=", self.path):
            m.note("PROBLEM: a key or token was sent in the address")
            raise ApiError(400, "bad_request", "a key or token must never be in the address")
        if (method, path) == ("GET", "/"):
            return self.send_page(PAGE)
        found = re.fullmatch(r"/v1/box/([A-Za-z0-9_-]{22,100})(?:/(tokens|items)(?:/([A-Za-z0-9_-]{1,64}))?)?", path)
        if not found:
            raise ApiError(404, "not_found", "no such address")
        name, part, item = found.groups()
        call = (method, part, item is not None)
        if call == ("PUT", "tokens", False):
            m.owner(self.bearer())
            m.set_tokens(name, self.read_json())
            return self.send(204, None, b"")
        if call == ("DELETE", None, False):
            m.owner(self.bearer())
            with m.lock:
                if m.boxes.pop(name, None):
                    m.note("Removed a box with everything in it")
            return self.send(204, None, b"")
        if call == ("POST", "items", False):
            if not self.headers.get("User-Agent", "").startswith("SD-Photo-Frame/"):
                m.note("PROBLEM: no User-Agent of our own. Cloudflare turns away some of the usual ones")
                raise ApiError(400, "bad_request", "User-Agent has to start with SD-Photo-Frame/")
            if m.trouble["busy"] > 0:
                m.trouble["busy"] -= 1
                raise ApiError(503, "try_later", "busy on purpose")
            return self.receive(m.box(name, "sender", self.bearer()))
        if part == "items" and method in ("GET", "DELETE"):
            box = m.box(name, "frame", self.bearer())
            if call == ("GET", "items", False):
                with m.lock:
                    waiting = [{"id": k, "bytes": len(d), "addedAt": when.strftime("%Y-%m-%dT%H:%M:%SZ")}
                               for k, (d, when) in box["items"].items()]
                return self.send_json(200, {"items": waiting[:100]})
            if call == ("GET", "items", True):
                data = box["items"].get(item, (None,))[0]
                if data is None:
                    raise ApiError(404, "not_found", "no such item")
                return self.send(200, "application/octet-stream", data)
            if call == ("DELETE", "items", True):
                with m.lock:
                    box["items"].pop(item, None)
                return self.send(204, None, b"")
        raise ApiError(404, "not_found", "no such call")

    def receive(self, box):
        m = self.server.mailbox
        if self.left == 0:
            raise ApiError(400, "bad_request", "no item, or no Content-Length")
        with m.lock:
            m.room(box, self.left)
        data = bytearray()
        if not self.receive_body(data.extend, m.note):
            return
        answer = m.add(box, bytes(data))
        if m.trouble["loseAnswer"] > 0:
            m.trouble["loseAnswer"] -= 1
            m.note("Took it, but lost the answer on purpose")
            return self.hang_up()
        self.send_json(201, answer)

    # --- only in the fake one ---

    def fake(self, method, path):
        m = self.server.mailbox
        self.only_here(method)
        if (method, path) == ("GET", "/fake"):
            return self.send_page(fake_page(m))
        if (method, path) == ("GET", "/fake/state"):
            with m.lock:
                return self.send_json(200, {"trouble": m.trouble, "log": m.log, "boxes": len(m.boxes),
                                            "waiting": sum(len(b["items"]) for b in m.boxes.values())})
        if (method, path) == ("POST", "/fake/set"):
            change = self.read_json()
            with m.lock:
                if not isinstance(change, dict):
                    raise ApiError(400, "bad_request", "needs an object")
                if change.pop("forgetBoxes", False):
                    m.boxes.clear()
                if "password" in change:
                    if not good_password(change["password"]):
                        raise ApiError(400, "bad_request", "not a good password")
                    m.password = change.pop("password")
                unknown = set(change) - set(m.trouble)
                if unknown:
                    raise ApiError(400, "bad_request", f"unknown: {sorted(unknown)}")
                m.trouble.update(change)
                m.note("Trouble: " + json.dumps(m.trouble))
                return self.send_json(200, {"trouble": m.trouble})
        raise ApiError(404, "not_found", "no such page")


# The real mailbox has a nicer page. This one only does the same thing. The host goes in u, and
# because the fake one is not https, the http:// goes with it. Only debug builds accept that.
PAGE = """<!doctype html><meta name=viewport content="width=device-width"><title>Photo mailbox</title>
<style>body{font:20px system-ui;margin:40px auto;max-width:500px;padding:0 20px}a{display:inline-block;background:#1f5f5b;color:#fff;padding:16px 24px;border-radius:12px;text-decoration:none}</style>
<h1>Send photos to the frame</h1><p id=text>Open your invite from the message that you got. This page is empty without it.</p>
<script>if(location.hash.length>1){const a=document.createElement("a");a.textContent="Open in the app";
a.href="photoframe://join#u="+encodeURIComponent(location.protocol==="https:"?location.host:location.origin)+"&"+location.hash.slice(1);
const t=document.getElementById("text");t.textContent="Install the SD Photo Frame app first. Then press the button.";t.after(a)}</script>"""


def fake_page(m):
    def button(label, change):
        return f"<button onclick='go({html.escape(json.dumps(change))})'>{label}</button>"

    return f"""<!doctype html><meta name=viewport content="width=device-width"><title>Fake mailbox</title>
<style>body{{font:16px system-ui;margin:24px;max-width:900px;background:#e9e4db;color:#222}}button{{font:inherit;padding:8px 12px;margin:0 6px 8px 0}}pre{{white-space:pre-wrap}}</style>
<h1>Fake mailbox</h1><p>{sum(len(b["items"]) for b in m.boxes.values())} items waiting in {len(m.boxes)} boxes. Now: {html.escape(json.dumps(m.trouble))}</p>
<p>{button("No internet", {"offline": True})}{button("Internet is back", {"offline": False})}{button("Slow", {"bytesPerSecond": 300000})}{button("Not slow", {"bytesPerSecond": 0})}
{button("Drop the next item", {"dropNext": 1})}{button("Lose the next answer", {"loseAnswer": 1})}{button("Too busy once", {"busy": 1})}{button("Full", {"full": True})}{button("Not full", {"full": False})}
{button("Hotel Wi-Fi that wants a login", {"wifiLogin": True})}{button("Logged in", {"wifiLogin": False})}{button("31 days later", {"days": 31})}{button("Forget all boxes", {"forgetBoxes": True})}</p>
<h2>Log</h2><pre>{html.escape(chr(10).join(reversed(m.log)))}</pre>
<script>async function go(b){{await fetch("/fake/set",{{method:"POST",headers:{{"Content-Type":"application/json"}},body:JSON.stringify(b)}});location.reload()}}
let seen;setInterval(async()=>{{try{{const s=await(await fetch("/fake/state")).text();if(seen&&s!==seen)location.reload();seen=s}}catch{{}}}},1000)</script>"""


class Server(web.Server):
    def __init__(self, address, mailbox):
        super().__init__(address, Handler)
        self.mailbox = mailbox


def start(port, password):
    """Runs one beside the fake frame. Gives the server, which knows its port."""
    server = Server(("127.0.0.1", port), Mailbox(password))
    threading.Thread(target=server.serve_forever, kwargs={"poll_interval": 0.05}, daemon=True).start()
    return server


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--port", type=int, default=8090, help="0 picks a free one")
    a.add_argument("--password", help="at least 16 characters. Without it one is made up")
    o = a.parse_args()
    password = o.password or secrets.token_urlsafe(12)
    server = Server(("127.0.0.1", o.port), Mailbox(password))
    port = server.server_address[1]
    print(f"Fake mailbox ready at http://127.0.0.1:{port}", flush=True)
    print(f"Password: {password}\nCause trouble at http://127.0.0.1:{port}/fake", flush=True)
    signal.signal(signal.SIGTERM, lambda *_: sys.exit(0))
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass


if __name__ == "__main__":
    main()
