#!/usr/bin/env python3
"""Tries the file that people install, in an emulator against the fake frame.

The other tests run the debug version. This one is made smaller by Android's tools, which can
break things that work there, such as reading what the frame answers. test.sh starts this:

    python3 release_test.py <adb> <emulator> <port of the fake frame> <port of the fake mailbox> <apk>

It works from outside, like a finger on the screen, and needs only Python. The app is removed
from the emulator first, so that it starts like on a new phone.
"""
import html
import json
import pathlib
import re
import subprocess
import sys
import time
import urllib.request

adb, serial, frame_port, mailbox_port, apk = sys.argv[1:]
APP = "io.github.elreycra.sdphotoframe"
PICTURE = "photoframe-release-test.png"
shared = pathlib.Path(__file__).resolve().parent.parent / "shared"


def run(*args):
    return subprocess.run([adb, "-s", serial, *args], capture_output=True).stdout.decode(errors="replace")


def shell(*args):
    return run("shell", *args)


def fake(port, path="state", body=None):
    request = urllib.request.Request(f"http://127.0.0.1:{port}/fake/{path}", body and json.dumps(body).encode(), {"Content-Type": "application/json"})
    with urllib.request.urlopen(request, timeout=20) as answer:
        return json.load(answer)


# --- The screen ---

def words():
    """Every text on the screen and the middle of it."""
    found = []
    for node in re.findall(r"<node [^>]*>", run("exec-out", "uiautomator", "dump", "/dev/tty")):
        get = lambda name: html.unescape(re.search(rf' {name}="([^"]*)"', node).group(1))
        left, top, right, bottom = map(int, re.findall(r"\d+", get("bounds")))
        found += [(text, (left + right) // 2, (top + bottom) // 2) for text in (get("text"), get("content-desc")) if text]
    return found


def find(wanted, seconds=40, scroll=False):
    """Waits for a text. One that is exactly the same comes before one that only contains it."""
    end = time.time() + seconds
    while True:
        now = words()
        for same in (lambda t: t == wanted, lambda t: wanted in t):
            for text, x, y in now:
                if same(text):
                    return x, y
        if time.time() > end:
            sys.exit(f'FAILED: "{wanted}" is not on the screen. There is: {[t for t, _, _ in now]}')
        if scroll:
            shell("input", "swipe", "540", "1700", "540", "900", "300")
        time.sleep(0.3)


def tap(wanted, **more):
    x, y = find(wanted, **more)
    shell("input", "tap", str(x), str(y))
    time.sleep(0.4)


def type_in(text):
    shell("input", "text", text.replace(" ", "%s"))


def start(*more):
    shell("am", "start", "-W", "-n", f"{APP}/com.example.photoframe.MainActivity", *more)


def open_link(link):
    shell(f"am start -a android.intent.action.VIEW -d '{link}' {APP}")


def restart():
    shell("am", "force-stop", APP)
    assert not shell("pidof", APP).strip(), "the app is still running"
    start()


def check(what, right):
    if not right:
        sys.exit(f"FAILED: {what}")


def done(text):
    print(f"   ok: {text}", flush=True)


# --- What a person does ---

def join():
    run("uninstall", APP)
    check("it can be installed", "Success" in run("install", apk))
    check("this is the file for people, not the debug version", "DEBUGGABLE" not in re.search(r"flags=\[.*", shell("dumpsys", "package", APP)).group())
    run("logcat", "-c")
    start()
    tap("Look for my frame")
    tap("Type an address")
    find("Type the address of your frame")
    type_in(f"10.0.2.2:{frame_port}")
    tap("Continue")
    find("Type the 6 digits on your frame")
    right = fake(frame_port)["code"]
    type_in("111111" if right == "000000" else "000000")
    find("Those are not the digits on the frame")
    type_in(right)
    find("Landscape, chosen")
    tap("Continue")
    find("You're connected to")
    done("installed, started and joined. Wrong digits were explained")


def send():
    before = len(fake(frame_port)["photos"])
    shell("screencap", "-p", f"/sdcard/Pictures/{PICTURE}")
    shell("content", "call", "--uri", "content://media", "--method", "scan_volume", "--arg", "external_primary")
    row = re.search(r"_id=(\d+)", shell(f"content query --uri content://media/external/images/media --projection _id --where \"_display_name='{PICTURE}'\""))
    check("the picture is in the library of the emulator", row)
    picture = f"content://media/external/images/media/{row.group(1)}"
    # Shared from another app. The address comes twice, because this tool only hands over the rights for -d.
    start("-a", "android.intent.action.SEND", "-t", "image/png", "-d", picture, "--eu", "android.intent.extra.STREAM", picture, "--grant-read-uri-permission")
    find("Tap a photo to change it")
    tap("Send")
    if int(shell("getprop", "ro.build.version.sdk")) >= 33:
        tap("t allow")      # no to Android's question about notes. The photo goes out all the same
    find("On the frame")
    check("the photo is on the card of the frame", len(fake(frame_port)["photos"]) == before + 1)
    done("sent a photo, and it is on the card of the fake frame")


def look():
    tap("Done")
    find("Your frame is ready")
    tap("Photos on the frame")
    find("free on the card")
    find("Photo 1")
    tap("Settings")
    find("Name of the frame")
    changes = sum("Settings changed" in line for line in fake(frame_port)["log"])
    tap("In order", scroll=True)
    end = time.time() + 15
    while sum("Settings changed" in line for line in fake(frame_port)["log"]) == changes:
        check("a changed setting reaches the frame", time.time() < end)
        time.sleep(0.3)
    tap("Shuffled")
    tap("Back")
    done("read the photos, how full the card is, and the settings, and changed one")


def no_plain_http():
    tap("Sending from away", scroll=True)
    tap("Connect my mailbox")
    tap("Address")
    type_in(f"http://10.0.2.2:{mailbox_port}")
    shell("input", "keyevent", "KEYCODE_ENTER")
    type_in("only for these tests")
    shell("input", "keyevent", "KEYCODE_BACK")      # the keyboard
    tap("Connect")
    find("That does not look like a mailbox address.")
    check("the mailbox was not asked", fake(mailbox_port)["boxes"] == 0)
    done("refused the address of the fake mailbox, which is not https")


def invite():
    """One from app/shared/invites.json, as the button on a mailbox page would open it."""
    good = json.loads((shared / "invites.json").read_text())["invites"]["good"]
    one = next(i for i in good if i["link"].startswith("https://") and not i.get("debugOnly"))
    link = f"photoframe://join#u={one['mailbox'].removeprefix('https://')}&{one['link'].split('#')[1]}"
    open_link(link)
    find("Send to the other frame instead?")
    tap("Keep this one")
    restart()
    find("Your frame is ready")
    done("asked before using an invite for another frame, kept this one, and still knows it after a restart")
    open_link(link)
    tap("Use the other frame")
    find("You're connected.")
    restart()
    find("You can send photos from here")
    done("used the invite when told to, and still knows it after a restart")
    return one["key"], one["token"]


def logs(secrets):
    log = run("logcat", "-d", "-b", "all")
    bad = [line for line in log.splitlines() if re.search(rf"FATAL EXCEPTION|Process: {APP}|ANR in {APP}", line)]
    check("the app crashed:\n" + "\n".join(bad[:10]), not bad)
    check("a key or token is in the log", not any(s in log for s in secrets))
    wrong = [line for port in (frame_port, mailbox_port) for line in fake(port)["log"] if "PROBLEM" in line]
    check("\n".join(wrong), not wrong)
    done("no crash, no key in the log, and the fake frame found no mistake")


began = time.time()
try:
    join()
    send()
    look()
    no_plain_http()
    logs(invite())
finally:
    shell("rm", "-f", f"/sdcard/Pictures/{PICTURE}")
    run("uninstall", APP)
print(f"The file to install works in the emulator. {time.time() - began:.0f} seconds")
