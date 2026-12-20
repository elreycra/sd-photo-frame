"""Setting up by touch, the card, the night, updates and the mailbox, on the
whole frame. Run with: make -C firmware/test frame"""
import base64
import concurrent.futures
import datetime
import hashlib
import http.client
import http.server
import json
import os
import pathlib
import random
import re
import shutil
import socket
import struct
import subprocess
import tempfile
import threading
import time
import unittest
import urllib.parse
import zoneinfo

from test_frame import GOOD, Sim, b64, different, qr

from cryptography.hazmat.primitives.ciphers.aead import AESGCM

from cryptography.exceptions import InvalidTag  # noqa: F401  (the mailbox never needs it, only the senders here)


def program(version, low=0, high=199, name=b"photoframe", chip=18, size=300_000):
    """Looks like an ESP-IDF program for this chip, as far as the frame checks it."""
    head = bytes([0xE9, 6, 2, 0x4F]) + struct.pack("<I", 0x4FF00000) + bytes([0xEE, 0, 0, 0]) + struct.pack("<HBHH", chip, 0, low, high) + bytes(4) + b"\1"
    assert len(head) == 24
    part = struct.pack("<II", 0x48000020, 0x10000)
    text = struct.pack("<IIII", 0xABCD5432, 0, 0, 0) + version.encode().ljust(32, b"\0") + name.ljust(32, b"\0") + bytes(176)
    return (head + part + text).ljust(size, b"x")


class FrameTest(unittest.TestCase):
    options = {}

    def setUp(self):
        self.dir = tempfile.TemporaryDirectory()
        self.top = pathlib.Path(self.dir.name)
        self.card, self.memory = self.top / "card", self.top / "memory"
        self.sim = None
        self.token = None

    def tearDown(self):
        if self.sim:
            self.sim.kill()
        self.dir.cleanup()

    def start(self, **options):
        if self.sim:
            self.sim.kill()
        self.sim = Sim(self.card, self.memory, **options)
        return self.sim

    def call(self, method, path, body=None, headers=None, raw=False):
        headers = dict(headers or {})
        if self.token:
            headers["Authorization"] = "Bearer " + self.token
        if isinstance(body, (dict, list)):
            body = json.dumps(body).encode()
        c = http.client.HTTPConnection("127.0.0.1", self.sim.port, timeout=30)
        try:
            c.request(method, "/api/v1/" + path, body, headers)
            r = c.getresponse()
            data = r.read()
            return r.status, json.loads(data) if data and not raw and "json" in r.getheader("Content-Type", "") else data
        finally:
            c.close()

    def join(self):
        self.sim.wait_screen("add-phone")
        self.token = self.call("POST", "pair", {"code": "123456", "device": "Ana's phone"})[1]["token"]

    def send(self, data, **meta):
        return self.call("POST", "photos", data, {"X-Photo-Meta": b64(json.dumps(meta).encode())})

    def until(self, check, what, seconds=15):
        end = time.time() + seconds
        while time.time() < end:
            value = check()
            if value:
                return value
            time.sleep(0.03)
        self.fail("waited for " + what)


class Setup(FrameTest):
    def test_from_the_box_to_the_first_photo(self):
        """The whole way, only by touch and one phone."""
        sim = self.start(wifi=False)
        sim.wait_screen("hello")
        self.assertEqual(self.call("POST", "pair", {"code": "123456"})[0], 403, "no pairing before the code is shown")
        sim.tap("Start")
        sim.wait_screen("wifi-list")
        sim.tap("Home")
        sim.wait_screen("wifi-password")
        self.assertFalse(sim.ask("tap", text="Join"), "not before 8 characters")
        sim.type("wrong pass")
        sim.wait(lambda s: s["typed"] == "wrong pass", "the typed password", 3)
        sim.tap("Join")
        sim.wait_screen("wifi-wrong-password")
        self.assertNotIn("wifi", self.memory.read_text(), "a wrong password is not kept")
        sim.tap("Type again")
        sim.wait_screen("wifi-password")
        for _ in range(10):
            sim.tap("Del")
        sim.type("correct horse")
        sim.tap("Join")
        sim.wait_screen("wifi-joined")
        sim.tap("Next")
        s = sim.wait_screen("add-phone")
        self.assertIn("123 456", s["texts"])
        self.join()
        s = sim.wait_screen("phone-added")
        self.assertIn("Ana's phone can send photos now. They show up here.", s["texts"])
        self.assertEqual(self.send(GOOD, sender="Ana")[0], 201)
        sim.tap("Okay")
        sim.wait_screen("photos")
        before = sim.state()["shown"]
        self.assertGreater(before, 5)
        # The plug is pulled. After that it goes straight to the photos.
        sim = self.start()
        sim.wait_screen("photos")
        self.assertEqual(self.call("GET", "status")[1]["wifi"]["ssid"], "Home")
        self.assertNotIn("correct horse", "".join(p.read_text(errors="replace") for p in self.card.rglob("*") if p.is_file()))

    def test_capitals_and_signs(self):
        sim = self.start(wifi=False)
        sim.wait_screen("hello")
        sim.tap("Start")
        sim.wait_screen("wifi-list")
        while "My Wi-Fi is not here" not in sim.state()["texts"]:
            sim.tap("More")
        sim.tap("My Wi-Fi is not here")
        sim.wait_screen("wifi-name")
        sim.tap("ABC")
        sim.type("Secret")
        sim.wait(lambda s: s["typed"] == "Secret", "one capital letter, then small ones", 3)
        sim.tap("Next")
        s = sim.wait_screen("wifi-password")
        self.assertIn("Type the password of Secret", s["texts"])
        sim.tap("!?#")
        sim.type("$_\"`~\\|")
        sim.tap("abc")
        sim.type("a1")
        sim.wait(lambda s: s["typed"] == "$_\"`~\\|a1", "every sign in its order", 3)
        sim.tap("Join")
        sim.wait_screen("wifi-no-answer")
        sim.tap("Other Wi-Fi")
        sim.wait_screen("wifi-list")

    def test_a_network_without_password(self):
        sim = self.start(wifi=False)
        sim.wait_screen("hello")
        sim.tap("Start")
        sim.wait_screen("wifi-list")
        sim.tap("Library guests")
        sim.wait_screen("wifi-no-answer")  # it does not answer here, but nobody asked for a password

    def test_without_wifi(self):
        """Someone who only wants to put a card in has to say so once."""
        sim = self.start(wifi=False)
        (self.card / "a.jpg").write_bytes(GOOD)
        sim.wait_screen("hello")
        sim.tap("Not now")
        sim.wait_screen("no-photos", "photos")
        sim.ask("scan")
        sim.wait_screen("photos")
        sim = self.start(wifi=False)
        sim.wait_screen("photos")

    def test_hello_gives_way_to_photos(self):
        self.card.mkdir()
        (self.card / "a.jpg").write_bytes(GOOD)
        sim = self.start(wifi=False, speed=60)
        sim.wait_screen("hello")
        sim.wait_screen("photos")

    def test_the_wifi_chip_is_dead(self):
        sim = self.start(wifi=False)
        sim.ask("set", broken=1)
        sim.wait_screen("hello")
        sim.tap("Start")
        sim.wait_screen("wifi-broken")
        sim.tap("Back")
        sim.wait_screen("hello")

    def test_wrong_new_wifi_does_not_lose_the_old(self):
        sim = self.start()
        self.join()
        sim.wait_screen("phone-added")
        sim.tap("Okay")
        sim.wait_screen("no-photos")
        sim.tap("Wi-Fi")
        sim.wait_screen("wifi-list")
        sim.tap("Garcia family")
        sim.wait_screen("wifi-password")
        sim.type("whatever")
        sim.tap("Join")
        sim.wait_screen("wifi-no-answer")
        sim.wait(lambda s: s["wifi"] == "Home", "the old Wi-Fi")

    def test_the_router_was_off(self):
        sim = self.start()
        self.join()
        sim.ask("set", router="Nobody")
        self.until(lambda: self.call("GET", "status")[1]["wifi"]["rssi"] == 0, "no Wi-Fi", 20)
        sim.ask("set", router="Home")
        self.until(lambda: self.call("GET", "status")[1]["wifi"]["rssi"] < 0, "Wi-Fi again", 30)

    def test_turning_at_the_frame(self):
        sim = self.start()
        self.join()
        self.send(GOOD)
        sim.wait_screen("phone-added")
        sim.tap("Okay")
        sim.wait_screen("photos")
        self.assertTrue(sim.ask("tap"))
        s = sim.wait_screen("menu")
        self.assertIn("Wi-Fi: Home", s["texts"])
        self.assertIn("Version 0.9.0", s["texts"])
        sim.tap("Turn the picture")
        sim.wait(lambda s: s["hangs"] == "portrait", "portrait")
        self.assertEqual(self.call("GET", "settings")[1]["hangs"], "portrait")
        sim.tap("Back to the photos")
        sim.wait(lambda s: s["screen"] == "photos" and s["hangs"] == "portrait", "the photo, turned")
        sim = self.start()
        self.assertEqual(sim.wait_screen("photos")["hangs"], "portrait")

    def test_a_name_for_the_frame(self):
        sim = self.start()
        self.join()
        self.call("PUT", "settings", {"name": "Grandma's frame"})
        sim.wait(lambda s: s["announced"] == "Grandma's frame", "the new name on the network")


class Photos(FrameTest):
    def ready(self, n, **options):
        self.card.mkdir(exist_ok=True)
        for i in range(n):
            (self.card / f"{i}.jpg").write_bytes(different(i))
        sim = self.start(**options)
        sim.wait_screen("photos")
        self.token = self.pair_from_menu()
        return sim

    def pair_from_menu(self):
        self.sim.wait(lambda s: s["shown"] > 0 and s["wifi"], "a photo")
        self.sim.ask("tap")
        self.sim.wait_screen("menu")
        self.sim.tap("Add a phone")
        self.join()
        self.sim.wait_screen("phone-added")
        self.sim.tap("Okay")
        self.sim.wait_screen("photos")
        return self.token

    def test_swiping(self):
        sim = self.ready(4)
        self.call("PUT", "settings", {"slideshow": {"seconds": 3600, "order": "in_order"}})
        time.sleep(0.5)
        for way in (-400, -400, 400, 400, -400):
            before = sim.state()["shown"]
            sim.ask("swipe", dx=way)
            sim.wait(lambda s: s["shown"] > before, "another photo")
        self.assertEqual(sim.state()["screen"], "photos")

    def test_a_new_photo_is_shown_at_once(self):
        sim = self.ready(2)
        self.call("PUT", "settings", {"slideshow": {"seconds": 3600}})
        time.sleep(0.5)
        before = sim.state()["shown"]
        self.send(different(77))
        sim.wait(lambda s: s["shown"] > before, "the new photo", 3)

    def test_a_deleted_photo_leaves_the_screen(self):
        sim = self.ready(1)
        self.call("PUT", "settings", {"slideshow": {"seconds": 3600}})
        time.sleep(0.5)
        photo = self.call("GET", "photos")[1]["photos"][0]
        self.assertEqual(self.call("DELETE", "photos/" + photo["id"])[0], 204)
        sim.wait_screen("no-photos")

    def test_the_night(self):
        sim = self.ready(2, speed=1000)
        zone = {"timeZone": "Europe/Madrid", "schedule": {"enabled": True, "on": "07:30", "off": "22:00"}}
        self.assertEqual(self.call("PUT", "settings", zone)[0], 200)
        sim.ask("set", clock=0)
        time.sleep(0.6)
        self.assertGreater(sim.state()["light"], 0, "on as long as the frame does not know the time")
        sim.ask("set", clock=1782939600)  # 1 July 2026, 23:00 in Madrid, 21:00 UTC
        sim.wait(lambda s: s["light"] == 0, "dark")
        shown = sim.state()["shown"]
        time.sleep(1)
        self.assertEqual(sim.state()["shown"], shown, "nothing moves in the dark")
        sim.ask("tap")
        s = sim.wait(lambda s: s["light"] > 0, "light after a touch")
        self.assertEqual(s["screen"], "photos", "the first touch only wakes the frame")
        sim.wait(lambda s: s["light"] == 0, "dark again")
        sim.ask("set", clock=1782970200)  # 07:30 in Madrid
        sim.wait(lambda s: s["light"] > 0, "morning")
        self.call("PUT", "settings", {"brightness": 35})
        sim.wait(lambda s: s["light"] == 35, "less light")

    def test_many_phones_at_once(self):
        sim = self.ready(3)
        def one(i):
            data = different(1000 + i) + bytes(random.Random(i).randrange(300_000))
            status, answer = self.send(data, caption=f"photo {i}")
            if status != 201:
                return (i, status, answer)
            if self.call("GET", "photos/" + answer["id"])[1] != data:
                return (i, "other bytes")
            if self.call("GET", "photos/" + answer["id"] + "?size=thumb")[1][:2] != b"\xff\xd8":
                return (i, "no thumb")
            return None if i % 3 else (None if self.call("DELETE", "photos/" + answer["id"])[0] == 204 else (i, "delete"))
        with concurrent.futures.ThreadPoolExecutor(6) as pool:
            answers = list(pool.map(one, range(40)))
        self.assertEqual([a for a in answers if a], [])
        self.assertEqual(self.call("GET", "status")[1]["card"]["photos"], 3 + 40 - 14)
        sim.ask("scan")
        photos, after = [], ""
        while after is not None:
            page = self.call("GET", "photos?limit=7" + after)[1]
            photos += page["photos"]
            after = page["next"] and "&after=" + page["next"]
        self.assertEqual(len({p["id"] for p in photos}), 29)
        self.assertEqual(sum(p["caption"].startswith("photo ") for p in photos), 26)


class Card(FrameTest):
    def test_no_card_and_back(self):
        sim = self.start(state="missing")
        sim.wait_screen("no-card")
        self.card.joinpath("a.jpg").write_bytes(GOOD)
        sim.ask("set", card="ok")
        sim.wait_screen("photos")
        sim.ask("set", card="missing")
        sim.wait_screen("no-card")
        sim.ask("set", card="silent")
        sim.wait_screen("card-trouble")
        sim.ask("set", card="ok")
        sim.wait_screen("photos")

    def test_a_card_that_needs_preparing(self):
        sim = self.start(state="wrong")
        sim.wait_screen("wrong-card")
        keep = self.card / "video.mov"
        keep.write_bytes(b"film")
        sim.tap("Prepare this card")
        sim.wait_screen("erase")
        sim.tap("No, keep it")
        sim.wait_screen("wrong-card")
        self.assertTrue(keep.exists())
        sim.tap("Prepare this card")
        sim.wait_screen("erase")
        self.assertFalse(sim.ask("tap", text="Yes, erase it") and not keep.exists() and sim.state()["screen"] == "erase")
        if keep.exists():  # that touch came too early and did not count, as it should
            sim.tap("Yes, erase it")
        sim.wait_screen("erased")
        self.assertFalse(keep.exists())
        sim.tap("Okay")
        sim.wait_screen("add-phone", "no-photos")

    def test_a_touch_that_comes_too_early(self):
        sim = self.start(state="wrong")
        sim.wait_screen("wrong-card")
        sim.tap("Prepare this card")
        sim.wait_screen("erase")
        sim.ask("tap", text="Yes, erase it")
        self.assertEqual(sim.state()["screen"], "erase")

    def test_nobody_answers_the_question(self):
        sim = self.start(speed=20)
        self.join()
        self.send(GOOD)
        self.assertEqual(self.call("POST", "card/format", {"confirm": "ERASE"})[0], 202)
        sim.wait_screen("erase")
        self.until(lambda: self.call("GET", "status")[1]["card"]["state"] == "ok", "the question to end")
        self.assertEqual(self.call("GET", "status")[1]["card"]["photos"], 1)

    def test_erasing_during_an_upload(self):
        sim = self.start()
        self.join()
        sim.ask("set", speed=100_000)
        with concurrent.futures.ThreadPoolExecutor(1) as pool:
            upload = pool.submit(self.send, different(1) + bytes(600_000))
            time.sleep(1)
            self.call("POST", "card/format", {"confirm": "ERASE"})
            sim.wait_screen("erase")
            sim.tap("Yes, erase it")
            sim.wait_screen("erased")
            self.assertEqual(upload.result()[0], 503)
        sim.ask("set", speed=0)
        self.assertEqual(self.call("GET", "status")[1]["card"]["photos"], 0)
        self.assertEqual(self.send(GOOD)[0], 201)

    def test_pulled_out_during_everything(self):
        sim = self.start()
        self.join()
        rng = random.Random(4)
        for i in range(6):
            with concurrent.futures.ThreadPoolExecutor(4) as pool:
                uploads = [pool.submit(self.send, different(i * 10 + k) + bytes(200_000)) for k in range(6)]
                time.sleep(rng.random() * 0.2)
                sim.ask("set", card="missing")
                got = [u.result()[0] for u in uploads]
            self.assertTrue(set(got) <= {201, 503}, got)
            sim.ask("set", card="ok")
            self.until(lambda: self.call("GET", "status")[1]["card"]["state"] == "ok", "the card")
        sim.ask("scan")
        for p in self.call("GET", "photos")[1]["photos"]:
            self.assertEqual(len(self.call("GET", "photos/" + p["id"])[1]), p["bytes"])

    def test_full(self):
        sim = self.start()
        self.join()
        sim.wait_screen("phone-added")
        sim.tap("Okay")
        sim.wait_screen("no-photos")
        sim.ask("set", free=100)
        self.assertEqual(self.send(GOOD)[0], 507)
        sim.wait_screen("card-full")
        sim.tap("Okay")
        self.assertEqual(self.send(GOOD)[0], 507)
        time.sleep(0.5)
        self.assertNotEqual(sim.state()["screen"], "card-full", "said once, not for every photo")


class Updates(FrameTest):
    def put(self, name, data):
        self.card.mkdir(exist_ok=True)
        (self.card / name).write_bytes(data)

    def test_install(self):
        self.put("photoframe-old-chip.bin", program("1.0.0"))
        self.put("photoframe-new-chip.bin", program("1.2.0", 300, 399))
        self.put("photoframe-older.bin", program("0.8.9"))
        self.put("photoframe-other.bin", program("3.0.0", name=b"radio"))
        self.put("photoframe-esp32.bin", program("3.0.0", chip=0))
        self.put("photoframe.bin", b"\xe9 nothing")
        sim = self.start()
        s = sim.wait_screen("update")
        self.assertIn("Version 1.0.0 is on the card. Installing it takes a few minutes. Your photos stay.", s["texts"])
        sim.tap("Install")
        sim.wait(lambda s: s["restarts"] == 1, "the restart")
        self.assertEqual((self.top / "memory.update").read_bytes(), program("1.0.0"))
        self.assertTrue((self.card / "photoframe-old-chip.bin").exists(), "files of the owner stay")
        # It comes back with the old version, because the new one did not run. Twice.
        sim = self.start()
        sim.wait_screen("update-failed")
        sim.tap("Okay")
        sim.wait_screen("update")
        sim.tap("Install")
        sim.wait(lambda s: s["restarts"] == 1, "the restart")
        sim = self.start()
        sim.wait_screen("update-failed")
        sim.tap("Okay")
        sim.wait_screen("add-phone")
        time.sleep(0.5)
        self.assertEqual(sim.state()["screen"], "add-phone", "not offered a third time")

    def test_it_worked(self):
        self.memory.write_text("update\t0.9.0 2\nwifi\t" + json.dumps({"name": b64(b"Home"), "password": "correct horse"}) + "\n")
        sim = self.start(speed=10)
        s = sim.wait_screen("updated")
        self.assertIn("It now has version 0.9.0.", s["texts"])
        sim.wait(lambda s: s["kept"] == 1, "the new version to be kept")
        self.until(lambda: "0.9.0 2" not in self.memory.read_text(), "the note to go")

    def test_not_now(self):
        self.put("photoframe.bin", program("1.0.0"))
        sim = self.start()
        sim.wait_screen("update")
        sim.tap("Not now")
        sim.wait_screen("add-phone")

    def test_card_fails_on_the_way(self):
        self.put("photoframe.bin", program("1.0.0"))
        sim = self.start()
        sim.wait_screen("update")
        sim.ask("set", update_limit=100_000)
        sim.tap("Install")
        sim.wait_screen("update-failed")
        self.assertEqual(sim.state()["restarts"], 0)

    def test_hostile_files(self):
        rng = random.Random(5)
        good = program("1.0.0", size=400)
        for i in range(300):
            data = bytearray(good)
            for _ in range(rng.randrange(1, 6)):
                data[rng.randrange(0, 290)] = rng.randrange(256)
            self.put(f"photoframe-{i}.bin", bytes(data[:rng.choice([0, 1, 23, 100, 287, 288, 400])]))
        sim = self.start()
        sim.wait_screen("update", "add-phone")


class Mailbox(http.server.BaseHTTPRequestHandler):
    """Sections 4 and 5 of docs/interfaces.md, in memory."""
    PASSWORD = "a long password, really"
    protocol_version = "HTTP/1.1"

    def log_message(self, *a):
        pass

    def reply(self, status, body=b""):
        if isinstance(body, dict):
            body = json.dumps(body).encode()
        self.send_response(status)
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Connection", "close")
        self.end_headers()
        self.wfile.write(body)
        self.close_connection = True

    def handle_one(self):
        s = self.server
        body = self.rfile.read(int(self.headers.get("Content-Length") or 0))
        token = (self.headers.get("Authorization") or "")[7:]
        s.calls.append((self.command, self.path))
        trick = s.trick(self.command, self.path) if s.trick else None
        if trick == "hang up":
            self.close_connection = True
            self.connection.close()
            return
        if trick is not None:
            return self.reply(*trick)
        m = re.fullmatch(r"/v1/box/([\w-]{22,})(/tokens|/items(/([\w-]+))?)?", self.path)
        if not m:
            return self.reply(404, {"error": {"code": "not_found"}})
        box, rest, _, item = m.groups()
        if rest == "/tokens" or not rest:
            if token != s.password:
                return self.reply(401, {"error": {"code": "bad_token"}})
            if rest:
                s.boxes.setdefault(box, {"items": {}}).update(json.loads(body))
            else:
                s.boxes.pop(box, None)
            return self.reply(204)
        b = s.boxes.get(box)
        who = "sender" if self.command == "POST" else "frame"
        if not b or hashlib.sha256(token.encode()).hexdigest() != b[who]:
            return self.reply(401, {"error": {"code": "bad_token"}})
        if self.command == "POST":
            s.count += 1
            b["items"]["item%d" % s.count] = body
            return self.reply(201, {"id": "item%d" % s.count})
        if not item:
            items = [{"id": k, "bytes": len(v), "addedAt": "2026-12-20T15:30:12Z"} for k, v in b["items"].items()]
            return self.reply(200, {"items": items[:100]})
        if self.command == "DELETE":
            b["items"].pop(item, None)
            return self.reply(204)
        return self.reply(200, b["items"][item]) if item in b["items"] else self.reply(404)

    do_GET = do_POST = do_PUT = do_DELETE = handle_one


class Mail(FrameTest):
    def setUp(self):
        super().setUp()
        self.box = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Mailbox)
        self.box.daemon_threads = True
        self.box.boxes, self.box.calls, self.box.trick, self.box.count, self.box.password = {}, [], None, 0, Mailbox.PASSWORD
        threading.Thread(target=self.box.serve_forever, kwargs={"poll_interval": 0.01}, daemon=True).start()
        self.url = "http://127.0.0.1:%d" % self.box.server_address[1]
        self.start()
        self.join()

    def tearDown(self):
        self.box.shutdown()
        self.box.server_close()
        super().tearDown()

    def connect(self):
        status, answer = self.call("PUT", "mailbox", {"url": self.url + "/", "password": self.box.password})
        self.assertEqual(status, 200, answer)
        return self.invite(answer["invite"])

    def invite(self, link):
        address, _, rest = link.partition("/#")
        self.assertEqual(address, self.url)
        return dict(part.split("=", 1) for part in rest.split("&"))

    def seal(self, invite, jpeg, key=None, version=1, **meta):
        text = json.dumps(meta).encode()
        iv = os.urandom(12)
        key = key or base64.urlsafe_b64decode(invite["k"] + "=")
        return bytes([version]) + iv + AESGCM(key).encrypt(iv, struct.pack(">I", len(text)) + text + jpeg, b"\1")

    def post(self, invite, sealed, port=None):
        c = http.client.HTTPConnection("127.0.0.1", port or self.box.server_address[1], timeout=10)
        c.request("POST", f"/v1/box/{invite['b']}/items", sealed, {"Authorization": "Bearer " + invite["t"]})
        status = c.getresponse().status
        c.close()
        return status

    def photos(self):
        return self.call("GET", "photos")[1]["photos"]

    def items(self, invite):
        return list(self.box.boxes[invite["b"]]["items"])

    def test_the_whole_way(self):
        self.assertEqual(self.call("GET", "mailbox"), (200, {"state": "off"}))
        invite = self.connect()
        self.assertEqual(invite["d"], "1280x800")
        self.assertEqual(self.call("GET", "mailbox")[1]["state"], "ok")
        self.call("PUT", "settings", {"hangs": "portrait"})
        self.assertEqual(self.invite(self.call("GET", "mailbox")[1]["invite"])["d"], "800x1280")
        for i in range(25):
            self.assertEqual(self.post(invite, self.seal(invite, different(i), caption=f"from far {i}", sender="Luis", takenAt="2026-12-20T15:30:12Z")), 201)
        self.sim.ask("collect")
        photos = self.photos()
        self.assertEqual(sorted(p["caption"] for p in photos), sorted(f"from far {i}" for i in range(25)))
        self.assertEqual({(p["sender"], p["takenAt"]) for p in photos}, {("Luis", "2026-12-20T15:30:12Z")})
        self.assertEqual(self.items(invite), [])
        memory, card = self.memory.read_text(), b"".join(p.read_bytes() for p in self.card.rglob("*") if p.is_file())
        for secret in (invite["k"], invite["t"], self.box.password):
            self.assertIn(secret, memory)
            self.assertNotIn(secret.encode(), card)
        last = self.call("GET", "mailbox")[1]["lastCheck"]
        self.assertRegex(last, r"^20\d\d-\d\d-\d\dT\d\d:\d\d:\d\dZ$")
        self.sim = Sim(self.card, self.memory) if self.sim.kill() is None else None
        self.assertEqual(self.invite(self.call("GET", "mailbox")[1]["invite"])["b"], invite["b"])
        self.assertEqual(self.call("DELETE", "mailbox")[0], 204)
        self.assertNotIn(invite["b"], self.box.boxes)
        self.assertNotIn(invite["k"], self.memory.read_text())

    def test_it_looks_by_itself(self):
        invite = self.connect()
        self.post(invite, self.seal(invite, GOOD))
        self.until(self.photos, "the photo", 70)

    def test_saved_before_deleted(self):
        """Whenever the mailbox is asked to delete something, it has to be on the card."""
        invite = self.connect()
        missing = []

        def look(method, path):
            if method == "DELETE" and "/items/" in path:
                data = originals[path.rsplit("/", 1)[1]]
                on_card = {p.read_bytes() for p in self.card.glob("photos/*/*.jpg")}
                captions = (self.card / ".frame/library.json").read_text()
                if data[0] not in on_card or data[1] not in captions:
                    missing.append(path)
        originals = {}
        for i in range(12):
            originals["item%d" % (i + 1)] = (different(i), f"caption {i}")
            self.post(invite, self.seal(invite, different(i), caption=f"caption {i}"))
        self.box.trick = look
        self.sim.ask("collect")
        self.assertEqual((missing, self.items(invite), len(self.photos())), ([], [], 12))

    def test_bad_items(self):
        invite = self.connect()
        sealed = self.seal(invite, GOOD)
        bad = [b"", b"\1", sealed[:28], sealed[:-1], sealed[:-1] + bytes([sealed[-1] ^ 1]), b"\2" + sealed[1:], os.urandom(500),
               self.seal(invite, GOOD, key=os.urandom(32)), self.seal(invite, b"not a picture"), self.seal(invite, GOOD[:-40])]
        for b in bad:
            self.post(invite, b)
        self.post(invite, sealed)
        self.sim.ask("collect")
        self.assertEqual(len(self.photos()), 1, "one bad item does not stop the good ones")
        self.assertEqual(len(self.items(invite)), len(bad), "tried twice before anything is thrown away")
        self.sim.ask("collect")
        self.assertEqual(self.items(invite), [])
        self.assertEqual(len(self.photos()), 1)

    def test_card_full_or_gone(self):
        invite = self.connect()
        self.post(invite, self.seal(invite, GOOD))
        self.sim.ask("set", free=100)
        self.sim.ask("collect")
        self.assertEqual(len(self.items(invite)), 1, "stays in the mailbox")
        self.assertEqual(self.call("GET", "mailbox")[1]["state"], "ok")
        self.sim.ask("set", free=-1, card="missing")
        self.sim.ask("collect")
        self.assertEqual(len(self.items(invite)), 1)
        self.sim.ask("set", card="ok")
        self.until(lambda: self.call("GET", "status")[1]["card"]["state"] == "ok", "the card")
        self.sim.ask("collect")
        self.assertEqual((len(self.items(invite)), len(self.photos())), (0, 1))

    def test_setting_it_up_wrong(self):
        put = lambda url, password: self.call("PUT", "mailbox", {"url": url, "password": password})
        for url in ("", "http://example.org", "https://", "https://a/b", "https://a b", "https://me@example.org", "https://a?x", "ftp://a", "https://" + "a" * 200, self.url + "/v1"):
            self.assertEqual(put(url, "x" * 20)[0], 400, url)
        self.assertEqual(put(self.url, "")[0], 400)
        for password in ("a\r\nX: y" + "x" * 16, "contraseña muy larga", " spaces at the ends ", "x" * 201):
            self.assertEqual(put(self.url, password)[0], 400, password)
        self.assertEqual(self.call("PUT", "mailbox", b"[]")[0], 400)
        status, answer = put(self.url, "another password")
        self.assertEqual((status, answer["error"]["code"]), (403, "mailbox_password"))
        status, answer = put("http://127.0.0.1:1", "x" * 20)
        self.assertEqual((status, answer["error"]["code"]), (502, "mailbox_unreachable"))
        self.assertEqual(self.call("GET", "mailbox")[1], {"state": "off"})

    def test_reset(self):
        old = self.connect()
        self.sim.ask("set", card="missing")  # so that this photo is still waiting at the reset
        self.post(old, self.seal(old, different(5)))
        self.box.trick = lambda method, path: (500, b"")
        status, answer = self.call("POST", "invite/reset", {})
        self.assertEqual((status, answer["error"]["code"]), (502, "mailbox_unreachable"))
        self.assertEqual(self.call("GET", "status")[0], 200, "nothing changed")
        self.box.trick = None
        status, answer = self.call("POST", "invite/reset", {})
        self.assertEqual(status, 200)
        self.token = answer["token"]
        new = self.invite(self.call("GET", "mailbox")[1]["invite"])
        self.assertEqual(new["b"], old["b"])
        self.assertTrue(new["t"] != old["t"] and new["k"] != old["k"])
        self.assertEqual(self.post(old, self.seal(old, GOOD)), 401)
        self.assertEqual(self.post(new, self.seal(new, GOOD)), 201)
        self.sim.ask("set", card="ok")
        self.until(lambda: self.call("GET", "status")[1]["card"]["state"] == "ok", "the card")
        self.sim.ask("collect")
        self.assertEqual(len(self.photos()), 2, "what was waiting before the reset is not lost")
        self.assertEqual(self.items(new), [])

    def test_one_box_for_many_tries(self):
        """A mailbox has room for four boxes, so a failed try must not use up one each time."""
        names = set()
        def lose(method, path):
            names.add(path.split("/")[3])
            return "hang up"
        self.box.trick = lose
        for _ in range(3):
            self.assertEqual(self.call("PUT", "mailbox", {"url": self.url, "password": self.box.password})[0], 502)
        self.assertEqual(len(names), 1)
        self.box.trick = None
        self.assertEqual({self.connect()["b"]}, names)
        self.box.trick = lose
        self.assertEqual(self.call("DELETE", "mailbox")[0], 204, "forgotten, also when the mailbox is silent")
        self.box.trick = None
        self.assertEqual({self.connect()["b"]}, names)

    def test_two_resets(self):
        """Photos from before both resets are waiting, because there is no card. None may be lost."""
        self.sim.ask("set", card="missing")
        invites = [self.connect()]
        for i in range(3):
            self.assertEqual(self.post(invites[-1], self.seal(invites[-1], different(i))), 201)
            if i < 2:
                status, answer = self.call("POST", "invite/reset", {})
                self.assertEqual(status, 200)
                self.token = answer["token"]
                link = self.call("GET", "mailbox")[1]["invite"]
                invites.append(dict(part.split("=", 1) for part in link.partition("/#")[2].split("&")))
        for old in invites[:2]:
            self.assertEqual(self.post(old, self.seal(old, GOOD)), 401, "an old invite is blocked")
        self.sim.ask("set", card="ok")
        self.until(lambda: self.call("GET", "status")[1]["card"]["state"] == "ok", "the card")
        self.until(lambda: self.sim.ask("collect") and not self.items(invites[-1]), "an empty mailbox")
        self.assertEqual(len(self.photos()), 3)
        self.assertNotIn(invites[0]["k"], self.memory.read_text(), "the old key is forgotten afterwards")
        self.token = self.call("POST", "invite/reset", {})[1]["token"]
        self.assertNotIn("k=" + invites[-1]["k"], self.call("GET", "mailbox")[1]["invite"], "now a new key")

    def test_another_address(self):
        first = self.connect()
        self.sim.ask("set", card="missing")
        self.post(first, self.seal(first, GOOD))
        second = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Mailbox)
        second.boxes, second.calls, second.trick, second.count, second.password = {}, [], None, 0, "the other one's password"
        threading.Thread(target=second.serve_forever, kwargs={"poll_interval": 0.01}, daemon=True).start()
        url = "http://127.0.0.1:%d" % second.server_address[1]
        self.assertEqual(self.call("PUT", "mailbox", {"url": url, "password": "wrong"})[0], 403)
        self.assertEqual(self.call("GET", "mailbox")[1]["url"], self.url, "the old one stays until the new one works")
        answer = self.call("PUT", "mailbox", {"url": url, "password": second.password})
        self.assertEqual((answer[0], answer[1]["url"]), (200, url))
        self.assertNotIn(first["b"], answer[1]["invite"])
        self.sim.ask("collect")
        self.assertIn(first["b"], self.box.boxes, "not removed while a photo is waiting and there is no card")
        self.sim = Sim(self.card, self.memory) if self.sim.kill() is None else None  # the plug is pulled
        self.until(lambda: self.call("GET", "status")[1]["card"]["state"] == "ok", "the card")
        self.until(lambda: self.sim.ask("collect") and first["b"] not in self.box.boxes, "the old box to go")
        self.assertEqual(len(self.photos()), 1)
        second.shutdown()
        second.server_close()

    def test_the_answer_comes_in_time(self):
        """25 seconds at most, also while a slow download is going on. The pretend network has no time limit of its own."""
        invite = self.connect()
        self.post(invite, self.seal(invite, GOOD))
        self.box.trick = lambda m, p: time.sleep(2) if m == "GET" else None
        with concurrent.futures.ThreadPoolExecutor(1) as pool:
            pool.submit(self.sim.ask, "collect")
            time.sleep(0.5)
            begin = time.time()
            self.connect()
            self.assertLess(time.time() - begin, 5)

    @unittest.skipUnless(shutil.which("node"), "needs Node")
    def test_with_the_real_mailbox(self):
        node = subprocess.Popen(["node", str(pathlib.Path(__file__).with_name("real_mailbox.mjs")), "five words for this one test"], stdout=subprocess.PIPE)
        port = int(node.stdout.readline())
        try:
            url = "http://127.0.0.1:%d" % port
            self.assertEqual(self.call("PUT", "mailbox", {"url": url, "password": "not the right password"})[1]["error"]["code"], "mailbox_password")
            status, answer = self.call("PUT", "mailbox", {"url": url, "password": "five words for this one test"})
            self.assertEqual(status, 200, answer)
            invite = dict(part.split("=", 1) for part in answer["invite"].partition("/#")[2].split("&"))
            for i in range(12):
                self.assertEqual(self.post(invite, self.seal(invite, different(i), caption=f"far {i}"), port), 201)
            self.post(invite, b"x" * 100, port)
            self.sim.ask("collect")
            self.sim.ask("collect")
            self.assertEqual(len(self.photos()), 12)
            c = http.client.HTTPConnection("127.0.0.1", port, timeout=10)
            frame_token = json.loads(re.search(r"mailbox\t(.*)", self.memory.read_text())[1])["frame"]
            c.request("GET", f"/v1/box/{invite['b']}/items", headers={"Authorization": "Bearer " + frame_token})
            self.assertEqual(json.loads(c.getresponse().read()), {"items": []})
            c.close()
            self.token = self.call("POST", "invite/reset", {})[1]["token"]
            self.assertEqual(self.post(invite, self.seal(invite, GOOD), port), 401)
            self.assertEqual(self.call("DELETE", "mailbox")[0], 204)
        finally:
            node.kill()
            node.wait()
            node.stdout.close()

    def test_new_password(self):
        before = self.connect()
        self.box.password = "a newer, longer password"
        after = self.connect()
        self.assertEqual(before, after, "the same box and invite go on working")

    def test_the_mailbox_misbehaves(self):
        invite = self.connect()
        self.post(invite, self.seal(invite, GOOD))
        rng = random.Random(6)
        lists = [b"", b"{", b"[]", b"{}", b'{"items":5}', b'{"items":[5]}', b'{"items":[{}]}', b'{"items":[{"id":"../../x","bytes":900}]}',
                 b'{"items":[{"id":"a","bytes":-5}]}', b'{"items":[{"id":"a","bytes":99999999999}]}', b'{"items":[{"id":"' + b"a" * 500 + b'","bytes":900}]}',
                 b'{"items":[' + b",".join(b'{"id":"a%d","bytes":900}' % i for i in range(500)) + b"]}", b"x" * 100_000]
        for answer in lists:
            self.box.trick = lambda m, p: (200, answer) if p.endswith("/items") else (200, rng.randbytes(rng.choice([0, 900, 5000])))
            self.sim.ask("collect")
        for trick in ["hang up", (500, b""), (302, b""), (401, b""), (404, b""), (429, b""), (503, b""), (200, b"<html>")]:
            self.box.trick = lambda m, p: trick
            self.sim.ask("collect")
            want = "wrong_password" if trick[0] == 401 else "unreachable"
            self.assertEqual(self.call("GET", "mailbox")[1]["state"], want, trick)
        self.box.trick = None
        self.sim.ask("collect")
        self.assertEqual(self.call("GET", "mailbox")[1]["state"], "ok")
        self.assertEqual(len(self.photos()), 1)


class Tables(unittest.TestCase):
    """The frame's own tables, compared with Python."""

    def ask(self, lines):
        tool = os.environ.get("FRAME_TABLES", str(pathlib.Path(__file__).parents[1] / "build/tables"))
        return subprocess.run([tool], input="\n".join(lines) + "\n", capture_output=True, text=True, check=True).stdout.split("\n")[:-1]

    def test_time_zones(self):
        """Every zone every 20 days from the end of 2026 until 2036, and each change of the clock to the second.
        The frame knows one rule for each zone, the one that counts from now on."""
        names = sorted(zoneinfo.available_timezones() - {"Factory", "localtime"})
        known = self.ask(f"t {n} 0" for n in names)
        missing = [n for n, a in zip(names, known) if a == "none"]
        self.assertEqual([n for n in missing if "/" in n and not n.startswith(("Etc/", "SystemV/"))], [])
        names = [n for n, a in zip(names, known) if a != "none"]
        self.assertGreater(len(names), 400)
        begin, end, asked = 1797724800, 2082758400, []
        for n in names:
            z = zoneinfo.ZoneInfo(n)
            offset = lambda t: int(datetime.datetime.fromtimestamp(t, z).utcoffset().total_seconds())
            times = list(range(begin, end, 20 * 86400))
            for a, b in zip(times, times[1:]):
                asked.append((n, a, offset(a)))
                if offset(a) != offset(b):
                    while b - a > 1:
                        m = (a + b) // 2
                        a, b = (m, b) if offset(m) == offset(a) else (a, m)
                    asked += [(n, a, offset(a)), (n, b, offset(b))]
        got = self.ask(f"t {n} {t}" for n, t, _ in asked)
        wrong = [(n, t, want, g) for (n, t, want), g in zip(asked, got) if str(want) != g]
        # Cuba's new rule counts from 14 March 2027. Until then the frame is an hour off there.
        self.assertEqual([w for w in wrong if w[0] not in ("America/Havana", "Cuba") or w[1] > 1805155200], [])

    def test_the_code_to_scan(self):
        texts = ["http://photoframe.local/#c=%06d" % (i * 7919 % 1000000) for i in range(300)] + ["x" * n for n in range(1, 54)] + ["http://photoframe-2.local/#c=000000"]
        for text, got in zip(texts, self.ask("q " + t for t in texts)):
            self.assertEqual(got, "".join("#" if on else "." for row in qr.squares(text) for on in row), text)


class Hostile(FrameTest):
    def raw(self, data, wait=True):
        with socket.create_connection(("127.0.0.1", self.sim.port), timeout=15) as s:
            s.sendall(data)
            if wait:
                s.shutdown(socket.SHUT_WR)
            answer = b""
            try:
                while part := s.recv(65536):
                    answer += part
            except ConnectionResetError:
                pass
            return answer

    def test_rubbish_on_the_web_server(self):
        self.start()
        self.join()
        auth = b"Authorization: Bearer " + self.token.encode() + b"\r\n"
        good = [b"GET /api/v1/status HTTP/1.1\r\n" + auth + b"\r\n", b"GET /api/v1/photos?limit=3&after=0 HTTP/1.1\r\n" + auth + b"\r\n",
                b'PUT /api/v1/settings HTTP/1.1\r\nContent-Length: 22\r\n' + auth + b'\r\n{"brightness":50,"x":1}',
                b"POST /api/v1/photos HTTP/1.1\r\nX-Photo-Meta: e30\r\nContent-Length: %d\r\n" % len(GOOD) + auth + b"\r\n" + GOOD,
                b'POST /api/v1/pair HTTP/1.1\r\nContent-Length: 17\r\n\r\n{"code":"123456"}']
        rng = random.Random(7)
        def one(i):
            rng = random.Random(i)
            data = bytearray(rng.choice(good))
            for _ in range(rng.choice([0, 1, 1, 2, 5, 30])):
                at = rng.randrange(len(data))
                what = rng.randrange(4)
                if what == 0: data[at] = rng.randrange(256)
                elif what == 1: del data[at:at + rng.randrange(1, 20)]
                elif what == 2: data[at:at] = rng.choice([b"\r\n", b"\0", b"%", b"%zz", b":", b" ", b"A" * 300, b"9" * 30, b"\xff"])
                else: data = data[:at + 1]
                if not data: data = bytearray(b"x")
            answer = self.raw(bytes(data))
            return answer == b"" or answer.startswith(b"HTTP/1.1 ")
        with concurrent.futures.ThreadPoolExecutor(4) as pool:
            self.assertTrue(all(pool.map(one, range(1500))))
        for data in (b"A" * 100_000, b"GET / HTTP/1.1\r\n" + b"X: y\r\n" * 5000, b"\0" * 9000, b"GET " + b"/" * 9000):
            self.raw(data)
        self.assertEqual(self.raw(b"POST /api/v1/photos HTTP/1.1\r\nTransfer-Encoding: chunked\r\n" + auth + b"\r\n5\r\nhello\r\n0\r\n\r\n")[:12], b"HTTP/1.1 411")
        # Some of it was a valid request to join, and only the last 24 phones are kept.
        self.assertEqual(self.call("POST", "pair", {"code": "123456"})[0], 200)

    def test_rubbish_in_settings(self):
        self.start()
        self.join()
        rng = random.Random(8)
        good = json.dumps({"name": "Frame", "hangs": "portrait", "slideshow": {"seconds": 60, "order": "in_order"},
                           "schedule": {"enabled": True, "on": "07:30", "off": "22:00"}, "timeZone": "Europe/Madrid", "brightness": 80}).encode()
        for i in range(800):
            data = bytearray(good)
            for _ in range(rng.randrange(1, 4)):
                at = rng.randrange(len(data))
                if rng.random() < 0.5: data[at] = rng.choice(b'{}[]",:\\0159eE.-utf \0\xff')
                else: del data[at:at + rng.randrange(1, 9)]
            before = self.call("GET", "settings")[1]
            status, answer = self.call("PUT", "settings", bytes(data))
            self.assertIn(status, (200, 400), bytes(data))
            if status == 400:
                self.assertEqual(self.call("GET", "settings")[1], before)
        s = self.call("GET", "settings")[1]
        self.assertEqual(set(s), {"name", "hangs", "slideshow", "schedule", "timeZone", "brightness"})

    def test_paths(self):
        self.start()
        self.join()
        (self.top / "secret.txt").write_text("secret")
        for path in ("photos/../../secret.txt", "photos/..%2f..%2fsecret.txt", "photos/%00", "photos/", "photos/" + "f" * 240, "../../secret.txt"):
            status, body = self.call("GET", path)
            self.assertIn(status, (400, 404), path)

    def test_nothing_without_a_token(self):
        """Every call, from somebody on the same Wi-Fi who has not joined."""
        self.start()
        self.join()
        photo = self.send(GOOD)[1]["id"]
        before = self.call("GET", "settings")[1]
        mine = self.token
        calls = [("GET", "status"), ("GET", "photos"), ("GET", "photos/" + photo), ("GET", f"photos/{photo}?size=thumb"), ("DELETE", "photos/" + photo),
                 ("POST", "photos"), ("GET", "settings"), ("PUT", "settings"), ("POST", "invite/reset"), ("POST", "card/format"),
                 ("GET", "mailbox"), ("PUT", "mailbox"), ("DELETE", "mailbox"), ("GET", "nothing"), ("OPTIONS", "status"), ("GET", "pair")]
        wrong = [None, "", " ", "x", mine[:-1], mine + "x", mine[:-1] + ("A" if mine[-1] != "A" else "B"), mine.swapcase(), "A" * 159, "A" * 5000,
                 hashlib.sha256(mine.encode()).hexdigest()]
        for token in wrong:
            for method, path in calls:
                self.token = None
                headers = {} if token is None else {"Authorization": "Bearer " + token}
                body = {"brightness": 1, "confirm": "ERASE"} if method in ("POST", "PUT") else None
                status, answer = self.call(method, path, body, headers)
                self.assertEqual((status, answer["error"]["code"]), (401, "bad_token"), (method, path, token))
        for line in ("Authorization: " + mine, "Authorization: Basic " + mine, "X-Authorization: Bearer " + mine, "Cookie: token=" + mine):
            self.assertIn(b" 401 ", self.raw(f"GET /api/v1/status?token={mine} HTTP/1.1\r\n{line}\r\n\r\n".encode())[:14], line)
        self.token = mine
        self.assertEqual([p["id"] for p in self.photos()], [photo])
        self.assertEqual(self.call("GET", "settings")[1], before)
        self.assertEqual(self.call("GET", "status")[1]["card"]["state"], "ok")

    def test_lengths(self):
        """One under, at and over every limit, and far over it."""
        self.start()
        self.join()
        auth = "Authorization: Bearer " + self.token + "\r\n"
        for n in (1, 200, 239, 240, 241, 255, 256, 257, 8000):
            self.assertIn(self.raw(f"GET /api/v1/photos/{'a' * n} HTTP/1.1\r\n{auth}\r\n".encode())[9:12], (b"400", b"404"), n)
            self.assertIn(self.raw(f"GET /api/v1/photos?after={'a' * n} HTTP/1.1\r\n{auth}\r\n".encode())[9:12], (b"200", b"400", b"404"), n)
            self.assertIn(self.raw(f"{'G' * n} / HTTP/1.1\r\n\r\n".encode())[9:12], (b"400", b"404", b"401", b"431"), n)
        for n in (8150, 8180, 8191, 8192, 8193, 20000):
            self.assertIn(self.raw((f"GET /api/v1/status HTTP/1.1\r\n{auth}X: ").encode() + b"x" * n + b"\r\n\r\n")[9:12], (b"200", b"431"), n)
        for n in (8191, 8192, 8193, 100000):
            body = b'{"name":"A"}'.ljust(n)
            self.assertEqual(self.call("PUT", "settings", body)[0], 200 if n <= 8192 else 413, n)
        for size in ("-1", "+5", "0x10", "99999999999", "4294967296", "18446744073709551617", "5 5", ""):
            answer = self.raw(f"POST /api/v1/photos HTTP/1.1\r\n{auth}Content-Length: {size}\r\n\r\nhello".encode())
            self.assertIn(answer[9:12], (b"400", b"413"), size)
        twice = f"POST /api/v1/photos HTTP/1.1\r\n{auth}Content-Length: 5\r\nContent-Length: 6\r\n\r\nhello!"
        self.assertEqual(self.raw(twice.encode())[9:12], b"400")
        for key in ("code", "device"):
            for n in (6, 15, 16, 17, 64, 65, 66, 8000):
                body = {"code": "1" * 5, "device": "x"} | {key: "7" * n}
                self.assertEqual(self.call("POST", "pair", body)[0], 403, (key, n))
                self.assertEqual(self.call("POST", "pair", {"code": "123456"})[0], 200)
        for n in (2046, 2047, 2048, 2049, 4000):
            self.assertEqual(self.call("POST", "photos", GOOD, {"X-Photo-Meta": "A" * n})[0], 400, n)

    def test_only_photos_leave_the_card(self):
        """An id is never a path. Even somebody who has joined, and who knows how ids are made, gets nothing else."""
        self.card.mkdir(exist_ok=True)
        for name in ("private.txt", ".hidden.jpg", "notes/letter.pdf", "notes/../plan.doc"):
            (self.card / name).parent.mkdir(exist_ok=True)
            (self.card / name).write_bytes(GOOD if name.endswith("jpg") else b"private")
        self.start()
        self.join()
        self.assertEqual(self.send(GOOD)[0], 201)
        self.until((self.card / ".frame/library.json").is_file, "library.json")
        files = ["/" + p.relative_to(self.card).as_posix() for p in self.card.rglob("*") if p.is_file()]
        self.assertIn("/.frame/library.json", files)
        photos = {p["id"] for p in self.photos()}
        seen = set()
        for path in files + ["/.frame", "/", "/notes", "/../memory", "/private.txt/"]:
            h = 14695981039346656037
            for byte in path.encode():
                h = (h ^ byte) * 1099511628211 % 2**64
            seen |= photos & {"%016x" % h}
            if "%016x" % h in photos:
                continue
            for method in ("GET", "DELETE"):
                for name in ("%016x" % h, path, path.lstrip("/"), urllib.parse.quote(path, safe=""), "..%2f.." + path, "%2e%2e/" + path, "..\\" + path, "%016x/.." % h + path):
                    status, body = self.call(method, "photos/" + urllib.parse.quote(name, safe="/%"))
                    self.assertIn(status, (400, 404), (method, name))
                    self.assertNotIn(b"private", body if isinstance(body, bytes) else json.dumps(body).encode())
        self.assertEqual(seen, photos, "the ids here are made like the frame makes them")
        self.assertTrue(all((self.card / f[1:]).is_file() for f in files), "and nothing was deleted")

    def test_guessing_the_digits(self):
        """After 30 wrong tries in a row it takes a person at the frame to go on."""
        sim = self.start(code=None)
        sim.wait_screen("add-phone")
        def wrong(real):
            status, answer = self.call("POST", "pair", {"code": "%06d" % ((int(real) + 1) % 1000000)})
            self.assertEqual(status, 403)
            return answer["error"]["code"]
        seen = set()
        for _ in range(6):
            code = sim.wait(lambda s: s["code"] not in seen, "new digits")["code"]
            seen.add(code)
            self.assertEqual([wrong(code) for _ in range(5)], ["wrong_code"] * 4 + ["code_changed"])
        sim.wait_screen("no-photos")
        self.assertEqual(self.call("POST", "pair", {"code": sim.state()["code"]})[0], 403, "not even the right digits work now")
        for _ in range(20):
            self.assertEqual(wrong(code), "wrong_code")
        sim.tap("Add a phone")
        code = sim.wait_screen("add-phone")["code"]
        self.assertEqual(self.call("POST", "pair", {"code": code})[0], 200)

    def test_slow_strangers_cannot_block_the_others(self):
        """Eight connections that send one byte now and then. There are four workers."""
        self.start()
        self.join()
        stop = threading.Event()
        def drip(first):
            while not stop.is_set():
                try:
                    with socket.create_connection(("127.0.0.1", self.sim.port)) as s:
                        s.sendall(first)
                        for _ in range(400):
                            if stop.wait(0.1): return
                            s.sendall(b" ")
                except OSError:
                    return  # cut off, as it should be
        pair = b"POST /api/v1/pair HTTP/1.1\r\nContent-Length: 8000\r\n\r\n"
        photo = b"POST /api/v1/photos HTTP/1.1\r\nAuthorization: Bearer x\r\nContent-Length: 60000000\r\n\r\n"
        threads = [threading.Thread(target=drip, args=(first,)) for first in (pair, photo) * 4]
        for t in threads: t.start()
        try:
            time.sleep(0.5)
            self.until(self.answers, "the frame to answer the phone that has joined", 28)
        finally:
            stop.set()
            for t in threads: t.join()

    def test_a_joined_phone_may_be_slow(self):
        self.start()
        self.join()
        with socket.create_connection(("127.0.0.1", self.sim.port), timeout=15) as s:
            s.sendall(f"POST /api/v1/photos HTTP/1.1\r\nAuthorization: Bearer {self.token}\r\nContent-Length: {len(GOOD)}\r\n\r\n".encode())
            for i in range(12):
                s.sendall(GOOD[i * 100:(i + 1) * 100])
                time.sleep(1)
            s.sendall(GOOD[1200:])
            self.assertEqual(s.recv(100)[9:12], b"201")

    def test_reset_while_others_join(self):
        """No phone from before a reset may come back, also not after a restart."""
        self.start()
        self.join()
        old = []
        with concurrent.futures.ThreadPoolExecutor(3) as pool:
            for _ in range(40):
                old.append(self.token)
                joins = [pool.submit(self.call, "POST", "pair", {"code": "123456"}) for _ in range(2)]
                self.token = self.call("POST", "invite/reset", {})[1]["token"]
                for j in joins: j.result()
                kept = re.search(r"phones\t(.*)", self.memory.read_text())[1]
                self.assertNotIn(hashlib.sha256(old[-1].encode()).hexdigest(), kept, "it would be back after a restart")
                if not self.sim.state()["screen"] == "add-phone":
                    self.sim.ask("tap", text="Okay")
        mine = self.token
        for again in (False, True):
            if again:
                self.start()
            for self.token in old:
                self.assertEqual(self.call("GET", "status")[0], 401, "after a restart" if again else "at once")
            self.token = mine
            self.assertEqual(self.call("GET", "status")[0], 200)

    def test_connections_that_say_nothing(self):
        self.start()
        self.join()
        quiet = [socket.create_connection(("127.0.0.1", self.sim.port)) for _ in range(3)]
        begin = time.time()
        self.assertEqual(self.call("GET", "status")[0], 200)
        self.assertLess(time.time() - begin, 2, "one worker is still free")
        more = [socket.create_connection(("127.0.0.1", self.sim.port)) for _ in range(30)]
        self.until(lambda: self.answers(), "the frame to get rid of them", 40)
        for s in quiet + more:
            s.close()

    def photos(self):
        return self.call("GET", "photos")[1]["photos"]

    def answers(self):
        try:
            return self.call("GET", "status")[0] == 200
        except (OSError, http.client.HTTPException):
            return False


if __name__ == "__main__":
    unittest.main()
