"""Tests of the whole frame on a computer, through its web server and its screen.

The app's own tests for the fake frame (app/fake-frame) run here against the
frame's real code, so both cannot drift apart. After that come tests of what
only the frame has: setting up by touch, the card, the mailbox, updates.

Run with: make -C firmware/test frame
"""
import base64
import concurrent.futures
import hashlib
import http.client
import importlib.util
import json
import os
import pathlib
import re
import signal
import struct
import subprocess
import sys
import tempfile
import time
import unittest
import urllib.parse

HERE = pathlib.Path(__file__).resolve().parent
TOP = HERE.parents[2]
SIM = os.environ.get("FRAME_SIM", str(HERE.parent / "build/frame_sim"))
sys.path[:0] = [str(TOP / "app/fake-frame"), str(HERE)]

import fake_frame  # noqa: E402
import qr  # noqa: E402
import test_fake_frame as app  # noqa: E402

GOOD, different, with_exif = app.GOOD, app.different, app.with_exif


def b64(data):
    return base64.urlsafe_b64encode(data).decode().rstrip("=")


class Sim:
    """One frame, as a program of its own."""

    def __init__(self, card, memory, code="123456", speed=1, wifi=True, state="ok"):
        self.card, self.memory = pathlib.Path(card), pathlib.Path(memory)
        self.card.mkdir(exist_ok=True)
        (self.card / ".this-is-a-test-card").touch()
        if wifi and not self.memory.exists():
            self.memory.write_text('wifi\t{"name":"%s","password":"correct horse"}\n' % b64(b"Home"))
        command = [SIM, "--card", str(card), "--memory", str(memory), "--speed", str(speed), "--state", state]
        self.errors = tempfile.TemporaryFile()
        self.process = subprocess.Popen(command + (["--code", code] if code else []), stdout=subprocess.PIPE, stderr=self.errors)
        line = self.process.stdout.readline().split()
        if len(line) != 2:
            raise RuntimeError("the frame did not start: " + self.said())
        self.port, self.remote = int(line[0]), int(line[1])

    def said(self):
        self.errors.seek(0)
        return self.errors.read().decode(errors="replace")

    def ask(self, path, **query):
        c = http.client.HTTPConnection("127.0.0.1", self.remote, timeout=30)
        try:
            c.request("GET", "/" + path + ("?" + urllib.parse.urlencode(query, quote_via=urllib.parse.quote) if query else ""))
            r = c.getresponse()
            data = r.read()
            return json.loads(data) if path == "state" else (r.status == 200)
        finally:
            c.close()

    def state(self):
        return self.ask("state")

    def wait(self, check, what, seconds=15):
        end = time.time() + seconds
        while time.time() < end:
            s = self.state()
            if check(s):
                return s
            time.sleep(0.02)
        raise AssertionError(f"waited for {what}, but: {s}")

    def wait_screen(self, *names, seconds=15):
        return self.wait(lambda s: s["screen"] in names, " or ".join(names), seconds)

    def tap(self, text):
        """Presses a button like a person: not in the first moment after a screen changed."""
        time.sleep(0.4)
        if not self.ask("tap", text=text):
            raise AssertionError(f"no button {text!r} on the screen: {self.state()}")

    def type(self, text):
        time.sleep(0.4)
        for c in text:
            key = "Space" if c == " " else c
            # The letters change after a capital, but only once the frame has drawn them.
            self.wait(lambda s: key in s["texts"], f"the key {c!r}", 3)
            if not self.ask("tap", text=key):
                raise AssertionError(f"no key {c!r}: {self.state()}")

    def kill(self):
        """Like pulling out the plug. Also fails the test if the frame found something wrong itself."""
        dead = self.process.poll()
        trouble = None if dead is not None else self.state()["trouble"]
        self.process.send_signal(signal.SIGKILL)
        self.process.wait()
        self.process.stdout.close()
        text = self.said()
        self.errors.close()
        if dead is not None or trouble or "TROUBLE" in text or "Sanitizer" in text or "runtime error" in text:
            raise AssertionError(f"the frame had trouble: {dead} {trouble}\n{text[-6000:]}")


class FrameForAppTests:
    """What the app's tests expect to find in self.frame."""

    def __init__(self, sim):
        self.sim, self.memory = sim, sim.memory
        self.trouble = self

    code = property(lambda self: self.sim.state()["code"])

    def __setitem__(self, key, value):
        assert key == "freeBytes"
        self.sim.ask("set", free=-1 if value is None else value)

    def scan(self):
        self.sim.ask("scan")


class AppTests(app.FakeFrameTest):
    """The app's tests for the fake frame, against the frame's real code."""

    def start(self):
        self.sim = Sim(self.card, pathlib.Path(self.dir.name) / "memory")
        self.frame = FrameForAppTests(self.sim)
        self.server = type("Server", (), {"server_address": ("127.0.0.1", self.sim.port)})
        if not hasattr(self, "token"):
            self.sim.wait_screen("add-phone")

    def stop(self):
        self.sim.kill()

    def call(self, method, path, body=None, token="mine", headers=None):
        if path == "/fake/state":
            return 200, self.sim.state()
        if path == "/fake/button":
            if self.call("GET", "/api/v1/status")[1]["card"]["state"] == "waiting_for_button":
                self.sim.wait_screen("erase")
            if self.sim.state()["screen"] != "erase":
                return 200, {"erased": False}
            self.sim.tap("Yes, erase it")
            self.sim.wait_screen("erased")
            return 200, {"erased": True}
        if path == "/fake/set":
            names = {"dropNext": "drop", "loseAnswer": "lose", "offline": "offline", "bytesPerSecond": "speed", "cardState": "card"}
            self.sim.ask("set", **{names[k]: int(v) if isinstance(v, bool) else v for k, v in body.items()})
            return 200, {}
        return super().call(method, path, body, token, headers)

    # --- where the frame has to be different from the fake one ---

    def test_five_wrong_tries_change_the_code(self):
        self.stop()
        self.sim = Sim(self.card, pathlib.Path(self.dir.name) / "memory", code=None)
        self.server = type("Server", (), {"server_address": ("127.0.0.1", self.sim.port)})
        self.sim.wait_screen("no-photos")
        pair = lambda code: super(AppTests, self).call("POST", "/api/v1/pair", {"code": code}, token=None)
        self.assertEqual(self.code(pair("000000")), (403, "wrong_code"), "no code on the screen, so no code works")
        self.sim.tap("Add a phone")
        old = self.sim.wait_screen("add-phone")["code"]
        self.assertRegex(old, r"^\d{6}$")
        wrong = "%06d" % ((int(old) + 1) % 1000000)
        begin = time.time()
        for _ in range(4):
            self.assertEqual(self.code(pair(wrong)), (403, "wrong_code"))
        self.assertGreater(time.time() - begin, 3.9, "guessing is slow")
        self.assertEqual(self.code(pair(wrong)), (403, "code_changed"))
        new = self.sim.wait(lambda s: s["code"] != old, "a new code")["code"]
        self.assertEqual(self.code(pair(old)), (403, "wrong_code"))
        self.assertEqual(pair(new)[0], 200)

    def test_phones_stay_joined_and_no_token_is_on_the_card(self):
        super().test_phones_stay_joined_and_no_token_is_on_the_card()

    def test_a_photo_is_saved_as_the_interface_says(self):
        wait = self.stop

        def stop():
            time.sleep(4.5)  # captions are written a few seconds after the last photo
            wait()
            self.sim.wait = None
        self.stop = stop
        try:
            super().test_a_photo_is_saved_as_the_interface_says()
        finally:
            self.stop = wait

    def test_pictures_that_break_section_2_are_refused(self):
        """The fake frame is strict, to find mistakes in the apps. The frame shows what it can."""
        for name, data in [("not a JPEG", b"\x89PNG and so on"), ("end is missing", GOOD[:-40])]:
            self.assertEqual(self.code(self.send(data)), (422, "not_showable"), name)
        self.assertEqual(self.call("GET", "/api/v1/photos")[1]["photos"], [])
        for data in (app.PROGRESSIVE, app.FULL_COLOUR, with_exif([(0x0112, 6)])):
            self.assertEqual(self.send(data)[0], 201)
        sizes = [(p["width"], p["height"]) for p in self.call("GET", "/api/v1/photos")[1]["photos"]]
        self.assertEqual(sorted(sizes), [(40, 64), (64, 40), (64, 40)])

    def test_it_will_not_start_on_someones_photos(self):
        """The frame is made for cards with someone's photos. It must leave them as they are."""
        (self.card / "wedding.jpg").write_bytes(GOOD)
        before = (self.card / "wedding.jpg").stat().st_mtime_ns
        self.frame.scan()
        self.assertEqual([p["name"] for p in self.call("GET", "/api/v1/photos")[1]["photos"]], ["wedding.jpg"])
        self.assertEqual((self.card / "wedding.jpg").read_bytes(), GOOD)
        self.assertEqual((self.card / "wedding.jpg").stat().st_mtime_ns, before)

    def test_the_picture_turns_at_once(self):
        self.send(GOOD)
        self.sim.wait_screen("photos", "phone-added")
        photos = self.call("GET", "/api/v1/photos")[1]
        for way in ("portrait", "landscape"):
            self.assertEqual(self.call("PUT", "/api/v1/settings", {"hangs": way})[1]["hangs"], way)
            display = self.call("GET", "/api/v1/status")[1]["display"]
            self.assertEqual(display, {"width": 1280, "height": 800, "hangs": way}, "only hangs changes")
            self.sim.wait(lambda s: s["hangs"] == way, way, 3)
        self.assertEqual(self.call("GET", "/api/v1/photos")[1], photos, "photos stay as they are")

    def test_the_page_opens(self):
        status, page = self.call("GET", "/", token=None)
        self.assertEqual(status, 200)
        self.assertIn(b"SD Photo Frame", page)
        self.assertNotIn(b"123456", page, "the code is only on the screen of the frame")

    def test_card_pulled_out(self):
        self.call("POST", "/fake/set", {"cardState": "missing"})
        self.assertEqual(self.code(self.send(GOOD)), (503, "card_missing"))
        self.sim.wait_screen("no-card", "phone-added")
        for _ in range(100):
            card = self.call("GET", "/api/v1/status")[1]["card"]
            if card["state"] != "ok":
                break
            time.sleep(0.05)
        self.assertEqual((card["state"], card["totalBytes"]), ("missing", 0))
        self.call("POST", "/fake/set", {"cardState": "ok"})
        for _ in range(100):
            if self.call("GET", "/api/v1/status")[1]["card"]["state"] == "ok":
                break
            time.sleep(0.05)
        self.assertEqual(self.send(GOOD)[0], 201, "back without a restart")


del app.FakeFrameTest  # or unittest would run the original here too

if __name__ == "__main__":
    unittest.main()
