"""Tests of the fake mailbox, and of the fake frame collecting from it."""
import base64
import http.client
import json
import pathlib
import secrets
import unittest
from urllib.parse import urlsplit

import fake_mailbox
import seal
import test_fake_frame
from test_fake_frame import GOOD, PROGRESSIVE, different

PASSWORD = "only for this test 1"
VECTORS = pathlib.Path(__file__).resolve().parents[2] / "docs/test-vectors/envelope.json"
unbase = lambda text: base64.urlsafe_b64decode(text + "=" * (-len(text) % 4))


class SealTest(unittest.TestCase):
    """The shared examples of section 5, with and without the `cryptography` package."""

    def setUp(self):
        self.fast = seal.AESGCM

    def tearDown(self):
        seal.AESGCM = self.fast

    def both(self):
        for name, way in {"package": self.fast, "our own": None}.items():
            if name == "our own" or way:
                seal.AESGCM = way
                yield name

    def test_shared_examples(self):
        d = json.loads(VECTORS.read_text())
        for way in self.both():
            self.assertEqual(len(d["cases"]), 32)
            for c in d["cases"]:
                with self.subTest(c["name"], way=way):
                    key, item = unbase(c["key"]), unbase(c["item"])
                    if c["expect"] != "ok":
                        with self.assertRaisesRegex(seal.CannotOpen, f"^{c['expect']}$"):
                            seal.open_item(key, item)
                        continue
                    self.assertEqual(seal.open_item(key, item), (c["meta"], unbase(d["photo"])))
                    self.assertEqual(seal.seal(key, c["json"].encode(), unbase(d["photo"]), unbase(c["iv"])), item)

    def test_all_lengths(self):
        key = secrets.token_bytes(32)
        for n in (0, 1, 15, 16, 17, 31, 32, 33, 1000):
            iv, plain = secrets.token_bytes(12), secrets.token_bytes(n)
            made = seal.slow_encrypt(key, iv, plain, b"\x01")
            self.assertEqual(seal.slow_decrypt(key, iv, made, b"\x01"), plain)
            if self.fast:
                self.assertEqual(made, self.fast(key).encrypt(iv, plain, b"\x01"))


class Away(test_fake_frame.FakeFrameTest):
    """A fake frame with a fake mailbox, and a sender with an invite."""

    def setUp(self):
        super().setUp()
        self.mailbox, self.url = self.new_mailbox()
        status, answer = self.set_up()
        self.assertEqual((status, set(answer)), (200, {"state", "url", "invite"}))
        self.frame.away.check()

    def new_mailbox(self, password=PASSWORD):
        server = fake_mailbox.start(0, password)
        server.mailbox.note = lambda text: server.mailbox.log.append(text)
        self.addCleanup(server.server_close)
        self.addCleanup(server.shutdown)
        return server.mailbox, f"http://127.0.0.1:{server.server_address[1]}"

    def set_up(self, url=None, password=PASSWORD):
        return self.call("PUT", "/api/v1/mailbox", {"url": url or self.url, "password": password})

    def invite(self):
        link = self.call("GET", "/api/v1/mailbox")[1]["invite"]
        front, _, rest = link.partition("#")
        return {"url": front.rstrip("/"), **dict(p.split("=", 1) for p in rest.split("&"))}

    def ask(self, method, path, token, body=None, url=None):
        c = http.client.HTTPConnection(urlsplit(url or self.url).netloc, timeout=5)
        try:
            c.request(method, path, body, {"User-Agent": "SD-Photo-Frame/0.1 (test)", **({"Authorization": "Bearer " + token} if token else {})})
            r = c.getresponse()
            data = r.read()
            return r.status, json.loads(data) if "json" in (r.getheader("Content-Type") or "") else data
        finally:
            c.close()

    def post(self, invite, photo=GOOD, **fields):
        item = seal.seal(unbase(invite["k"]), json.dumps(fields).encode(), photo)
        return self.ask("POST", f"/v1/box/{invite['b']}/items", invite["t"], item, invite["url"])

    def waiting(self):
        return sum(len(b["items"]) for b in self.mailbox.boxes.values())

    def photos(self):
        return self.call("GET", "/api/v1/photos")[1]["photos"]


# Only the helpers are wanted from there, not the tests once more.
for name in dir(Away):
    if name.startswith("test_"):
        setattr(Away, name, None)


class MailboxTest(Away):

    def test_from_away_to_the_card(self):
        status, answer = self.post(self.invite(), sender="Ana", takenAt="2026-07-04T18:05:09Z")
        self.assertEqual((status, list(answer)), (201, ["id"]))
        self.assertEqual(self.photos(), [])
        self.assertEqual(self.frame.away.check(), 1)
        p = self.photos()[0]
        self.assertEqual((p["sender"], p["takenAt"]), ("Ana", "2026-07-04T18:05:09Z"))
        self.assertEqual((self.card / p["album"] / p["name"]).read_bytes(), GOOD)
        self.assertEqual(self.waiting(), 0)

    def test_the_mailbox_cannot_see_the_photo(self):
        invite = self.invite()
        self.post(invite, sender="Ana")
        kept = b"".join(d for b in self.mailbox.boxes.values() for d, _ in b["items"].values())
        self.assertGreater(len(kept), len(GOOD))
        for secret in (GOOD[:24], GOOD[200:224], b"Ana", unbase(invite["k"])):
            self.assertNotIn(secret, kept)
        everything = repr(self.mailbox.__dict__)
        self.assertNotIn(invite["k"], everything)
        self.assertNotIn(invite["t"], everything)

    def test_over_both_ways_it_is_kept_once(self):
        self.send(GOOD)
        self.post(self.invite())
        self.frame.away.check()
        self.assertEqual((len(self.photos()), self.waiting()), (1, 0))

    def test_who_may_do_what(self):
        i, sender = self.invite(), self.invite()["t"]
        frame, items = self.frame.away.box["frame"], f"/v1/box/{self.invite()['b']}/items"
        hashes = json.dumps({"sender": "0" * 64, "frame": "1" * 64}).encode()
        for method, path, token, body in [
                ("GET", items, sender, None), ("DELETE", items + "/x", sender, None), ("POST", items, frame, b"\x01" * 40),
                ("POST", items, None, b"\x01" * 40), ("GET", items, None, None), ("PUT", f"/v1/box/{i['b']}/tokens", sender, hashes),
                ("PUT", f"/v1/box/{i['b']}/tokens", frame, hashes), ("DELETE", f"/v1/box/{i['b']}", frame, None)]:
            self.assertEqual(self.code(self.ask(method, path, token, body)), (401, "bad_token"), (method, path))
        self.assertEqual(self.code(self.ask("POST", "/v1/box/" + "x" * 24 + "/items", sender, b"\x01" * 40)), (401, "bad_token"))
        self.assertEqual(self.ask("GET", items, frame), (200, {"items": []}))

    def test_list_load_and_remove(self):
        i, frame = self.invite(), self.frame.away.box["frame"]
        ids = [self.post(i, different(n))[1]["id"] for n in range(3)]
        path = f"/v1/box/{i['b']}/items"
        listed = self.ask("GET", path, frame)[1]["items"]
        self.assertEqual([x["id"] for x in listed], ids)
        self.assertEqual(set(listed[0]), {"id", "bytes", "addedAt"})
        data = self.ask("GET", f"{path}/{ids[0]}", frame)[1]
        self.assertEqual(len(data), listed[0]["bytes"])
        self.assertEqual(seal.open_item(unbase(i["k"]), data)[1], different(0))
        for _ in range(2):      # also when it is gone already
            self.assertEqual(self.ask("DELETE", f"{path}/{ids[0]}", frame)[0], 204)
        self.assertEqual(self.code(self.ask("GET", f"{path}/{ids[0]}", frame)), (404, "not_found"))
        self.assertEqual(len(self.ask("GET", path, frame)[1]["items"]), 2)

    def test_limits(self):
        i = self.invite()
        path = f"/v1/box/{i['b']}/items"
        self.assertEqual(self.code(self.ask("POST", path, i["t"], b"\x01" * 5_000_001)), (413, "too_large"))
        self.assertEqual(self.ask("POST", path, i["t"], b"\x01" * 5_000_000)[0], 201)
        box = self.mailbox.boxes[i["b"]]
        box["items"] = {str(n): (b"", self.mailbox.now()) for n in range(1000)}
        self.assertEqual(self.code(self.post(i)), (507, "box_full"))
        self.mailbox.trouble["days"] = 31
        self.assertEqual(self.post(i)[0], 201)
        self.assertEqual(self.waiting(), 1)

    def test_more_than_one_page(self):
        i = self.invite()
        for n in range(103):
            self.post(i, different(n))
        self.assertEqual(self.frame.away.check(), 103)
        self.assertEqual(self.waiting(), 0)

    def test_mistakes_of_an_app_are_noticed(self):
        i = self.invite()
        path = f"/v1/box/{i['b']}/items"
        self.assertEqual(self.code(self.ask("POST", path, i["t"], GOOD)), (400, "bad_request"))
        self.assertEqual(self.code(self.ask("POST", path, i["t"])), (400, "bad_request"))
        self.assertEqual(self.code(self.ask("POST", path + "?k=" + i["k"], i["t"], b"\x01" * 40)), (400, "bad_request"))
        key, iv = unbase(i["k"]), bytes(12)
        one, two = (seal.seal(key, b"{}", different(n), iv) for n in (1, 2))
        self.assertEqual(self.ask("POST", path, i["t"], one)[0], 201)
        self.assertEqual(self.ask("POST", path, i["t"], one)[0], 201)      # the very same bytes do no harm
        self.assertEqual(self.code(self.ask("POST", path, i["t"], two)), (400, "bad_request"))

    def test_setting_up(self):
        answer = self.call("GET", "/api/v1/mailbox")[1]
        self.assertEqual(set(answer), {"state", "url", "invite", "lastCheck"})
        self.assertNotIn(PASSWORD, json.dumps([answer, self.call("GET", "/api/v1/status")[1], self.call("GET", "/api/v1/settings")[1]]))
        self.assertRegex(answer["invite"], r"^http://127\.0\.0\.1:\d+/#b=[\w-]{22,}&t=[\w-]{22,}&k=[\w-]{43}&d=1280x800$")
        self.assertEqual(self.call("GET", "/api/v1/status")[1]["mailbox"], {"state": "ok"})
        self.call("PUT", "/api/v1/settings", {"hangs": "portrait"})
        self.assertEqual(self.invite()["d"], "800x1280")

    def test_setting_up_goes_wrong(self):
        before = self.invite()
        self.assertEqual(self.code(self.set_up(password="not the password")), (403, "mailbox_password"))
        self.assertEqual(self.code(self.set_up("http://127.0.0.1:1")), (502, "mailbox_unreachable"))
        for url in ("", "mailbox", "http://example.com", self.url + "/", self.url + "/x", "https://a:b@example.com", None):
            self.assertEqual(self.code(self.call("PUT", "/api/v1/mailbox", {"url": url, "password": PASSWORD})), (400, "bad_request"), url)
        self.assertEqual(self.code(self.set_up(password="short")), (403, "mailbox_password"))
        for password in ("", " sixteen letters and a space", "contraseña muy larga", None):
            self.assertEqual(self.code(self.call("PUT", "/api/v1/mailbox", {"url": self.url, "password": password})), (400, "bad_request"), password)
        self.assertEqual(self.invite(), before)
        self.assertEqual(self.post(before)[0], 201)

    def test_same_address_again_keeps_the_invites(self):
        before = self.invite()
        self.mailbox.boxes.clear()      # the mailbox was emptied or installed again
        self.assertEqual(self.post(before)[0], 401)
        self.frame.away.check()
        self.assertEqual(self.call("GET", "/api/v1/status")[1]["mailbox"], {"state": "wrong_password"})
        self.mailbox.password = "another password 2"
        self.assertEqual(self.set_up(password="another password 2")[0], 200)
        self.assertEqual(self.invite(), before)
        self.assertEqual(self.post(before)[0], 201)

    def test_another_address_empties_the_old_one(self):
        old = self.invite()
        self.post(old)
        other, url = self.new_mailbox()
        self.assertEqual(self.set_up(url)[0], 200)
        self.assertEqual((len(self.photos()), len(self.mailbox.boxes), len(other.boxes)), (1, 0, 1))
        self.assertNotEqual(self.invite()["k"], old["k"])

    def test_a_new_invite_blocks_the_old_one(self):
        old = self.invite()
        self.post(old)
        self.token = self.call("POST", "/api/v1/invite/reset", {})[1]["token"]
        self.assertEqual(len(self.photos()), 1)     # what was waiting is not lost
        self.assertEqual(self.code(self.post(old)), (401, "bad_token"))
        new = self.invite()
        self.assertEqual(new["b"], old["b"])
        self.assertEqual(self.post(new, different(1))[0], 201)
        self.assertEqual(self.frame.away.check(), 1)

    def test_no_new_invite_without_the_mailbox(self):
        old = self.invite()
        self.mailbox.trouble["offline"] = True
        self.assertEqual(self.code(self.call("POST", "/api/v1/invite/reset", {})), (502, "mailbox_unreachable"))
        self.mailbox.trouble["offline"] = False
        self.mailbox.password = "another password 2"
        self.assertEqual(self.code(self.call("POST", "/api/v1/invite/reset", {})), (403, "mailbox_password"))
        self.assertEqual(self.invite(), old)        # and this phone is still joined
        self.assertEqual(self.post(old)[0], 201)

    def test_turning_off(self):
        old = self.invite()
        self.assertEqual(self.call("DELETE", "/api/v1/mailbox")[0], 204)
        self.assertEqual(self.call("GET", "/api/v1/mailbox"), (200, {"state": "off"}))
        self.assertEqual(self.post(old)[0], 401)
        self.assertNotIn(PASSWORD, self.frame.memory.read_text())
        self.set_up()
        self.mailbox.trouble["offline"] = True
        self.assertEqual(self.call("DELETE", "/api/v1/mailbox")[0], 204)
        self.assertEqual(self.call("GET", "/api/v1/status")[1]["mailbox"], {"state": "off"})

    def test_only_removed_once_it_is_on_the_card(self):
        self.post(self.invite())
        self.frame.trouble["freeBytes"] = 10
        self.frame.away.check()
        self.assertEqual((self.waiting(), self.frame.away.state), (1, "ok"))
        self.frame.trouble["freeBytes"], self.frame.card_state = None, "missing"
        self.frame.away.check()
        self.assertEqual(self.waiting(), 1)
        self.frame.card_state = "ok"
        self.assertEqual(self.frame.away.check(), 1)
        self.assertEqual(self.waiting(), 0)

    def test_what_nobody_can_use_is_removed(self):
        i = self.invite()
        self.post({**i, "k": secrets.token_urlsafe(32)})
        self.post(i, PROGRESSIVE)
        self.post(i)
        self.assertEqual(self.frame.away.check(), 1)
        self.assertEqual(self.waiting(), 0)

    def test_trouble_on_the_way(self):
        i = self.invite()
        self.mailbox.trouble["loseAnswer"] = 1
        with self.assertRaises((http.client.HTTPException, OSError)):
            self.post(i)
        self.assertEqual(self.post(i)[0], 201)
        self.mailbox.trouble["dropNext"] = 1
        with self.assertRaises((http.client.HTTPException, OSError)):
            self.post(i, GOOD + bytes(400_000))
        self.assertEqual((self.waiting(), self.frame.away.check(), len(self.photos())), (2, 2, 1))
        self.mailbox.trouble["busy"] = 1
        self.assertEqual(self.code(self.post(i)), (503, "try_later"))
        self.mailbox.trouble["wifiLogin"] = True
        status, answer = self.post(i)
        self.assertEqual((status, type(answer)), (200, bytes))      # 200 and a page, so not sent
        self.mailbox.trouble.update(wifiLogin=False, offline=True)
        self.frame.away.check()
        self.assertEqual(self.frame.away.state, "unreachable")

    def test_it_is_remembered_but_never_on_the_card(self):
        before = self.invite()
        self.stop()
        self.start()
        self.assertEqual(self.invite(), before)
        secret = self.frame.away.box
        for path in self.card.rglob("*"):
            if path.is_file():
                for k in ("password", "sender", "frame", "key"):
                    self.assertNotIn(secret[k].encode(), path.read_bytes())

    def test_a_body_nobody_wants(self):
        """On one connection that stays open, what is not read would count as the next call."""
        for port, paths in [(self.server.server_address[1], ("/fake/check", "/fake/button", "/api/v1/invite/reset")),
                            (urlsplit(self.url).port, ("/nothing/here",))]:
            c = http.client.HTTPConnection("127.0.0.1", port, timeout=5)
            self.addCleanup(c.close)
            for path in paths:
                for _ in range(2):
                    c.request("POST", path, b'{"some": "body"}', {"Authorization": "Bearer " + self.token})
                    r = c.getresponse()
                    r.read()
                    self.assertIn(r.status, (200, 401, 404), path)

    def test_the_pages(self):
        status, page = self.ask("GET", "/", None)
        self.assertEqual(status, 200)
        self.assertIn(b'"photoframe://join#u="+encodeURIComponent', page)
        self.assertEqual(self.ask("GET", "/fake", None)[0], 200)
        self.assertEqual(self.ask("POST", "/fake/set", None, b'{"full":true}')[0], 200)
        self.assertEqual(self.code(self.post(self.invite())), (507, "box_full"))
        self.assertEqual(self.ask("POST", "/fake/set", None, b'{"nonsense":1}')[0], 400)


del Away, test_fake_frame       # so that unittest does not run those again


if __name__ == "__main__":
    unittest.main()
