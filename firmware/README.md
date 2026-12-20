# Firmware

**Goal:** the program that runs on the frame, written with ESP-IDF in C.

**State on 2026-12-20, version 0.9.0:** everything in version 1 is written and builds for the Waveshare [ESP32-P4-WIFI6 with the 10.1-DSI-TOUCH-A screen](../docs/decisions/0008-waveshare-parts-and-version-1.md). It is tested on a computer only. **Nothing has run on a real board.** If you have one, follow [the first board](docs/first-board.md). It becomes 1.0.0 when someone has done that.

The board has **a microphone** soldered on. This program never starts it.

## What it does

- Shows the photos of a memory card, in landscape or portrait. Swipe for the next or the last one, touch for the menu.
- Sets itself up on its own touch screen: Wi-Fi, adding a phone, preparing a card. [Pictures of every screen](docs/screens).
- Takes photos from the app at home, with every call in [home-api.md](../docs/home-api.md), as `http://photoframe.local`.
- Collects photos from your own mailbox, sections 4 and 5 of the [interfaces](../docs/interfaces.md).
- Goes dark at night and sets the brightness, by the clock of your time zone.
- Installs a new version from the card, and goes back to the old one if the new one does not run. Copy `photoframe-chip-v1-update.bin` and `photoframe-chip-v3-update.bin` to the top folder of the card. The frame finds the right one and asks first. Updates over Wi-Fi do not exist yet.

## Run the tests

```
make -C firmware/test          everything, about five minutes
make -C firmware/test quick    half a minute, for while you work
make -C firmware/test frame    the whole frame with its screens, web server and mailbox
make -C firmware/test screens  draws docs/screens again
```

They need a Mac with a C compiler, libjpeg-turbo and OpenSSL 3, and install nothing. If a library is missing the tests say which. The whole frame also needs Python 3 with the package `cryptography`, and Node for one of its tests. Some parts need [ESP-IDF](#install-esp-idf) and are skipped without it. Not tried on Linux, and the large photo test uses memory functions that only a Mac has.

| Part | What is tested |
|---|---|
| The whole frame | The real code with only the hardware pretended. The app's own tests for the [fake frame](../app/fake-frame) run against it, and tests that press the buttons on the screen: setting up, wrong passwords, wrong cards, erasing, a card that is pulled out at any time, the night, updates, the mailbox |
| Screens | Every screen in both directions, with the longest and strangest names: no text too long, nothing on top of something else, every button large enough |
| Encryption | All [shared test vectors](../docs/test-vectors/README.md) |
| Library | Scanning, skipped files, names, duplicates, deleting, a full card, broken `library.json`, changes during a scan |
| Power cuts | The power goes after every single write to a card in memory. Once with a simple model of a FAT card, and once with the FAT code the frame really uses, taken from ESP-IDF |
| Decoder | Size, place, colours and direction for all 8 EXIF values, 4 panel directions and both ways to hang the frame. The place is checked with the app's own examples |
| Turning the frame | Landscape and portrait are swapped at every possible moment of a slideshow, also in the middle of decoding. Touch turns with the picture |
| Settings | The power goes at every write while a setting is saved, with the storage code of ESP-IDF |
| Card and Wi-Fi together | Wi-Fi survives an empty slot, a card that does not mount or hangs, erasing, a card pulled out at any moment, and reading at the same time. With ESP-IDF's own card driver, on a pretend controller |
| Damaged input | 78,000 broken photos and texts, and thousands of broken requests, settings, mailbox answers and update files, with memory checks on |
| Tables | Every time zone until 2036 and 354 codes to scan, compared with Python |
| Large photos | Memory for photos up to 48 megapixels, and a library of 20,000 photos |

Not covered by any test, because only a board can: the files in `main/` except `card.c`, and the chip's encryption in `pf_crypto_psa.c`.

Where the frame has to differ from the fake frame, `test/frame/test_frame.py` has its own version of the app's test and says why. The main one: the fake frame refuses photos that break section 2 of the interfaces, to find mistakes in the apps. The frame shows what it can.

## Where things are

| Folder | What |
|---|---|
| `main/` | What touches the hardware: screen, touch, card, Wi-Fi, updates |
| `boards/` | The pins and screen numbers of the board, each with its source |
| `components/frame/` | The frame itself: screens, web server, settings, clock, mailbox, updates. Plain C, the same on frame and computer. Start reading at `include/pf_frame.h` |
| `components/photo_core/` | Library, encryption, decoder, slideshow. Plain C too |
| `test/` | The tests, and in `test/frame/` the frame with pretend hardware |
| `tools/` | Makes the installer images, the letters and the table of time zones |
| `third_party/` | Licences and the font |
| `docs/` | [First board](docs/first-board.md), [large photos](docs/large-photos.md), [library and `library.json`](docs/library.md), [slideshow and turning](docs/slideshow.md), [Wi-Fi and the card](docs/wifi-and-card.md) |

## Build for the frame

Built on 2026-12-20 with **ESP-IDF v6.0.3** for both groups of chips. Our code gives no warnings, Espressif's esp_hosted gives one. Not run on a board. Do not use an older 6.0 release: 6.0.3 fixes holes in the FAT code that a damaged or hostile card could use.

ESP-IDF cannot build this in a folder with a space in its path. If the repo is in one, copy `firmware/` somewhere else first.

Load ESP-IDF once in every new terminal:

```
. ~/esp/esp-idf-v6.0.3/export.sh
```

For a chip of revision 3.0 or newer:

```
idf.py set-target esp32p4
idf.py build flash monitor
```

For an older chip, such as 1.3:

```
idf.py -B build-rev1 -DSDKCONFIG=build-rev1/sdkconfig -DSDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.rev1" set-target esp32p4
idf.py -B build-rev1 -DSDKCONFIG=build-rev1/sdkconfig -DSDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.rev1" build flash monitor
```

A second version of the program needs its own `-B` folder and `-DSDKCONFIG`, as above. Otherwise it keeps the settings of the first.

| | Size | Room |
|---|---|---|
| Bootloader | 24 KB | 56 KB |
| Program | 1.9 MB | 6 MB, two slots |
| All of it | 12.1 MB | 32 MB |

### Files for the web installer

```
python3 firmware/tools/make_installer.py OUT [CARD]
```

It builds both programs and writes `OUT/manifest.json` with the parts it names. The [installer page](../installer/README.md) reads the version of the chip and picks the parts that fit.

| Part | Written to | Size |
|---|---|---|
| `bootloader.bin` | `0x2000` | 24 KB |
| `partition-table.bin` | `0x10000` | 3 KB |
| `start-record.bin`, empty, so the frame starts the program below | `0x17000` | 8 KB |
| `photoframe.bin` | `0x20000` | 1.9 MB |

| Folder | For chips |
|---|---|
| `old/` | 1.0 to 1.99 |
| `new/` | 3.0 to 3.99 |

**Nothing writes over the settings**, so a new version keeps the Wi-Fi, the phones and the mailbox key. They are the 24,576 bytes at `0x11000`. Erase exactly those to start fresh. The photos on the card stay either way.

`CARD` is a second folder. It gets the two files for an update from the card.

### Install ESP-IDF

```
git clone -b v6.0.3 --depth 1 --recursive --shallow-submodules https://github.com/espressif/esp-idf.git ~/esp/esp-idf-v6.0.3
cd ~/esp/esp-idf-v6.0.3
./install.sh esp32p4,esp32c6
python3 tools/idf_tools.py install cmake ninja
```

It takes 4.4 GB and needs no administrator password. If it stops with `CERTIFICATE_VERIFY_FAILED` on a Mac, run `export SSL_CERT_FILE=/etc/ssl/cert.pem` first and start again.

To remove it, delete `~/esp/esp-idf-v6.0.3`, `~/.espressif` and `~/Library/Caches/Espressif`. The shell profile is not changed.

## Choices we made

Each can be changed, and here is why it is like this:

- **Our own small web server** instead of ESP-IDF's, so that exactly the same code runs in the tests.
- **The code for a phone only works while it is on the screen**, or up to two minutes after. Otherwise anybody on the Wi-Fi could try all the numbers at night.
- **A new Wi-Fi password is kept only after it worked.** A typing mistake cannot lock the frame out of the Wi-Fi it had.
- **Updates on the card are not signed.** Whoever can put a card in can also plug in a cable. The frame checks that the file is whole and made for its chip, and asks.
- **An item in the mailbox that cannot be opened is removed**, after a second try. Nobody could ever open it.
- **After a reset of the invite the frame keeps the old key until the mailbox was empty once.** Photos that were already waiting still arrive. The new tokens are what stops an old invite. If someone resets twice before that, the second time only changes the tokens.
- **No question is answered by waiting.** If nobody touches "Erase this card?" for 30 seconds, nothing happens.
- **Photos are never made smaller or deleted to make room.** The frame says that the card is full.
- **If the screen stands still for a minute the frame starts again.** After an update that also brings the old version back.

## Things to get right

- Keep the next photo ready before it is needed.
- The Wi-Fi password and mailbox key live on the chip, never on the card.
- Treat every file on the card and everything from the network as possibly broken or hostile.
- Memory is the limit, 32 MB in total. See [the memory plan](docs/large-photos.md#memory-plan-for-the-frame).
- Landscape or portrait can change at any moment. Follow the [rules for turning](docs/slideshow.md#rules) for everything that is drawn, touched or kept.
- `pf_place()` and the app's preview follow the same rule. Change both or neither.
- Only `pf_card_erase()` may erase a card, and only after a yes on the screen.
- A new screen goes into `pf_ui.c`. Say one thing on it, in words a grandparent knows, and look at its picture in both directions.
- Countries change their clocks. Run `tools/make_zones.py` with each release.

## Code and fonts from others

Ours is MIT, see [LICENSE](../LICENSE). In this folder:

| What | Where | Licence |
|---|---|---|
| Start commands of the panel, from [waveshare/esp_lcd_jd9365](https://components.espressif.com/components/waveshare/esp_lcd_jd9365) 2.0.0, (c) Espressif Systems | `main/screen_table.c` | Apache-2.0, [text](third_party/esp_lcd_jd9365/LICENSE) |
| [Atkinson Hyperlegible Next](https://github.com/google/fonts/tree/main/ofl/atkinsonhyperlegiblenext), as the font and as ready-made letters | `third_party/atkinson-hyperlegible-next/`, `components/frame/src/pf_font_data.c` | SIL OFL 1.1, [text](third_party/atkinson-hyperlegible-next/OFL.txt) |
| [Time zone database](https://www.iana.org/time-zones) 2026f, the rules only | `components/frame/src/pf_zones.c` | Public domain |

Downloaded by the build, and part of the finished program:

| What | Version | Licence |
|---|---|---|
| [ESP-IDF](https://github.com/espressif/esp-idf), with FreeRTOS (MIT), lwIP (BSD), Mbed TLS (Apache-2.0) and FatFs (BSD style) | 6.0.3 | Apache-2.0, parts as named |
| [libjpeg-turbo](https://components.espressif.com/components/espressif/libjpeg-turbo). This software is based in part on the work of the Independent JPEG Group | 3.2.0 | IJG and BSD |
| [esp_hosted](https://components.espressif.com/components/espressif/esp_hosted) | 3.1.0 | Apache-2.0 |
| [esp_wifi_remote](https://components.espressif.com/components/espressif/esp_wifi_remote) | 1.6.5 | Apache-2.0 |
| [mdns](https://components.espressif.com/components/espressif/mdns) | 1.16.1 | Apache-2.0 |
| [eppp_link](https://components.espressif.com/components/espressif/eppp_link), [esp_serial_slave_link](https://components.espressif.com/components/espressif/esp_serial_slave_link), [wifi_remote_over_eppp](https://components.espressif.com/components/espressif/wifi_remote_over_eppp), needed by the two above | 1.1.6, 1.1.2, 0.3.3 | Apache-2.0 |

The exact versions are in `dependencies.lock`. All of these allow commercial use.

## Done when

- The tests pass. They do
- Someone has gone through [the first board](docs/first-board.md)
- 100 power cuts while saving cause no damaged photos, on a real board
