# The first board

What to do with the first real Waveshare board and screen. **Nothing in this folder has run on a real board yet**, so you may well be the first. Write down what you see, also when it works.

Do this on a desk, before anything goes into the printed frame. Later the buttons BOOT and RESET face the mat.

## What you need

- The [Waveshare ESP32-P4-WIFI6](https://www.waveshare.com/esp32-p4-wifi6.htm) board and the [10.1-DSI-TOUCH-A](https://www.waveshare.com/10.1-dsi-touch-a.htm) screen, with the two cables that come with the screen
- A 5 V 3 A USB-C supply and a USB-C cable that carries data
- A microSD card that you can erase, and later two more of other makes

The board has **a microphone** soldered on, printed MIC, and an empty socket for a camera ([schematic](https://files.waveshare.com/wiki/ESP32-P4-WIFI6/ESP32-P4-WIFI6.pdf), pages 1 and 2). Our program never starts the microphone.

## Connect the parts

Cables only, no soldering and no tools. Keep the plug out while you do this.

| Cable | From the screen | To the board |
|---|---|---|
| Ribbon, 22 pins, about 200 mm | Display socket | Socket marked DISPLAY, not CAMERA |
| Red and black, "MX1.25 2PIN to MX1.25 4PIN", about 150 mm | Power plug | White 4-pin plug marked USB, with V, D-, D+, G |

Two checks of the red and black cable. Waveshare uses it [with its Lyra board](https://www.waveshare.com/wiki/10.1-DSI-TOUCH-A) and the same kind of plug, but shows no picture with this one.

1. **Before you switch on: red must end up at V and black at G.** The wrong way round could damage the screen.
2. **Later, with the screen at full brightness: the plug stays cool**, and the screen gets at least 4.75 V if you can measure it. It takes 0.8 A or more, and this kind of plug is made for [1 A](https://www.farnell.com/datasheets/2632884.pdf). If it gets warm, pull out the plug and tell us.

The third cable in the box, with a wide 3-pin plug, is not needed.

## Put the program on it

Ask the chip for its version first, because there are two programs:

```
esptool --chip esp32p4 chip-id
```

Then use the web installer, or build it as the [README](../README.md#build-for-the-frame) says.

The board has **one USB-C socket**, at the end with the light marked PWR. It is for installing and for power. The white plug marked USB is for the screen. No button is needed: the serial chip behind the socket (CH343P) restarts the board into its install mode by itself ([schematic](https://files.waveshare.com/wiki/ESP32-P4-WIFI6/ESP32-P4-WIFI6.pdf), page 1). If that fails, hold BOOT while you plug in the cable, then let go. In the closed frame BOOT faces the mat, so try this before you put the frame together.

`idf.py monitor` shows what the program says. The first line has the version and the chip.

## Does it work at all?

In this order. Stop at the first thing that fails and look at the last column.

| | What you should see | If not |
|---|---|---|
| 1 | After about 3 seconds: "Hello!" on a light background | The log says "the screen does not answer": check both cables, the red and black one for power and the ribbon for everything else. Light but no picture: the ribbon. **Plain test colours instead of "Hello!"**: tell us, the start-up commands of the panel are wrong. No light, but the log has no complaint: try register `0x86` instead of `0x96` for `PF_LCD_CONTROL_BRIGHTNESS` in the [board file](../boards/waveshare_p4_wifi6_dsi_touch_a_10_1.h), because Waveshare's [web page](https://www.waveshare.com/wiki/10.1-DSI-TOUCH-A) and its code disagree |
| 2 | Colours right, no stripes, no flicker | Write down what is wrong. The numbers are in the board file |
| 3 | The picture is the right way up with the screen lying as in the holder, which is 180 degrees turned from Waveshare's drawing | Change `PF_LCD_ROTATION_LANDSCAPE` from 90 to 270 |
| 4 | A touch presses the button under the finger, also in the corners | The log names the touch chip. If it does not, the ribbon |
| 5 | Start, choose the Wi-Fi, type the password: "It works!" | "Wi-Fi does not start": the second chip does not answer, see [Wi-Fi and the card](wifi-and-card.md) |
| 6 | The digits appear, and the app finds the frame and joins | Try the address `http://photoframe.local` in a browser on the same Wi-Fi |
| 7 | With an empty slot: "Please put in the memory card". With a card: it goes on by itself | |
| 8 | A photo from the app shows up within a few seconds | |
| 9 | "Turn the picture" in the menu turns everything, touch too | |

If all of this works you have a photo frame. Please [tell us](../../CONTRIBUTING.md).

## The hard tests

These decide whether the frame can be trusted. Take **three cards** of different makes and sizes.

1. **Pulling out the card.** While photos are shown and sent, 20 times, also in the middle of a large one. Wi-Fi has to stay and the frame must not restart. **The most likely one to fail**, because ESP-IDF v6.0.3 may leave the controller stuck, see [Wi-Fi and the card](wifi-and-card.md). Then start without a card, wait ten minutes and put one in.
2. **A card that hangs.** If a card only comes back after the plug was pulled, raise `POWER_OFF_MS` in `main/card.c`.
3. **Three days without a break.** Slideshow on, photos of up to 30 MB sent now and then. Not one restart, not one wrong byte. Download some photos again and compare them.
4. **100 times the plug**, while photos are being saved. After every ten, check the card on a computer with `fsck_msdos -n` and compare the photos.
5. **Restarts.** 50 times with RESET and 20 times with the plug. Wi-Fi and the card are back each time.
6. **Wrong cards.** An exFAT card, a blank one, and one that is not pushed in all the way. The frame has to ask before it erases anything. "No, keep it" must leave the card as it was.
7. **Preparing a card**, of 32 GB and of 128 GB or more. How long does it take? Does a computer read it afterwards?
8. **Time for one photo.** Put `test/build/large/` on the card, made by `make -C firmware/test large`, and photos from several phones. A 12 megapixel photo should be ready well within the time one photo stays on the screen. If not, see Plan B in [large photos](large-photos.md).
9. **Memory.** After 30 seconds the log says how much is free. Write it down, also after the three days.
10. **A very full card**, with 20,000 photos. How long does the first look take, and is the screen still quick meanwhile?
11. **An update from the card.** Then another one, and pull the plug in the first 30 seconds after the restart: the old version has to come back and say so.
12. **The mailbox.** The chip encrypts with other code than the computer tests (`pf_crypto_psa.c`), so a pass there says nothing about it. Send a photo through a real mailbox.
13. **The night.** Set the hours in the app and look whether the light goes off and on at the right time.
14. **Heat.** A day in the closed frame in a warm room, at full brightness.
15. **A photo next to the app's preview**: the same crop and borders, to within 2 pixels (Q11 in the spec).
