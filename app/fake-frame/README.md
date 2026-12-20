# Fake frame and fake mailbox

Stand-ins for the photo frame and the owner's mailbox that run on a computer, so the apps can be tried without hardware and without an account anywhere. They follow the [interfaces](../../docs/interfaces.md) and the exact fields in [home-api.md](../../docs/home-api.md). Needs only Python 3.9 or later.

```bash
python3 fake_frame.py
```

| From | Address |
|---|---|
| iPhone simulator | Found by itself, or type `127.0.0.1:8080` |
| Android emulator | Type `10.0.2.2:8080`. An emulator cannot see mDNS |
| Real phone on the same Wi-Fi | Start it with `--lan`. Found by itself |

It prints the 6 digits for joining. <http://127.0.0.1:8080/fake> shows the digits, the code to scan and the screen as the frame would fill it. It turns by itself when the app changes between landscape and portrait, and it has buttons to cause trouble: frame off, slow Wi-Fi, a dropped photo, a lost answer, a full or missing card, forgotten phones. The page opens only on the computer itself.

Photos land in `card/`, laid out like the real SD card. Copy photos or folders into it, then restart, to try a card that was filled on a computer. **Deleting a photo in the app deletes it there too**, so the fake frame refuses to start on a folder that already has files of its own.

## Sending from away

```bash
python3 fake_frame.py --mailbox
```

This also starts a fake mailbox on port 8090 and prints its address and password. Type both into the app, under *Sending from away* on the Frame screen. Then press *Frame off* on the fake frame's page: the app is now "away", and photos go to the mailbox. Press *Frame on*, and the frame collects them within 5 seconds.

<http://127.0.0.1:8090/fake> shows what is waiting and causes trouble: no internet, a full box, a dropped item, a lost answer, a hotel Wi-Fi that wants a login, 31 days later.

- The fake mailbox speaks plain HTTP. Only debug builds of the apps accept that, and only for `127.0.0.1` and `10.0.2.2`. So a real phone cannot use it. Use a real mailbox there.
- The fake frame also works with a real mailbox. Type its `https://` address into the app instead, or `http://127.0.0.1:8787` for the [real one running on your computer](../../mailbox/README.md#run-the-tests).
- It forgets everything when it stops. Then set it up again in the app with the same address, and old invites work again.

## For automatic tests

`--port 0 --no-announce --code 123456 --card <new folder>` picks a free port. The first line it prints is `Fake frame ready at http://127.0.0.1:<port>`. With `--mailbox 0 --mailbox-password "<16 characters or more>"` there is also a line `Fake mailbox ready at http://127.0.0.1:<port>, …`. `--check-every 0.5` makes the frame look into the mailbox twice a second.

| Call to the frame | Does |
|---|---|
| `GET /fake/state` | `hangs`, the digits, the link in the code to scan, `mailbox` with the invite, the photos, the log, the trouble that is switched on |
| `POST /fake/set` | Any of `{"offline":true, "bytesPerSecond":300000, "dropNext":1, "loseAnswer":1, "freeBytes":1000, "cardState":"missing", "forgetPhones":true}`. `"freeBytes":null` goes back to normal |
| `POST /fake/button` | Presses the button on the frame |
| `POST /fake/check` | Looks into the mailbox now. Answers when it is done: `{"collected":1,"state":"ok"}` |

| Call to the mailbox | Does |
|---|---|
| `GET /fake/state` | Number of boxes, items waiting, the log, the trouble that is switched on |
| `POST /fake/set` | Any of `{"offline":true, "bytesPerSecond":300000, "dropNext":1, "loseAnswer":1, "busy":1, "full":true, "wifiLogin":true, "days":31, "forgetBoxes":true, "password":"another one, 16 or more"}` |

**A test should fail when a log has a line with `PROBLEM`.** The fakes write it when an app makes a mistake that a real frame or mailbox would not notice: a picture that breaks section 2, an item that is not sealed, an IV that was used twice, a key in an address, a missing `User-Agent` of our own.

## Different from the real ones

- The frame refuses every picture that breaks section 2, and says why. A real one copes with more. `--lenient` only complains.
- It does not know how much memory or time a real frame needs.
- It looks into the mailbox every 5 seconds, not once a minute.
- The mailbox keeps everything in memory, and refuses what is not sealed. A real one takes any bytes.
- Its answers are the same as those of the frame's real code, running on a computer. `compare.py` checks that for joining and the mailbox, and the firmware's tests do it for the rest. Neither has been tried on a real frame.

## Parts

| File | What |
|---|---|
| `fake_frame.py` | The frame and its page |
| `collect.py` | The frame's side of the mailbox |
| `fake_mailbox.py` | The mailbox and its page. Also starts on its own |
| `seal.py` | Section 5, the encryption. Tested with all 32 [shared examples](../../docs/test-vectors/README.md) |
| `qr.py` | Draws the code to scan |
| `web.py` | What both servers share |
| `compare.py` | Sends the same calls to the fake frame and to the frame's real code. Its first lines say how to run it |

Tests: `python3 -m unittest` in this folder.

## Code from others

None. Everything here is ours and uses only what comes with Python. Two packages are used **if they happen to be installed**, and nothing is missing without them:

| Package | For | Licence |
|---|---|---|
| [Pillow](https://github.com/python-pillow/Pillow) | Small pictures | MIT-CMU |
| [cryptography](https://github.com/pyca/cryptography) | Faster opening of items | Apache 2.0 or BSD 3-Clause |
