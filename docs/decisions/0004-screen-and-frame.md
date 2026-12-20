# Decision 4: screen and frame

**Status:** accepted for size and budget, 2026-12-20. Prototype parts changed on 2026-12-20, see below. Mat design proposed.

## Context

The owner wants something about the size of a normal 8x10 picture frame, and cheap.

A screen that fills 8x10 inches would be about 12.8 inches across in a 5:4 shape, which is not a common shape for small panels. The usual digital frame size is 10.1 inches.

## Decision

Use a 10.1 inch, 1280x800 panel behind a mat, inside an ordinary 8x10 frame. The builder picks a frame they like from a store. We design the mat, the holder behind it and the back cover.

**Prototype:** a separate screen and a small open board, not an all-in-one unit:

- Waveshare 10.1-DSI-TOUCH-A screen
- Waveshare ESP32-P4-WIFI6 board, with a microSD slot, 32 MB of flash and Wi-Fi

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
| Price shown | $74.99 to $88.99 for three sizes | Screen $54.99. Board and kits $28.99 to $84.99 |

The second option has another advantage: the custom board only has to replace the small board. The screen can stay the same.

## What this costs us

- The stack is thicker, so it sticks out behind most frames. Shop pages list 8x10 frames between 8.7 and 38.1 mm deep inside.
- One more cable to connect for the builder.
- The mat makes the side borders narrower than the top and bottom ones. The paper mock-up shows whether that looks right.
- Heat needs a way out of a closed back.

## Still to confirm before buying

- The exact price of the board alone and of the kit with the screen (Waveshare calls it KIT-B).
- The size of the small board, and where its card slot is.
- That the screen sizes above, listed on Waveshare's ESP32-P4-NANO page, are for this same screen.
- The chip revision, 1.3 or 3.x.

## Sources

[All-in-one drawing](https://www.waveshare.com/img/devkit/ESP32-P4-WIFI6-Touch-LCD-7/ESP32-P4-WIFI6-Touch-LCD-10.1-details-size.jpg), [screen](https://www.waveshare.com/10.1-dsi-touch-a.htm), [board](https://www.waveshare.com/esp32-p4-wifi6.htm), [screen sizes on the NANO page](https://www.waveshare.com/esp32-p4-nano.htm), frame depths in the enclosure notes.
