# Firmware

**Goal:** the code that runs on the frame, written with ESP-IDF in C.

**State on 2026-12-20:** step 1 is done and tested on a computer only. **Nothing has run on a real board, and the project has not been built with ESP-IDF yet.** [What to try first when the board arrives](docs/first-board.md).

## Run the tests

```
make -C firmware/test
```

Takes about 10 seconds. It needs a Mac with a C compiler, libjpeg-turbo and OpenSSL 3, and installs nothing. If a library is missing it says which. Not tried on Linux, and the large photo test uses memory functions that only a Mac has.

| Part | What is tested |
|---|---|
| Encryption | All [shared test vectors](../docs/test-vectors/README.md) |
| Library | Scanning, skipped files, names, duplicates, a full card, broken `library.json`, a card that is pulled out |
| Power cuts | The power goes after every single write to a pretend FAT card |
| Decoder | Size, place, colours and direction for all 8 EXIF values, 4 panel directions and both ways to hang the frame. The place is checked with the app's own examples |
| Damaged input | 78,000 broken photos and texts, with memory checks on |
| Large photos | Memory for photos up to 48 megapixels, and a library of 20,000 photos |

## Where things are

| Folder | What |
|---|---|
| `boards/` | One file per board with its pins and screen settings. The prototype is the default, `idf.py menuconfig` has the choice |
| `main/` | Start-up program. For now it reports on card, time and memory |
| `components/photo_core/` | Library, encryption and decoder. Plain C, the same on frame and computer |
| `components/photo_core/port_esp/`, `port_host/` | The few parts that differ: files and cryptography |
| `test/` | The tests |
| `docs/` | [Large photos](docs/large-photos.md), [library and `library.json`](docs/library.md), [first board](docs/first-board.md) |

## Build for the frame

Not tried yet. Needs ESP-IDF 5.5.5 or newer. The names used were checked against 6.0.2.

```
cd firmware
idf.py set-target esp32p4
idf.py build flash monitor
```

For a chip below revision 3.0, add this to both `idf.py` commands, right after `idf.py`:

```
-B build-rev1 -DSDKCONFIG=build-rev1/sdkconfig -DSDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.rev1"
```

## Order of work

1. ~~Project structure, photo library and card logic, encryption, tests that run on a computer.~~ Done, see above.
2. **M1, needs a board:** screen on, card read, slideshow.
3. **M2:** Wi-Fi setup, the API in section 3 of the [interfaces](../docs/interfaces.md), and the small page at `/` that says which app to get. The frame does not serve an app. `GET /api/v1/status` needs `display`, with the screen size and whether the frame hangs landscape or portrait. Every field is in [home-api.md](../docs/home-api.md).
   - **Time zones:** the app sends a name such as `Europe/Madrid`. The chip's clock needs the rule behind it, so the firmware carries a table from names to rules. An unknown name gives `bad_request`. Countries change their rules, so refresh the table with each release.
4. **M3:** collecting photos from the mailbox.
5. Updates with automatic return to the old version if the new one fails.

## Things to get right

- Memory is the limit, 32 MB in total. Scanning, decoding a progressive photo and opening a mailbox item must not happen at the same time, see [the memory plan](docs/large-photos.md#memory-plan-for-the-frame).
- Keep the next photo ready before it is needed.
- The Wi-Fi password and mailbox key live on the chip, never on the card.
- Treat every file on the card and everything from the network as possibly broken or hostile.
- Pins and screen settings live in one file per board. Our own board does not have one yet, its pins are in [hardware/pinmap.md](../hardware/pinmap.md). It has 16 MB of flash, so the 32 MB in `sdkconfig.defaults` has to move there too.
- `pf_place()` and the app's preview follow the same rule. Change both or neither.
- The card is never formatted unless the owner asked. `format_if_mount_failed` stays false.

## Done when

- Tests that run on a computer pass, including the shared encryption test vectors
- M1 to M3 in the plan are shown working on a real board
- 100 power cuts while saving cause no damaged photos
