# Firmware

**Goal:** the code that runs on the frame, written with ESP-IDF in C.

**State on 2026-12-20:** step 1 is done and tested on a computer only. The program for the frame builds, but **nothing has run on a real board**. [What to try first when the unit arrives](docs/first-board.md).

## Run the tests

```
make -C firmware/test
```

Takes about half a minute. It needs a Mac with a C compiler, libjpeg-turbo and OpenSSL 3, and installs nothing. If a library is missing it says which. One part also needs [ESP-IDF](#install-esp-idf) and is skipped without it. Not tried on Linux, and the large photo test uses memory functions that only a Mac has.

| Part | What is tested |
|---|---|
| Encryption | All [shared test vectors](../docs/test-vectors/README.md) |
| Library | Scanning, skipped files, names, duplicates, a full card, broken `library.json`, a card that is pulled out |
| Power cuts | The power goes after every single write to a card in memory. Once with a simple model of a FAT card, and once with the FAT code the frame really uses, taken from ESP-IDF |
| Decoder | Size, place, colours and direction for all 8 EXIF values, 4 panel directions and both ways to hang the frame. The place is checked with the app's own examples |
| Turning the frame | Landscape and portrait are swapped at every possible moment of a slideshow, also in the middle of decoding. Touch turns with the picture |
| Settings | The power goes at every write while a setting is saved, with the storage code of ESP-IDF |
| Card and Wi-Fi together | Wi-Fi survives an empty slot, a card that does not mount or hangs, a card pulled out at any moment, and reading at the same time. With ESP-IDF's own card driver, on a pretend controller, for the Guition unit and the backup board |
| Damaged input | 78,000 broken photos and texts, with memory checks on |
| Large photos | Memory for photos up to 48 megapixels, and a library of 20,000 photos |

## Where things are

| Folder | What |
|---|---|
| `boards/` | One file per board with its pins and screen settings. The Guition JC8012P4A1 is the default, `idf.py menuconfig` has the choice |
| `main/` | Start-up program. For now it reports on card, time and memory, and runs the slideshow without a screen |
| `components/photo_core/` | Library, encryption, decoder, slideshow and settings. Plain C, the same on frame and computer |
| `components/photo_core/port_esp/`, `port_host/` | The few parts that differ: files, cryptography and storage on the chip |
| `test/` | The tests |
| `docs/` | [Large photos](docs/large-photos.md), [library and `library.json`](docs/library.md), [slideshow and turning](docs/slideshow.md), [Wi-Fi and the card](docs/wifi-and-card.md), [first board](docs/first-board.md), the Guition unit's [three versions](docs/guition-versions.md) and [touch](docs/guition-touch.md), [backup parts](docs/backup-board.md) |

## Build for the frame

Built on 2026-12-20 with **ESP-IDF v6.0.3**, without warnings, for the three versions of the Guition unit and for both Waveshare boards. Not run on a board. Do not use an older 6.0 release: 6.0.3 fixes holes in the FAT code that a damaged or hostile card could use.

ESP-IDF cannot build this in a folder with a space in its path. If the repo is in one, copy `firmware/` somewhere else first.

Load ESP-IDF once in every new terminal:

```
. ~/esp/esp-idf-v6.0.3/export.sh
```

The Guition unit comes in three versions, and each needs its own program. [Find out which one you have](docs/guition-versions.md) first.

For V3, with a chip of revision 3.0 or newer:

```
idf.py set-target esp32p4
idf.py build flash monitor
```

For V2, with an older chip such as 1.3:

```
idf.py -B build-rev1 -DSDKCONFIG=build-rev1/sdkconfig -DSDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.rev1" set-target esp32p4
idf.py -B build-rev1 -DSDKCONFIG=build-rev1/sdkconfig -DSDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.rev1" build flash monitor
```

For the first version, do the same with `build-first` instead of `build-rev1`, and with `sdkconfig.first` added: `"sdkconfig.defaults;sdkconfig.rev1;sdkconfig.first"`.

A second version of the program needs its own `-B` folder and `-DSDKCONFIG`, as above. Otherwise it keeps the settings of the first.

| | Size | Room |
|---|---|---|
| Bootloader | 24 KB | 56 KB |
| Program so far | 0.5 MB | 6 MB, two slots |
| All of it | 12.1 MB | 16 MB on the Guition unit |

### Install ESP-IDF

```
git clone -b v6.0.3 --depth 1 --recursive --shallow-submodules https://github.com/espressif/esp-idf.git ~/esp/esp-idf-v6.0.3
cd ~/esp/esp-idf-v6.0.3
./install.sh esp32p4,esp32c6
python3 tools/idf_tools.py install cmake ninja
```

It takes 4.4 GB and needs no administrator password. If it stops with `CERTIFICATE_VERIFY_FAILED` on a Mac, run `export SSL_CERT_FILE=/etc/ssl/cert.pem` first and start again.

To remove it, delete `~/esp/esp-idf-v6.0.3`, `~/.espressif` and `~/Library/Caches/Espressif`. The shell profile is not changed.

## Order of work

1. ~~Project structure, photo library and card logic, encryption, tests that run on a computer.~~ Done, see above.
2. **M1, needs a board:** screen on, card read, slideshow.
3. **M2:** Wi-Fi setup, the API in section 3 of the [interfaces](../docs/interfaces.md), and the small page at `/` that says which app to get. The frame does not serve an app. `GET /api/v1/status` needs `display`, with the screen size and whether the frame hangs landscape or portrait. Every field is in [home-api.md](../docs/home-api.md). For `hangs` call `pf_slideshow_hang()` and wake up the slideshow. Check every field of a `PUT` before saving the first one, because a wrong value must change nothing.
   - **Wi-Fi and the card share one controller**, and ESP-IDF v6.0.3 crashes when the card is missing. The card code works around it, but M2 has to follow the [rules](docs/wifi-and-card.md#rules-for-m2). Wi-Fi must survive all four: starting without a card, starting with a card that does not mount, taking the card out and putting it back while Wi-Fi is sending, and reading photos while Wi-Fi is receiving.
   - **Time zones:** the app sends a name such as `Europe/Madrid`. The chip's clock needs the rule behind it, so the firmware carries a table from names to rules. An unknown name gives `bad_request`. Countries change their rules, so refresh the table with each release.
4. **M3:** collecting photos from the mailbox.
5. Updates with automatic return to the old version if the new one fails.

## Things to get right

- Memory is the limit, 32 MB in total. Scanning, decoding a progressive photo and opening a mailbox item must not happen at the same time, see [the memory plan](docs/large-photos.md#memory-plan-for-the-frame).
- Keep the next photo ready before it is needed.
- The Wi-Fi password and mailbox key live on the chip, never on the card.
- Treat every file on the card and everything from the network as possibly broken or hostile.
- Pins and screen settings live in one file per board. Our own board does not have one yet, its pins are in [hardware/pinmap.md](../hardware/pinmap.md).
- An update must be made for exactly this board and version. A wrong one can start and still show a bad picture, see [the versions](docs/guition-versions.md#can-the-frame-find-out-by-itself).
- Touch must never be the only way to do something, see [why](docs/guition-touch.md#may-we-ship-that-data).
- Landscape or portrait can change at any moment. Follow the [rules for turning](docs/slideshow.md#rules) for everything that is drawn, touched or kept.
- `pf_place()` and the app's preview follow the same rule. Change both or neither.
- The card is never formatted unless the owner asked. `format_if_mount_failed` stays false.

## Done when

- Tests that run on a computer pass, including the shared encryption test vectors
- M1 to M3 in the plan are shown working on a real board
- 100 power cuts while saving cause no damaged photos
