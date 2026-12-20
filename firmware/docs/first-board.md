# What to try first when the unit arrives

**The choice of parts is open again.** The Guition unit is on hold since 2026-12-20, because it has a camera and a microphone built in. For the Waveshare parts, read [their page](backup-board.md) for connecting and for what differs. The tests below count for any board.

This is for the [Guition JC8012P4A1](../../docs/decisions/0007-all-in-one-screen.md), one unit with screen, touch, chip, Wi-Fi and card slot.

Nothing in this folder has run on a real unit yet. Everything builds with ESP-IDF v6.0.3, but two files have never run anywhere, because they only work on the chip: `main/main.c` and `components/photo_core/port_esp/pf_crypto_psa.c`. `main/card.c` has only run on a pretend controller.

## Connecting

There is nothing to put together. No cables go between screen and board, and there is nothing to solder.

1. Take photos of the label on the back. It says [which version it is](guition-versions.md).
2. Take off the back cover by hand, with the plug out. The card slot and the buttons BOOT and RESET are under it. Take photos here too, with a ruler next to it.
3. Plug a USB-C cable from the computer into the plug marked **USB_UART**, next to the small white 4-pin plug. There are two more USB-C plugs, for other things.
4. The maker's own program starts. **Film the screen before our program replaces it**, as proof that it was fine: no dead spots, right colours, touch works everywhere.

The maker asks for [more than 600 mA](https://github.com/guitionofficial/P4-series/tree/master/JC8012P4A1C_I_W_Y/JC8012P4A1C_I_W_Y/8-Burn%20operation), which a weak USB port may not give. If no port shows up on the computer, it lacks the driver for the CH340 chip. By the schematic the unit starts its own programming mode. If it does not, hold BOOT while plugging it in.

## Part 1: can we use this unit?

These are the tests of [decision 7](../../docs/decisions/0007-all-in-one-screen.md). Do them before anything else is built for it.

### 1. Which version?

```
esptool --chip esp32p4 chip-id
```

The revision and the label together say [which program it needs](guition-versions.md#which-program). Write down both.

### 2. The card alone

Ten minutes, only to have a start. Use a FAT32 microSD card with:

- everything in `test/build/large/`, made by `make -C firmware/test large`
- real photos from at least two phones and one camera
- a folder name with accents, one HEIC, one PNG, one empty .jpg

Build and start the program, see the [README](../README.md). Expect the first surprises in the three files above. The first line of the log names the version and shows about 32 MB of PSRAM. Then the program scans the card and decodes the photos.

Try **at least three cards**, of different makes and sizes. On this unit the card gets its power from the chip, which is made for [less than a card may ask](wifi-and-card.md#the-card-on-the-guition-unit). So one good card proves little.

### 3. Card and Wi-Fi together

**The test that decides.** It needs a small test program that is not written yet: Wi-Fi sending and receiving without a pause, while it writes photos to the card, reads them back and compares them.

- Let it run for **three days or more**, with each of the three cards. Not one restart, not one wrong byte.
- Restart the unit 50 times by software, and 20 times with the plug. Wi-Fi and the card must both be back each time. One project saw Wi-Fi [stay away after one software restart in five](https://github.com/MaxGramser/homeassistant_espscreen/blob/main/docs/JC8012P4A1.md).
- Write down the Wi-Fi speed with and without the card in use.
- All of this at 20 MHz. If it passes, set `PF_SD_MAX_FREQ_KHZ` in the board file to 40000 and do it again. Reading a 33 MB photo then takes 1.7 seconds at best, instead of 3.3. Stay at 20 if there is any doubt.

**If this fails and software cannot fix it, stop here** and do the same test on the [backup parts](backup-board.md).

### 4. Pulling the card out

With Wi-Fi running, and without a single restart:

- Take the card out and put it back while photos are read, 20 times, also in the middle of a large one. **The most likely one to fail:** ESP-IDF v6.0.3 may leave the controller stuck, and no computer test shows that. See [Wi-Fi and the card](wifi-and-card.md).
- Start without a card, wait ten minutes, then put one in.
- Start with a card that does not mount: exFAT, blank, and one that is not pushed in all the way.

The card's power is off for 0.2 seconds before every try. If a card only comes back after the plug was pulled, that is too short: raise `POWER_OFF_MS` in `main/card.c`.

### 5. The picture

Our program does not use the screen yet. Until M1 there is only the film of the maker's program. After M1:

- Colours right, no pale picture, no coloured line, no flicker.
- Which way up. Seen from the front, the side with the USB-C plugs is on the right in landscape and down in portrait. If landscape is upside down, change `PF_LCD_ROTATION_LANDSCAPE` in the board file from 90 to 270. Portrait follows by itself. Check that one too.
- Brightness in ten steps. No flicker or whistling at the low end.
- Touch. A finger in each corner reports that same corner, in landscape and in portrait. See [touch](guition-touch.md).

### 6. Slot, plugs and screws

For the printed frame. Measure where the card slot and the plug are, with the cover on and off, and whether a finger can get the card out. Which screws fit the six holes in the back, and how deep they go.

The maker's [drawing](https://github.com/guitionofficial/P4-series/blob/master/JC8012P4A1C_I_W_Y/JC8012P4A1C_I_W_Y/3-Structure_Diagram/JC8012P4A1.pdf) has the holes and the outside, but not the slot and the plugs. Check it against the real unit.

Also look whether the Wi-Fi antenna is stuck to the back cover, because the printed back may replace that cover. And check that the unit starts by itself when the plug goes in: it has a power button, and the printed back hides it.

### 7. Heat

Closed inside a printed frame, full brightness, slideshow and Wi-Fi on, for a day in a warm room. Measure the plastic near the chip and the backlight.

## Part 2: the rest

8. **Decode time.** This is the biggest unknown. Aim: a 12 MP photo well within the time one photo stays on screen. If not, see Plan B in [large-photos.md](large-photos.md), and compare the memory with that page too.
9. **Turning**, also without the screen: after the list of photos the program runs a slideshow in the log. Press BOOT to swap landscape and portrait, also several times quickly and while a large photo is being decoded.
   - The log shows how long the turned picture took. This is the wait the owner will see, so it should feel immediate, also for photos of 12 MP and more.
   - Pull the plug right after a press, and change the card. The next start has to log the last setting.
   - With the picture on the screen (M1): no flicker or stripes while the setting is saved, nothing stretched or cut, and the photo after it is right as well. Touch a corner during the change.
   - A photo next to the app's preview: same crop and borders, to within 2 pixels (Q11).
10. **Wrong cards.** An exFAT card and a blank one. The frame must say so and change nothing. Compare the card before and after.
11. **Encryption on the chip.** Run `docs/test-vectors/envelope.json` on the unit. The chip uses other code than the computer tests (`pf_crypto_psa.c`), so a pass on the computer says nothing about it. Time a 5 MB item.
12. **Pull the plug** 100 times while photos are being saved. After each group of 10, check the card on a computer with `fsck_msdos -n` and compare every photo with its original.
13. **A very full card.** 20,000 photos, and a card of 256 GB or more. Time the first scan, the second scan, and the first question for free space, which FAT can answer slowly.
14. **The real Wi-Fi code**, once M2 is built: tests 3 and 4 again, now with photos of 30 MB sent by the app during the slideshow.
