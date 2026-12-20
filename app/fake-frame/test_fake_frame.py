"""Tests of the fake frame. Run with: python3 -m unittest, in this folder."""
import base64
import contextlib
import hashlib
import http.client
import io
import json
import pathlib
import re
import struct
import tempfile
import threading
import time
import unittest

import fake_frame
import qr

# 64x40 pictures, made once with Pillow so that the tests need nothing installed.
GOOD = base64.b64decode(
    "/9j/4AAQSkZJRgABAQAAAQABAAD/2wBDABQODxIPDRQSEBIXFRQYHjIhHhwcHj0sLiQySUBMS0dARkVQWnNiUFVtVkVGZIhlbXd7gYKBT"
    "mCNl4x9lnN+gXz/2wBDARUXFx4aHjshITt8U0ZTfHx8fHx8fHx8fHx8fHx8fHx8fHx8fHx8fHx8fHx8fHx8fHx8fHx8fHx8fHx8fHx8fH"
    "z/wAARCAAoAEADASIAAhEBAxEB/8QAFwABAQEBAAAAAAAAAAAAAAAAAAQDBf/EACIQAQAAAwgDAAAAAAAAAAAAAAAEBRIRFUNjgaLB4RQ"
    "iQf/EABkBAQADAQEAAAAAAAAAAAAAAAACAwQFBv/EACIRAQABAgQHAAAAAAAAAAAAAAACAQMEERQzEjFRUoGhsf/aAAwDAQACEQMRAD8A"
    "44Dusq6W4mnK5DLcTTlc87jd+Xj46mH26ADIvAAQ3dm7ey7s3b2uGvW3+71RRp7fRhDQ/j1e1VVnyxuDNOcrkuKXNbGNI0yoAIpAAAAAA"
    "AAAAP/Z")
FULL_COLOUR = base64.b64decode(
    "/9j/4AAQSkZJRgABAQAAAQABAAD/2wBDABQODxIPDRQSEBIXFRQYHjIhHhwcHj0sLiQySUBMS0dARkVQWnNiUFVtVkVGZIhlbXd7gYKBT"
    "mCNl4x9lnN+gXz/2wBDARUXFx4aHjshITt8U0ZTfHx8fHx8fHx8fHx8fHx8fHx8fHx8fHx8fHx8fHx8fHx8fHx8fHx8fHx8fHx8fHx8fH"
    "z/wAARCAAoAEADAREAAhEBAxEB/8QAFwABAQEBAAAAAAAAAAAAAAAAAAQDBf/EACIQAQAAAwgDAAAAAAAAAAAAAAAEBRIRFUNjgaLB4RQ"
    "iQf/EABgBAQEBAQEAAAAAAAAAAAAAAAAEBQMG/8QAIhEBAAAEBQUAAAAAAAAAAAAAAAQRQmIDBRMUFSGBocHh/9oADAMBAAIRAxEAPwDj"
    "t1KAuluJpyyMzo7+l0JUuZK0AAABw3rWIAuluJpyyMzo7+l0JUuZK0AAABDd2bt7a3J2efiLaXF3Zu3s5Ozz8Npc3hofx6vaqqz5YkiYn"
    "Xl0lJ2wcHTn1bpHcAAAAAAAAAAAAAAAAAAAB//Z")
PROGRESSIVE = base64.b64decode(
    "/9j/4AAQSkZJRgABAQAAAQABAAD/2wBDABQODxIPDRQSEBIXFRQYHjIhHhwcHj0sLiQySUBMS0dARkVQWnNiUFVtVkVGZIhlbXd7gYKBT"
    "mCNl4x9lnN+gXz/2wBDARUXFx4aHjshITt8U0ZTfHx8fHx8fHx8fHx8fHx8fHx8fHx8fHx8fHx8fHx8fHx8fHx8fHx8fHx8fHx8fHx8fH"
    "z/wgARCAAoAEADASIAAhEBAxEB/8QAFgABAQEAAAAAAAAAAAAAAAAAAAME/8QAGQEBAAMBAQAAAAAAAAAAAAAAAAECAwQF/9oADAMBAAI"
    "QAxAAAAHGO7K94X87qDK4EF2tJ0M7BEgAAAAf/8QAHBAAAQMFAAAAAAAAAAAAAAAAAAIDExASIDBA/9oACAEBAAEFAqN6G8oyMSm3m//E"
    "ABwRAAIABwAAAAAAAAAAAAAAAAABAgMQERMgMv/aAAgBAwEBPwEl81xwiVt//8QAHREAAQIHAAAAAAAAAAAAAAAAAQACAxAREyAyUf/aA"
    "AgBAgEBPwFRtzO8/qJLjU5//8QAGhAAAQUBAAAAAAAAAAAAAAAAAQAQIDAxQP/aAAgBAQAGPwJjQZat5//EABgQAAIDAAAAAAAAAAAAAA"
    "AAAAARIUDw/9oACAEBAAE/IaFYRhEiW63/2gAMAwEAAgADAAAAEAggQQoQQQQQQf/EABoRAAICAwAAAAAAAAAAAAAAAAABEBEgMWH/2gA"
    "IAQMBAT8QNE8BCUs//8QAGhEAAgIDAAAAAAAAAAAAAAAAAAEQsSBB8P/aAAgBAgEBPxArVPZI3gz/AP/EAB4QAAECBwEAAAAAAAAAAAAA"
    "AMEA8BARIDBAQfFx/9oACAEBAAE/EIANgBqf0n9LyBqWN//Z")


def with_exif(tags):
    """GOOD with extra tags, each (number, value) as a 16 bit number."""
    table = struct.pack(">H", len(tags)) + b"".join(struct.pack(">HHIHH", t, 3, 1, v, 0) for t, v in tags) + bytes(4)
    body = b"Exif\0\0MM\0*" + struct.pack(">I", 8) + table
    return GOOD[:2] + b"\xff\xe1" + struct.pack(">H", len(body) + 2) + body + GOOD[2:]


def different(n):
    """The same picture with other bytes, so it counts as another photo."""
    note = b"photo %d" % n
    return GOOD[:2] + b"\xff\xfe" + struct.pack(">H", len(note) + 2) + note + GOOD[2:]


class FakeFrameTest(unittest.TestCase):
    def setUp(self):
        self.dir = tempfile.TemporaryDirectory()
        self.card = pathlib.Path(self.dir.name) / "card"
        self.start()
        self.token = self.call("POST", "/api/v1/pair", {"code": "123456", "device": "Test"}, token=None)[1]["token"]

    def start(self):
        with contextlib.redirect_stdout(io.StringIO()):
            self.frame = fake_frame.Frame(self.card, code="123456")
        self.frame.note = lambda text: self.frame.log.append(text)
        self.server = fake_frame.Server(("127.0.0.1", 0), self.frame)
        threading.Thread(target=self.server.serve_forever, kwargs={"poll_interval": 0.01}, daemon=True).start()

    def stop(self):
        self.server.shutdown()
        self.server.server_close()

    def tearDown(self):
        self.stop()
        self.dir.cleanup()

    def call(self, method, path, body=None, token="mine", headers=None):
        headers = dict(headers or {})
        token = self.token if token == "mine" else token
        if token:
            headers["Authorization"] = "Bearer " + token
        if isinstance(body, (dict, list)):
            body = json.dumps(body).encode()
        c = http.client.HTTPConnection("127.0.0.1", self.server.server_address[1], timeout=5)
        try:
            c.request(method, path, body, headers)
            r = c.getresponse()
            data = r.read()
            is_json = "json" in (r.getheader("Content-Type") or "")
            return r.status, json.loads(data) if is_json else data
        finally:
            c.close()

    def send(self, data, **meta):
        text = base64.urlsafe_b64encode(json.dumps(meta).encode()).decode().rstrip("=")
        return self.call("POST", "/api/v1/photos", data, headers={"X-Photo-Meta": text, "Content-Type": "image/jpeg"})

    def code(self, answer):
        return answer[0], answer[1]["error"]["code"]

    # --- joining ---

    def test_every_call_needs_a_token(self):
        for method, path in [("GET", "status"), ("GET", "photos"), ("POST", "photos"), ("GET", "photos/x"), ("DELETE", "photos/x"),
                             ("GET", "settings"), ("PUT", "settings"), ("POST", "invite/reset"), ("POST", "card/format")]:
            for token in (None, "wrong"):
                self.assertEqual(self.code(self.call(method, "/api/v1/" + path, {}, token=token)), (401, "bad_token"), path)

    def test_five_wrong_tries_change_the_code(self):
        pair = lambda code: self.call("POST", "/api/v1/pair", {"code": code}, token=None)
        self.frame.code = "111111"
        for _ in range(4):
            self.assertEqual(self.code(pair("000000")), (403, "wrong_code"))
        self.assertEqual(self.code(pair("000000")), (403, "code_changed"))
        self.assertNotEqual(self.frame.code, "111111")
        self.assertEqual(pair(self.frame.code)[0], 200)

    def test_reset_blocks_the_others(self):
        other = self.call("POST", "/api/v1/pair", {"code": "123456"}, token=None)[1]["token"]
        new = self.call("POST", "/api/v1/invite/reset", {})[1]["token"]
        self.assertEqual(self.call("GET", "/api/v1/status", token=other)[0], 401)
        self.assertEqual(self.call("GET", "/api/v1/status", token=new)[0], 200)

    def test_phones_stay_joined_and_no_token_is_on_the_card(self):
        self.stop()
        self.start()
        self.assertEqual(self.call("GET", "/api/v1/status")[0], 200)
        for path in [self.frame.memory, *self.card.rglob("*")]:
            if path.is_file():
                self.assertNotIn(self.token.encode(), path.read_bytes())

    # --- photos ---

    def test_a_photo_is_saved_as_the_interface_says(self):
        status, answer = self.send(GOOD, takenAt="2026-07-04T18:05:09Z", caption="¡Hola!", sender="Ana")
        self.assertEqual((status, answer["duplicate"]), (201, False))
        page = self.call("GET", "/api/v1/photos")[1]
        self.assertIsNone(page["next"])
        p = page["photos"][0]
        self.assertEqual((p["id"], p["width"], p["height"], p["bytes"]), (answer["id"], 64, 40, len(GOOD)))
        self.assertEqual((p["takenAt"], p["caption"], p["sender"]), ("2026-07-04T18:05:09Z", "¡Hola!", "Ana"))
        self.assertRegex(p["album"] + "/" + p["name"], r"^photos/\d{4}-\d\d/\d{8}-\d{6}-[0-9a-f]{8}\.jpg$")
        self.assertEqual((self.card / p["album"] / p["name"]).read_bytes(), GOOD)
        self.assertEqual(self.call("GET", "/api/v1/photos/" + p["id"])[1], GOOD)
        self.assertEqual(self.call("GET", "/api/v1/photos/" + p["id"] + "?size=thumb")[1][:2], b"\xff\xd8")
        self.assertEqual(list((self.card / ".frame/tmp").iterdir()), [])
        self.stop()
        self.start()
        self.assertEqual(self.call("GET", "/api/v1/photos")[1]["photos"], [p], "still there after a restart")

    def test_the_same_photo_is_kept_once(self):
        first = self.send(GOOD)[1]["id"]
        self.assertEqual(self.send(GOOD), (200, {"id": first, "duplicate": True}))
        self.assertEqual(self.call("GET", "/api/v1/status")[1]["card"]["photos"], 1)

    def test_pictures_that_break_section_2_are_refused(self):
        for name, data in [("progressive", PROGRESSIVE), ("4:2:0", FULL_COLOUR), ("turning", with_exif([(0x0112, 6)])),
                           ("where", with_exif([(0x8825, 1)])), ("not a JPEG", b"\x89PNG and so on"), ("end is missing", GOOD[:-40])]:
            answer = self.send(data)
            self.assertEqual(self.code(answer), (422, "not_showable"), name)
            self.assertIn(name, answer[1]["error"]["message"])
        self.assertEqual(fake_frame.problems(with_exif([(0x0112, 1)])), [])
        self.assertEqual(self.call("GET", "/api/v1/photos")[1]["photos"], [])

    def test_limits(self):
        self.assertEqual(self.code(self.send(bytes(30_000_001))), (413, "too_large"))
        self.frame.trouble["freeBytes"] = len(GOOD) - 1
        self.assertEqual(self.code(self.send(GOOD)), (507, "card_full"))
        self.frame.trouble["freeBytes"] = None
        self.assertEqual(self.code(self.send(b"")), (400, "bad_request"))
        bad = self.call("POST", "/api/v1/photos", GOOD, headers={"X-Photo-Meta": "not base64!"})
        self.assertEqual(self.code(bad), (400, "bad_request"))

    def test_pages(self):
        ids = []
        for i in range(5):
            ids.append(self.send(different(i))[1]["id"])
        seen, after = [], ""
        while True:
            page = self.call("GET", f"/api/v1/photos?limit=2{after}")[1]
            seen += [p["id"] for p in page["photos"]]
            if page["next"] is None:
                break
            after = "&after=" + page["next"]
        self.assertEqual(sorted(seen), sorted(ids))
        self.assertEqual(len(seen), 5)
        self.assertEqual(self.code(self.call("GET", "/api/v1/photos?limit=0")), (400, "bad_request"))

    def test_delete(self):
        pid = self.send(GOOD)[1]["id"]
        self.assertEqual(self.call("DELETE", "/api/v1/photos/" + pid)[0], 204)
        self.assertEqual(self.code(self.call("DELETE", "/api/v1/photos/" + pid)), (404, "not_found"))
        self.assertEqual(list(self.card.rglob("*.jpg")), [])

    def test_photos_copied_from_a_computer(self):
        (self.card / "Holiday").mkdir()
        (self.card / "Holiday/beach.jpg").write_bytes(with_exif([(0x0112, 6)]))
        (self.card / "Holiday/IMG_1.HEIC").write_bytes(b"\0\0\0\x18ftypheic")
        (self.card / "Holiday/broken.jpg").write_bytes(b"nothing")
        (self.card / "Holiday/.DS_Store").write_bytes(b"x")
        self.send(GOOD)
        self.frame.scan()
        photos = self.call("GET", "/api/v1/photos")[1]["photos"]
        self.assertEqual([p["album"] for p in photos][1:], ["Holiday"], "received photos come first")
        self.assertEqual((photos[1]["width"], photos[1]["height"]), (40, 64), "the right way up")
        self.assertNotIn("receivedAt", photos[1])
        self.assertEqual(self.call("GET", "/api/v1/status")[1]["skipped"], [{"why": "damaged", "count": 1}, {"why": "heic", "count": 1}])

    def test_it_will_not_start_on_someones_photos(self):
        folder = pathlib.Path(self.dir.name) / "Pictures"
        folder.mkdir()
        (folder / "wedding.jpg").write_bytes(GOOD)
        with self.assertRaises(SystemExit):
            fake_frame.Frame(folder)
        self.assertEqual([p.name for p in folder.iterdir()], ["wedding.jpg"])

    # --- settings and card ---

    def test_settings(self):
        put = lambda change: self.call("PUT", "/api/v1/settings", change)
        status, s = put({"hangs": "portrait", "slideshow": {"seconds": 60}, "unknown": 1})
        self.assertEqual((status, s["hangs"], s["slideshow"]), (200, "portrait", {"seconds": 60, "order": "shuffled"}))
        self.assertNotIn("unknown", s)
        self.assertEqual(self.call("GET", "/api/v1/status")[1]["display"], {"width": 1280, "height": 800, "hangs": "portrait"})
        for wrong in [{"hangs": "sideways"}, {"brightness": 0}, {"brightness": True}, {"slideshow": {"seconds": 1}},
                      {"schedule": {"on": "25:00"}}, {"timeZone": "Mars/Base 1"}, {"timeZone": 5}, {"name": ""}, {"slideshow": 5}, [1]]:
            self.assertEqual(self.code(put(wrong)), (400, "bad_request"), wrong)
        self.assertEqual(self.call("GET", "/api/v1/settings")[1], s, "a wrong value changes nothing")

    def test_the_picture_turns_at_once(self):
        self.send(GOOD)
        photos = self.call("GET", "/api/v1/photos")[1]
        screen = lambda: re.search(r"\.screen{width:(\d+)px;height:(\d+)px", self.call("GET", "/fake")[1].decode()).groups()
        for way, size in [("portrait", ("500", "800")), ("landscape", ("800", "500"))]:
            self.assertEqual(self.call("PUT", "/api/v1/settings", {"hangs": way})[1]["hangs"], way)
            display = self.call("GET", "/api/v1/status")[1]["display"]
            self.assertEqual(display, {"width": 1280, "height": 800, "hangs": way}, "only hangs changes")
            self.assertEqual(self.call("GET", "/fake/state")[1]["hangs"], way)
            self.assertEqual(screen(), size)
        self.assertEqual(self.call("GET", "/api/v1/photos")[1], photos, "photos stay as they are")

    def test_time_zone_is_a_name(self):
        self.assertEqual(self.call("PUT", "/api/v1/settings", {"timeZone": "Europe/Madrid"})[1]["timeZone"], "Europe/Madrid")

    def test_code_to_scan(self):
        link = self.call("GET", "/fake/state", token=None)[1]["link"]
        self.assertEqual(link, "http://photoframe.local/#c=123456")
        # This exact code was read back with Apple's Core Image and Vision when it was made.
        rows = ["".join("#" if on else "." for on in row) for row in qr.squares(link)]
        self.assertEqual(hashlib.sha256("\n".join(rows).encode()).hexdigest(), "f39e25197072caa8aa44f2f98dddf746ee3461230cb8a27e5acad36a90326449")
        qr.squares("x" * 53)
        with self.assertRaises(ValueError):
            qr.squares("x" * 54)

    def test_erasing_needs_both_steps(self):
        self.send(GOOD)
        fmt = lambda body: self.call("POST", "/api/v1/card/format", body)
        self.assertEqual(self.code(fmt({"confirm": "yes"})), (400, "bad_request"))
        self.assertFalse(self.call("POST", "/fake/button", {})[1]["erased"])
        self.assertEqual(fmt({"confirm": "ERASE"})[0], 202)
        self.assertEqual(self.call("GET", "/api/v1/status")[1]["card"]["state"], "waiting_for_button")
        self.assertEqual(len(list(self.card.rglob("*.jpg"))), 1, "nothing is erased before the button")
        self.assertTrue(self.call("POST", "/fake/button", {})[1]["erased"])
        self.assertEqual(self.call("GET", "/api/v1/status")[1]["card"]["photos"], 0)

    # --- trouble ---

    def test_a_dropped_photo_can_be_sent_again(self):
        self.call("POST", "/fake/set", {"dropNext": 1})
        big = different(1) + bytes(400_000)
        with self.assertRaises((OSError, http.client.HTTPException)):
            self.send(big)
        self.assertEqual(self.call("GET", "/api/v1/photos")[1]["photos"], [])
        self.assertEqual(list((self.card / ".frame/tmp").iterdir()), [])
        self.assertEqual(self.send(big)[0], 201)

    def test_a_lost_answer_does_not_make_two_photos(self):
        self.call("POST", "/fake/set", {"loseAnswer": 1})
        with self.assertRaises((OSError, http.client.HTTPException)):
            self.send(GOOD)
        self.assertEqual(self.send(GOOD)[1]["duplicate"], True)

    def test_offline_and_back(self):
        self.call("POST", "/fake/set", {"offline": True})
        with self.assertRaises((OSError, http.client.HTTPException)):
            self.call("GET", "/api/v1/status")
        self.call("POST", "/fake/set", {"offline": False})
        self.assertEqual(self.call("GET", "/api/v1/status")[0], 200)

    def test_card_pulled_out(self):
        self.call("POST", "/fake/set", {"cardState": "missing"})
        self.assertEqual(self.code(self.send(GOOD)), (503, "card_missing"))
        card = self.call("GET", "/api/v1/status")[1]["card"]
        self.assertEqual((card["state"], card["totalBytes"]), ("missing", 0))

    def test_slow(self):
        self.call("POST", "/fake/set", {"bytesPerSecond": 200_000})
        begin = time.time()
        self.assertEqual(self.send(different(1) + bytes(60_000))[0], 201)
        self.assertGreater(time.time() - begin, 0.25)

    def test_the_page_opens(self):
        self.send(GOOD, sender="<script>")
        status, page = self.call("GET", "/fake", token=None)
        self.assertEqual(status, 200)
        self.assertIn(b"123456", page)


if __name__ == "__main__":
    unittest.main()
