# Decision 4: screen and frame

**Status:** accepted, 2026-12-20. The screen, the board and the size stand, see [decision 8](0008-waveshare-parts-and-version-1.md). The store-bought frame was dropped the same day: the whole frame is now printed, see [decision 6](0006-printed-kit.md).

## Context

The owner wants something about the size of a normal 8x10 picture frame, and cheap.

A screen that fills 8x10 inches would be about 12.8 inches across in a 5:4 shape, which is not a common shape for small panels. The usual digital frame size is 10.1 inches.

## Decision

Use a 10.1 inch, 1280x800 panel in a frame that is printed as a whole, about the size of a normal 8x10 picture frame. The outside should stay within about 285 x 235 mm *(proposed)*. The first design, parts that sit behind a store-bought 8x10 frame, stays in the repo as an extra.

**Prototype:** a separate screen and a small open board, not an all-in-one unit:

- Waveshare 10.1-DSI-TOUCH-A screen
- Waveshare ESP32-P4-WIFI6 board, the plain version **without soldered pins**, with a microSD slot, 32 MB of flash and Wi-Fi. It is 71.06 x 21.00 mm

In the first design the board lies below the screen, and the card and USB-C share one opening in the back cover. The whole stack is 19.5 mm deep. The printed frame may place them differently.

## Why the prototype changed

The first choice was the all-in-one Waveshare ESP32-P4-WIFI6-Touch-LCD-10.1. The enclosure work checked its drawings and found two problems:

1. Its card slot is inside the closed metal case, and no drawing shows an opening. Swapping the card without tools is a must (ST2).
2. It is 250.2 x 169.0 mm, not the 246 x 156 mm a news article gave. That leaves 1.9 mm at each side, and its plugs are on a short side.

| | All-in-one | Screen and board |
|---|---|---|
| Card reachable | No | Yes, we choose where the slot goes |
| Outside | 250.2 x 169.0 mm | Screen 239.0 x 147.0 mm |
| Space at each side and top and bottom | 1.9 and 17 mm | 7.5 and 28 mm |
| Thickness | 12 mm | 10.8 mm for the screen, plus the board behind it |
| Price shown | $74.99 to $88.99 for three sizes | $83.98 for the plain board and the screen |

The second option has another advantage: the custom board only has to replace the small board. The screen can stay the same.

## What this costs us

- The stack is thicker, so the frame has to be deep enough to hide it.
- Two cables to connect for the builder, no soldering. The power cable goes to the board's 4-pin USB plug. Waveshare does not show it with this exact board, so check that red meets V and black meets G before plugging it in. Details in the [first board guide](../../firmware/docs/first-board.md).
- The board needs a place: below the screen, which makes one border wider, or behind it, which makes the frame about 4 mm deeper.
- Heat needs a way out of a closed back.

## Still to confirm before buying

- Price, read on 2026-12-20: plain board $28.99 and screen $54.99, so **$83.98** before shipping. Do not buy the `-M` version, KIT-A or KIT-B: their 11 mm pins are on the card side and would make the frame about 8 mm deeper. Both kits also contain a camera.
- That the cables come with the screen. Waveshare's page lists a 12 cm display cable, two ribbon cables of about 200 mm and a power cable of about 150 mm.
- The chip revision, 1.3 or 3.x.

## Sources

[All-in-one drawing](https://www.waveshare.com/img/devkit/ESP32-P4-WIFI6-Touch-LCD-7/ESP32-P4-WIFI6-Touch-LCD-10.1-details-size.jpg), [screen](https://www.waveshare.com/10.1-dsi-touch-a.htm), [board](https://www.waveshare.com/esp32-p4-wifi6.htm), Board size, layout and frame depths: the enclosure session's notes, taken from Waveshare's drawings and 3D models. Nothing has been fitted yet.
