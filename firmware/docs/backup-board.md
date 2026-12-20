# The Waveshare parts

The Waveshare ESP32-P4-WIFI6 board with the separate 10.1-DSI-TOUCH-A screen. The default in the firmware while the choice of parts is open. **Not tested on hardware.**

The board has **a microphone** soldered on, printed MIC, and a socket for a camera, without a camera ([schematic](https://files.waveshare.com/wiki/ESP32-P4-WIFI6/ESP32-P4-WIFI6.pdf), pages 1 and 2). The firmware uses neither.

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

## What is different in the tests

Follow the [first board guide](first-board.md), with these changes:

- BOOT and RESET face the mat. Test everything before the frame is put together.
- There is one version of the screen. It can have a chip of 1.3 or 3.x, so do ask the chip.
- **Card.** It gets its power from the board, not from the chip, and runs at 40 MHz. If it stops answering, GPIO45 can switch its power off and on. No code for that yet.
- **Brightness.** Waveshare's code uses register `0x96` of the chip at `0x45`, its web page says `0x86`. We follow the code.
- **Which way up.** The holder has the screen turned by 180 degrees compared with Waveshare's drawing, so lay the parts down like that first. Portrait has the USB-C side down.
- **Touch** is a GT911, which needs no data at the start. Waveshare's code uses it without swapping or mirroring.
