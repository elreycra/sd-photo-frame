#!/usr/bin/env python3
"""Sends the same calls to the frame's real code and to the fake frame, and compares the answers.

The real code runs on this computer, with only the hardware pretended. From the top of the repo:

    make -C firmware/test build/frame_sim
    python3 app/fake-frame/compare.py firmware/test/build/frame_sim

It takes a few seconds. It covers joining, the mailbox, and what happens to waiting photos. The
other calls are covered by the firmware's own tests, which run test_fake_frame.py against it.
"""
import base64
import json
import os
import pathlib
import subprocess
import sys
import tempfile
import threading
import time
import urllib.error
import urllib.request
from concurrent.futures import ThreadPoolExecutor

HERE = pathlib.Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parent / "shared")]

import check_links  # noqa: E402
import fake_frame  # noqa: E402
import fake_mailbox  # noqa: E402
import seal  # noqa: E402
from test_fake_frame import GOOD, different  # noqa: E402

PASSWORD = "only for this test 1"
EXACT = ("code", "state", "hangs", "duplicate")     # compared by value, everything else by kind


def ask(method, url, body=None, token=None, **headers):
    headers["User-Agent"] = "SD-Photo-Frame/0 (compare)"
    if token:
        headers["Authorization"] = "Bearer " + token
    if isinstance(body, dict):
        body = json.dumps(body).encode()
    try:
        with urllib.request.urlopen(urllib.request.Request(url, body, headers, method=method), timeout=30) as a:
            status, data = a.status, a.read()
    except urllib.error.HTTPError as e:
        status, data = e.code, e.read()
    try:
        return status, json.loads(data)
    except ValueError:
        return status, "<bytes>" if data else None


def shape(value):
    if isinstance(value, dict):
        return {k: v if k in EXACT else shape(v) for k, v in sorted(value.items()) if k != "message"}
    if isinstance(value, list):
        return [shape(v) for v in value[:1]]
    return type(value).__name__


def play(frame, collect):
    """Goes through everything once. Gives a list of (what, answer...)."""
    seen = []
    server = fake_mailbox.start(0, PASSWORD)
    mailbox, url = server.mailbox, f"http://127.0.0.1:{server.server_address[1]}"
    mailbox.note = mailbox.log.append
    phone = {}

    def call(what, method, path, body=None, token="mine", **headers):
        answer = ask(method, f"{frame}/api/v1/{path}", body, phone.get("token") if token == "mine" else token, **headers)
        if what:
            seen.append((what, answer[0], shape(answer[1])))
        return answer[1]

    def set_up(what, url=url, password=PASSWORD):
        return call(what, "PUT", "mailbox", {"url": url, "password": password})

    def reset(what):
        answer = call(what, "POST", "invite/reset", {})
        phone["token"] = answer.get("token", phone["token"])

    def invite():
        return check_links.invite(call(None, "GET", "mailbox")["invite"], debug=True)

    def post(i, photo, key=None, **fields):
        item = seal.seal(key or base64.urlsafe_b64decode(i["key"] + "="), json.dumps(fields).encode(), photo)
        return ask("POST", f"{url}/v1/box/{i['box']}/items", item, i["token"])

    def photos():
        return call(None, "GET", "photos")["photos"]

    def settle(what):
        """Collects until nothing waits. The frame only removes a bad item when it fails twice."""
        waiting = lambda: sum(len(b["items"]) for b in mailbox.boxes.values())
        end = time.time() + 5
        while time.time() < end:
            collect()
            time.sleep(0.2)
            if not waiting():
                break
        seen.append((what, "waiting", waiting(), "photos", len(photos())))

    phone["token"] = call("join", "POST", "pair", {"code": "123456", "device": "compare"}, token=None)["token"]
    call("wrong digits", "POST", "pair", {"code": "999999"}, token=None)
    call("mailbox without a token", "GET", "mailbox", token=None)
    call("status", "GET", "status")
    call("settings", "GET", "settings")
    call("no mailbox yet", "GET", "mailbox")
    call("remove it all the same", "DELETE", "mailbox")

    for address in ("", "http://example.com", url + "/x", url + "?a=1"):
        set_up("address " + address.replace(url, "<mailbox>"), address)
    for password in ("", "short", "contraseña muy larga", " 1234567890123456", "12345678\t90123456", "not the password 1"):
        set_up("password " + repr(password), password=password)
    call("nothing to set up with", "PUT", "mailbox", {})
    set_up("nobody answers", "http://127.0.0.1:1")

    set_up("set up")
    first = invite()
    post(first, GOOD, sender="Ana", takenAt="2026-07-04T18:05:09Z", caption="Hola")
    settle("a photo arrives")
    p = photos()[0]
    seen.append(("what is kept of it", p["sender"], p["takenAt"], p["caption"], shape(p)))
    call("small picture", "GET", f"photos/{p['id']}?size=thumb")
    call("the same one at home", "POST", "photos", GOOD, **{"Content-Type": "image/jpeg"})
    post(first, GOOD)
    settle("the same one through the mailbox")
    post(first, GOOD, key=os.urandom(32))
    settle("one with a wrong key")
    call("mailbox works", "GET", "mailbox")
    call("status with a mailbox", "GET", "status")
    call("turn the frame", "PUT", "settings", {"hangs": "portrait"})
    seen.append(("the invite turned", invite()["hangs"]))
    set_up("same address again")
    seen.append(("old invites stay", {**invite(), "hangs": ""} == {**first, "hangs": ""}))

    mailbox.trouble["offline"] = True
    reset("new invite, but the mailbox is away")
    mailbox.trouble["offline"] = False
    mailbox.password = "another password 2"
    reset("new invite, but the password is another")
    mailbox.password = PASSWORD
    collect()       # the frame may have looked by itself while the mailbox was away
    time.sleep(0.5)
    call("nothing has changed", "GET", "status")
    post(first, different(1))
    old = phone["token"]
    reset("new invite")
    settle("nothing is lost")
    call("the other phones are out", "GET", "status", token=old)
    answer = post(first, GOOD)
    seen.append(("the old invite is blocked", answer[0], shape(answer[1])))
    for n in (2, 3):
        post(invite(), different(n))
        reset("new invite with a photo waiting")
    settle("nothing is lost at two resets")

    mailbox.boxes.clear()
    collect()
    time.sleep(0.5)
    call("the box is gone", "GET", "mailbox")
    set_up("set up after that")
    call("turn off", "DELETE", "mailbox")
    call("it is off", "GET", "mailbox")
    seen.append(("boxes left", len(mailbox.boxes)))
    return seen, {line for line in mailbox.log if "PROBLEM" in line}


def real(program, folder):
    card, memory = folder / "card", folder / "memory"
    card.mkdir()
    (card / ".this-is-a-test-card").touch()
    memory.write_text('wifi\t{"name":"%s","password":"correct horse"}\n' % base64.urlsafe_b64encode(b"Home").decode().rstrip("="))
    sim = subprocess.Popen([program, "--card", str(card), "--memory", str(memory), "--code", "123456"], stdout=subprocess.PIPE)
    try:
        port, control = map(int, sim.stdout.readline().split())
        remote = lambda what: ask("GET", f"http://127.0.0.1:{control}/{what}")[1]
        for _ in range(100):
            if remote("state")["screen"] == "add-phone":    # it shows the digits
                break
            time.sleep(0.1)
        return play(f"http://127.0.0.1:{port}", lambda: remote("collect"))
    finally:
        sim.kill()
        sim.wait()


def fake(folder):
    frame = fake_frame.Frame(folder / "card", code="123456")
    frame.note = lambda text: None
    server = fake_frame.Server(("127.0.0.1", 0), frame)
    threading.Thread(target=server.serve_forever, daemon=True).start()
    return play(f"http://127.0.0.1:{server.server_address[1]}", frame.away.check)


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    with tempfile.TemporaryDirectory() as d, ThreadPoolExecutor() as pool:
        for name in ("real", "fake"):
            (pathlib.Path(d) / name).mkdir()
        both = [pool.submit(real, os.path.abspath(sys.argv[1]), pathlib.Path(d) / "real"), pool.submit(fake, pathlib.Path(d) / "fake")]
        (frame, problems), (stand_in, _) = (b.result() for b in both)
    different_ones = [(a, b) for a, b in zip(frame, stand_in) if a != b]
    for a, b in different_ones:
        print(f"DIFFERENT: {a[0]}\n   frame {a[1:]}\n   fake  {b[1:]}")
    for line in problems:
        print("The frame did something wrong with the mailbox:", line)
    print(f"{len(frame) - len(different_ones)} of {len(frame)} answers are the same")
    sys.exit(bool(different_ones or problems or len(frame) != len(stand_in)))


if __name__ == "__main__":
    main()
