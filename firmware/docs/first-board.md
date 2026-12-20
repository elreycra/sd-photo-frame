# What to try first when the board arrives

Nothing in this folder has run on a real board yet. Four files have not even been compiled for one: `main/main.c`, `main/card.c` and the two in `components/photo_core/port_esp/`. They were only checked against Espressif's published headers.

In this order, because each step needs the one before it.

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
6. **Screen.** Waveshare's own demo first, so a broken panel is not blamed on our code. Then our picture: colours right, no flicker, and whether `PF_LCD_ROTATION` is 90 or 270.
7. **Pull the card out** while it is scanning and while it is showing photos. No crash, and it works again when the card is back. The board has no card detect line.
8. **Encryption on the chip.** Run `docs/test-vectors/envelope.json` on the board. The chip uses other code than the computer tests (`pf_crypto_psa.c`), so a pass on the computer says nothing about it. Time a 5 MB item.
9. **Pull the plug** 100 times while photos are being saved. After each group of 10, check the card on a computer with `fsck_msdos -n` and compare every photo with its original.
10. **A very full card.** 20,000 photos, and a card of 256 GB or more. Time the first scan, the second scan, and the first question for free space, which FAT can answer slowly.
11. **Wi-Fi and card together.** Both use the same SD controller, on slots 1 and 0. Send photos while the slideshow runs.
