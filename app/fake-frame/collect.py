"""The fake frame's side of the mailbox: setting it up, the invite, and collecting photos.

Follows sections 4 and 5 of docs/interfaces.md and the end of docs/home-api.md.
"""
import base64
import hashlib
import http.client
import json
import re
import secrets
import threading
import time
from datetime import datetime, timezone
from urllib.parse import urlsplit

import seal
from web import ApiError

TRIAL_HOSTS = ("127.0.0.1", "10.0.2.2", "localhost")    # the fake mailbox has no https
TIMEOUT = 8


class Refused(Exception):
    """The mailbox answered, but not what we hoped for."""
    def __init__(self, status):
        super().__init__(f"the mailbox answered {status}")
        self.status = status


def new_secret(size=24):
    return secrets.token_urlsafe(size)


def call(box, method, path, token, body=None):
    """One call to the mailbox. Gives the bytes of a good answer, else OSError or Refused."""
    url = urlsplit(box["url"])
    kind = http.client.HTTPSConnection if url.scheme == "https" else http.client.HTTPConnection
    # An Android emulator calls this computer 10.0.2.2. The computer itself does not.
    c = kind("127.0.0.1" if url.hostname == "10.0.2.2" else url.hostname, url.port, timeout=TIMEOUT)
    try:
        headers = {"Authorization": "Bearer " + token, "User-Agent": "SD-Photo-Frame/0.1.0 (fake frame)"}
        if body is not None:
            body, headers["Content-Type"] = json.dumps(body).encode(), "application/json"
        c.request(method, f"/v1/box/{box['box']}{path}", body, headers)
        answer = c.getresponse()
        data = answer.read()
        if answer.status // 100 != 2:
            raise Refused(answer.status)
        return data
    except http.client.HTTPException as e:
        raise OSError(str(e)) from None
    finally:
        c.close()


class Collector:
    """`keep(photo, fields)` puts a photo on the card. It raises ApiError if that does not work."""

    def __init__(self, saved, keep, save, note):
        self.box = saved            # url, password, box, sender, frame, key. None when there is none
        self.keep, self.save, self.note = keep, save, note
        self.state = "ok" if saved else "off"
        self.last_check = None
        self.working = threading.RLock()    # one job with the mailbox at a time
        self.told = None

    def check_address(self, body):
        url = body.get("url") if isinstance(body, dict) else None
        password = body.get("password") if isinstance(body, dict) else None
        if not isinstance(url, str) or not re.fullmatch(r"https?://[A-Za-z0-9.-]+(:\d{1,5})?", url):
            raise ApiError(400, "bad_request", "url needs to look like https://mailbox.example.com, without a path")
        if url.startswith("http:") and urlsplit(url).hostname not in TRIAL_HOSTS:
            raise ApiError(400, "bad_request", "url needs https")
        # Like the real frame: one that is only too short goes to the mailbox, which refuses it.
        if not isinstance(password, str) or not re.fullmatch(r"[ -~]{1,200}", password) or password != password.strip():
            raise ApiError(400, "bad_request", "password needs plain characters, at most 200, no space at either end")
        return url, password

    def register(self, box):
        hashes = {k: hashlib.sha256(box[k].encode()).hexdigest() for k in ("sender", "frame")}
        try:
            call(box, "PUT", "/tokens", box["password"], hashes)
        except Refused as e:
            if e.status in (401, 403):
                raise ApiError(403, "mailbox_password", "the mailbox refused the password") from None
            raise ApiError(502, "mailbox_unreachable", str(e)) from None
        except OSError as e:
            raise ApiError(502, "mailbox_unreachable", str(e)) from None

    def set_up(self, body):
        url, password = self.check_address(body)
        with self.working:
            old = self.box
            same = old is not None and old["url"] == url
            new = {**old, "password": password} if same else {
                "url": url, "password": password, "box": new_secret(), "sender": new_secret(),
                "frame": new_secret(), "key": new_secret(32)}
            self.register(new)
            if old and not same:
                self.check()
                self.remove(old)
            self.box, self.state, self.last_check = new, "ok", None
            self.save()
            self.note("Mailbox set up again, old invites stay good" if same else "Mailbox set up")
        # The first look comes after the answer, so the answer has no lastCheck yet.
        threading.Thread(target=self.check, daemon=True).start()

    def remove(self, box):
        try:
            call(box, "DELETE", "", box["password"])
        except (OSError, Refused) as e:
            self.note(f"The old box could not be removed: {e}")

    def turn_off(self):
        with self.working:
            if self.box:
                self.remove(self.box)
                self.note("Mailbox turned off")
            self.box, self.state, self.last_check = None, "off", None
            self.save()

    def new_invite(self):
        """New key and tokens. Changes nothing if the mailbox does not take them."""
        with self.working:
            if not self.box:
                return
            self.check()
            new = {**self.box, "sender": new_secret(), "frame": new_secret(), "key": new_secret(32)}
            self.register(new)
            self.box, self.state = new, "ok"
            self.save()

    def describe(self, hangs):
        box = self.box
        if not box:
            return {"state": "off"}
        size = "800x1280" if hangs == "portrait" else "1280x800"
        out = {"state": self.state, "url": box["url"],
               "invite": f"{box['url']}/#b={box['box']}&t={box['sender']}&k={box['key']}&d={size}"}
        if self.last_check:
            out["lastCheck"] = self.last_check
        return out

    # --- collecting ---

    def check(self):
        """Collects everything that waits. Gives the number of new photos."""
        with self.working:
            if not self.box:
                return 0
            try:
                count = self.collect(self.box)
                self.state = "ok"
                self.last_check = datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")
                self.told = None
                return count
            except Refused as e:
                self.state = "wrong_password" if e.status == 401 else "unreachable"
                self.tell(str(e))
            except OSError as e:
                self.state = "unreachable"
                self.tell(f"The mailbox did not answer: {e}")
            except ApiError as e:       # the card is full or missing. The photos stay where they are
                self.tell(f"Photos stay in the mailbox: {e}")
            return 0

    def tell(self, text):
        if text != self.told:           # once, not at every check
            self.note(text)
        self.told = text

    def collect(self, box):
        key = base64.urlsafe_b64decode(box["key"] + "=")
        count = 0
        while True:
            items = json.loads(call(box, "GET", "/items", box["frame"]))["items"]
            for item in items:
                path = "/items/" + item["id"]
                try:
                    data = call(box, "GET", path, box["frame"])
                except Refused as e:
                    if e.status == 404:
                        continue
                    raise
                try:
                    fields, photo = seal.open_item(key, data)
                    self.keep(photo, fields)
                    count += 1
                except seal.CannotOpen as e:
                    self.note(f"PROBLEM with an item from the mailbox: {e}. Removed it, nobody can use it")
                except ApiError as e:
                    if e.body["error"]["code"] != "not_showable":
                        raise
                # Only now. Until here a power cut leaves the photo in the mailbox (IN5).
                call(box, "DELETE", path, box["frame"])
            if len(items) < 100:
                return count

    def watch(self, seconds, switched_off=lambda: False):
        """Looks again and again. After errors more slowly, like the real frame."""
        wait = seconds
        while True:
            time.sleep(wait)
            if self.box and not switched_off():
                self.check()
            wait = min(wait * 2, seconds * 15) if self.state == "unreachable" else seconds
