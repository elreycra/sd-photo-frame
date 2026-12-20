# Fake frame

A stand-in for the photo frame that runs on a computer, so the apps can be tried without hardware. It follows sections 1 to 3 of the [interfaces](../../docs/interfaces.md) and the exact fields in [home-api.md](../../docs/home-api.md). Needs only Python 3.9 or later.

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

## For automatic tests

`--port 0 --no-announce --code 123456 --card <new folder>` picks a free port. The first line it prints is `Fake frame ready at http://127.0.0.1:<port>`.

| Call | Does |
|---|---|
| `GET /fake/state` | `hangs`, the digits, the link in the code to scan, the photos, the log, the trouble that is switched on |
| `POST /fake/set` | Any of `{"offline":true, "bytesPerSecond":300000, "dropNext":1, "loseAnswer":1, "freeBytes":1000, "cardState":"missing", "forgetPhones":true}`. `"freeBytes":null` goes back to normal |
| `POST /fake/button` | Presses the button on the frame |

## Different from a real frame

- It refuses every picture that breaks section 2, and says why. A real frame copes with more. `--lenient` only complains.
- It does not know how much memory or time a real frame needs.
- It has never been compared with the real firmware, because that does not exist yet.

Tests: `python3 -m unittest` in this folder.
