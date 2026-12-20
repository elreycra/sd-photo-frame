# What to try first when the board arrives

Nothing in this folder has run on a real board yet. Everything builds with ESP-IDF v6.0.3, but two files have never run anywhere, because they only work on the chip: `main/main.c` and `components/photo_core/port_esp/pf_crypto_psa.c`. `main/card.c` has only run on a pretend controller.

The prototype is the Waveshare ESP32-P4-WIFI6 board with the separate 10.1-DSI-TOUCH-A screen ([decision 4](../../docs/decisions/0004-screen-and-frame.md)).

## Connecting the parts

Cables only, no soldering and no tools. Both cables come with the screen ([box contents](https://www.waveshare.com/10.1-dsi-touch-a.htm)).

| Cable | From the screen | To the board |
|---|---|---|
| Ribbon, 22 pins, about 200 mm | Display socket | Socket marked DISPLAY, not CAMERA |
| Red and black, "MX1.25 2PIN to MX1.25 4PIN", about 150 mm | Power plug | White 4-pin plug marked USB, with V, D-, D+, G |

The USB plug has 5 V on pin 1 and ground on pin 4 ([schematic](https://files.waveshare.com/wiki/ESP32-P4-WIFI6/ESP32-P4-WIFI6.pdf), P1). Waveshare connects [this screen to its Lyra board](https://www.waveshare.com/wiki/10.1-DSI-TOUCH-A) with the same cable and the same kind of plug, and the [Lyra Plus](https://github.com/LuckfoxTECH/Luckfox-Lyra-docs/blob/main/Hardware/Schematic/Luckfox-Lyra-Plus.pdf) has the same pin order. The [layout of the holder](../../enclosure/NOTES.md#cables) uses these same two cables, and both are long enough. Waveshare shows no picture of the power cable with our exact board, so check these two things:

- **Before plugging it in, with the power off:** red must end up at V and black at G. The wrong way round could damage the screen.
- **With the screen at full brightness:** the plug stays cool and the screen gets at least 4.75 V. It needs 0.8 A or more, and this kind of plug is made for [1 A](https://www.farnell.com/datasheets/2632884.pdf), so there is little to spare. Use a 5 V 3 A supply.

The frame does not need that plug for anything else. The third cable in the box, with the wide 3-pin plug, is for boards with soldered pins. Leave it out.

## What to try

In this order, because each step needs the one before it. Do all of it before the frame is put together: BOOT and RESET face the mat and cannot be reached afterwards.

1. **Chip revision.** Programs for 3.x do not start on 1.3, and the other way round. Ask the board before building:
   `esptool --chip esp32p4 chip-id`
2. **Build and start.** See [README.md](../README.md). Expect the first surprises in these three files. The log should show about 32 MB of PSRAM.
3. **Card.** Use a FAT32 microSD card with:
   - everything in `test/build/large/`, made by `make -C firmware/test large`
   - real photos from at least two phones and one camera
   - a folder name with accents, one HEIC, one PNG, one empty .jpg

   The program scans the card, then logs time and memory for each photo. Compare memory with [large-photos.md](large-photos.md).
4. **Decode time.** This is the biggest unknown. Aim: a 12 MP photo well within the time one photo stays on screen. If not, see Plan B in large-photos.md. Also check how fast the card reads: 40 MHz on 4 lines is 20 MB a second at best, so a 33 MB photo takes at least 1.6 seconds just to read.
   **Turning**, still without the screen: after the list of photos the program runs a slideshow in the log. Press BOOT to swap landscape and portrait, also several times quickly and while a large photo is being decoded.
   - The log shows how long the turned picture took. This is the wait the owner will see, so it should feel immediate, also for photos of 12 MP and more.
   - Pull the plug right after a press, and change the card. The next start has to log the last setting.
5. **Wrong cards.** An exFAT card and a blank one. The frame must say so and change nothing. Compare the card before and after.
6. **Screen.** Waveshare's own demo first, so a broken panel is not blamed on our code. Then our picture:
   - Colours right, no flicker.
   - Brightness. Waveshare's code uses register `0x96` of the chip at `0x45`, its web page says `0x86`. We follow the code.
   - Which way up. The holder has the screen turned by 180 degrees compared with Waveshare's drawing (section 6 of the [interfaces](../../docs/interfaces.md)), so lay the parts down like that first. If landscape is upside down, change `PF_LCD_ROTATION_LANDSCAPE` in the board file from 90 to 270. Portrait follows by itself, with the USB-C side down. Check that one too.
   - Touch. A finger in each corner reports that same corner, in landscape and in portrait. Waveshare's code uses the touch without swapping or mirroring it, so it should match the panel as it is.
   - Turning with the picture on the screen: no flicker or stripes while the setting is saved, nothing stretched or cut, and the photo after it is right as well. Touch a corner during the change.
   - A photo next to the app's preview: same crop and borders, to within 2 pixels (Q11).
7. **Pull the card out** while it is scanning and while it is showing photos. No crash, and it works again when the card is back. The board has no card detect line. If a card stops answering, GPIO45 can switch its power off and on. No code for that yet.
8. **Encryption on the chip.** Run `docs/test-vectors/envelope.json` on the board. The chip uses other code than the computer tests (`pf_crypto_psa.c`), so a pass on the computer says nothing about it. Time a 5 MB item.
9. **Pull the plug** 100 times while photos are being saved. After each group of 10, check the card on a computer with `fsck_msdos -n` and compare every photo with its original.
10. **A very full card.** 20,000 photos, and a card of 256 GB or more. Time the first scan, the second scan, and the first question for free space, which FAT can answer slowly.
11. **Wi-Fi and card together**, once M2 is built. Both use the same SD controller, see [Wi-Fi and the card](wifi-and-card.md). Keep a `ping` to the frame running and watch the log. Wi-Fi has to survive all four, without a restart:
    - Start without a card, wait ten minutes, then put one in.
    - Start with a card that does not mount: exFAT, blank, and one that is not pushed in all the way.
    - Take the card out and put it back while Wi-Fi is sending, 20 times, also in the middle of a large photo. **The most likely one to fail:** ESP-IDF v6.0.3 may leave the controller stuck, and no computer test shows that.
    - Read photos while Wi-Fi is receiving. Send 30 MB photos during the slideshow, and compare every photo with its original.

    Write down the Wi-Fi speed with and without the slideshow.
