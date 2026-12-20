# Enclosure notes

**Nothing has been printed or fitted yet.** Everything here was checked on a computer only. The sizes are in [params.py](params.py): change one there and run the scripts again.

## What differs from the plan

1. **The board is bigger than `docs/interfaces.md` says.** Waveshare's drawing gives 250.2 x 169.0 x 12.0 mm outside. The 246 x 156 mm in our docs comes from a [news article](https://www.cnx-software.com/2026/01/17/tablet-like-esp32-p4-based-7-8-and-10-1-inch-hmi-displays-integrate-wi-fi-6-connectivity-5mp-camera/). In a 254 x 203 mm opening that leaves 1.9 mm at each side and 17 mm at the top and bottom, not 4 and 23.5.
2. **USB-C, power switch and buttons are on a short side**, the one our docs rule out. They sit 8 mm in from the edge of the glass, so there is about 9.9 mm between the ports and the frame. A straight USB-C plug does not fit in a deep frame. An angled plug that points to the back might.
3. **The microSD slot is inside the closed metal case.** It is on the main circuit board, about 33 mm from the edge of the case, and no drawing or photo from Waveshare shows an opening for it. No printed part can make it reachable on an unmodified board.

## Sizes and where they come from

| What | Size in mm | Source |
|---|---|---|
| Board, outside | 250.20 x 169.00 x 12.00, corners R7 | [A] |
| Wider front part | 3.20 thick | [A] |
| Metal body behind it | 245.20 x 164.00, corners R4.5 | [A] |
| Picture area | 217.18 x 135.96, centred | [A] |
| Small holes in the back | 195.20 x 155.00 apart | [A] |
| Rear screws | M2.5, 4 deep at most | [B] |
| Ports, distance in from the glass edge | 8.00 | [A] |
| Spacing of ports and buttons | 14 between the USB-C ports, 14 to reset, 12 to boot, 12 to the switch | [C] |
| Main circuit board and its card slot | 97 x 70, screws 82 x 63 apart, slot 11.15 from a screw | [C] |
| Frame opening | 254 x 203 | `docs/interfaces.md` |
| Frame lip over the mat | 6.35 per side ("about 1/4 inch") | [D] |
| Mat window | 215.18 x 133.96 | Our choice: 1 mm smaller than the picture on each side |

- [A] Dimension drawing on [Waveshare's product page](https://www.waveshare.com/esp32-p4-wifi6-touch-lcd-7-8-10.1.htm), file `ESP32-P4-WIFI6-Touch-LCD-10.1-details-size.jpg`
- [B] [Waveshare docs page](https://docs.waveshare.com/ESP32-P4-WIFI6-Touch-LCD-X), section Dimensions
- [C] [Waveshare 3D.zip](https://files.waveshare.com/wiki/ESP32-P4-WIFI6-Touch-LCD-X/3D.zip), PDF drawings of the main board and the connector adapter. It has no model of the metal case
- [D] [Blick Format Frame listing](https://www.dickblick.com/items/format-frame-8-x-10/)

## Frame depths from shop pages

Published figures for 8x10 frames, not our own measurements.

| Frame | Depth inside, mm |
|---|---|
| [Blick Emery](https://www.dickblick.com/items/blick-emery-gallery-wall-frame-white-8-x-10-with-easel-back/) | 8.7 |
| [Blick Theo](https://www.dickblick.com/items/blick-theo-frame-walnut-8-x-10/) | 11.1 |
| [Blick Simplon](https://www.dickblick.com/items/blick-simplon-frame-8-x-10-x-12-espresso/), [MCS Framatic](https://www.dickblick.com/items/mcs-framatic-frame-white-8-x-10-w5-x-7-opening-single-mat/) | 12.7 |
| [Blick Format](https://www.dickblick.com/items/format-frame-8-x-10/) | 15.9 |
| [Blick Wood Gallery](https://www.dickblick.com/items/blick-wood-gallery-frame-white-8-x-10/) | 38.1 |

The mat and board alone take 13.5 mm, so in most of these the electronics stick out at the back.

## Guesses to replace

| Guess | Value in mm | How to settle it |
|---|---|---|
| Depth of your frame | 12.7 | Measure from the back of the glass to the back of the frame |
| Width of the frame itself | 15 | Measure from the opening to the outside edge |
| Height of the USB-C ports above the front glass | 8.7 | Measure on the board. The side view in the drawing is distorted |
| The four holes 195.2 x 155 apart are threaded | yes | Try an M2.5 screw by hand |
| Position along the side of ports and buttons | 1 either way | Measure on the board |

## Files

| File | What it is |
|---|---|
| [params.py](params.py) | Every size, with its source |
| [mockup/make_template.py](mockup/make_template.py) | Makes the two PDFs. Needs only Python |
| [mockup/mat-template-letter.pdf](mockup/mat-template-letter.pdf), [mockup/mat-template-a4.pdf](mockup/mat-template-a4.pdf) | Look in landscape and portrait, and the cutting template, at true size |
