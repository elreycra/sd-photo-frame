# What to try first when the board arrives

Nothing in this folder has run on a real board yet. Four files have not even been compiled for one: `main/main.c`, `main/card.c` and the two in `components/photo_core/port_esp/`. They were only checked against Espressif's published headers.

The prototype is the Waveshare ESP32-P4-WIFI6 board with the separate 10.1-DSI-TOUCH-A screen ([decision 4](../../docs/decisions/0004-screen-and-frame.md)).

**Before switching on:** the screen needs its own 5 V wire next to the ribbon cable, 4.75 to 5.3 V and 0.8 A or more ([Waveshare](https://www.waveshare.com/wiki/10.1-DSI-TOUCH-A)). On the board, 5 V from USB is on header hole 40 and ground on hole 38 ([schematic](https://files.waveshare.com/wiki/ESP32-P4-WIFI6/ESP32-P4-WIFI6.pdf)). The plain board has no pins in those holes, so this takes soldering. Waveshare warns that too little current can damage the screen, so use a 5 V 3 A supply.

In this order, because each step needs the one before it. Do all of it before the frame is put together: BOOT and RESET face the mat and cannot be reached afterwards.

1. **Chip revision.** Programs for 3.x do not start on 1.3, and the other way round. Ask the board before building:
   `esptool --chip esp32p4 chip-id`
2. **Build and start.** See [README.md](../README.md). Expect to fix small things in the four files above. The log should show about 32 MB of PSRAM.
3. **Card.** Use a FAT32 microSD card with:
   - everything in `test/build/large/`, made by `make -C firmware/test large`
   - real photos from at least two phones and one camera
   - a folder name with accents, one HEIC, one PNG, one empty .jpg

   The program scans the card, then logs time and memory for each photo. Compare memory with [large-photos.md](large-photos.md).
4. **Decode time.** This is the biggest unknown. Aim: a 12 MP photo well within the time one photo stays on screen. If not, see Plan B in large-photos.md. Also check how fast the card reads: 40 MHz on 4 lines is 20 MB a second at best, so a 33 MB photo takes at least 1.6 seconds just to read.
5. **Wrong cards.** An exFAT card and a blank one. The frame must say so and change nothing. Compare the card before and after.
6. **Screen.** Waveshare's own demo first, so a broken panel is not blamed on our code. Then our picture:
   - Colours right, no flicker.
   - Brightness. Waveshare's code uses register `0x96` of the chip at `0x45`, its web page says `0x86`. We follow the code.
   - Which way up: `PF_LCD_ROTATION_LANDSCAPE` is 90 or 270, `PF_LCD_ROTATION_PORTRAIT` is 0 or 180.
   - A photo next to the app's preview: same crop and borders, to within 2 pixels (Q11).
7. **Pull the card out** while it is scanning and while it is showing photos. No crash, and it works again when the card is back. The board has no card detect line. If a card stops answering, GPIO45 can switch its power off and on. No code for that yet.
8. **Encryption on the chip.** Run `docs/test-vectors/envelope.json` on the board. The chip uses other code than the computer tests (`pf_crypto_psa.c`), so a pass on the computer says nothing about it. Time a 5 MB item.
9. **Pull the plug** 100 times while photos are being saved. After each group of 10, check the card on a computer with `fsck_msdos -n` and compare every photo with its original.
10. **A very full card.** 20,000 photos, and a card of 256 GB or more. Time the first scan, the second scan, and the first question for free space, which FAT can answer slowly.
11. **Wi-Fi and card together.** Both use the same SD controller, on slots 1 and 0. Send photos while the slideshow runs.
