# Enclosure notes

**Nothing has been printed or fitted yet.** Everything here was checked on a computer only, against Waveshare's drawings and 3D models. No part has been bought. The sizes are in [params.py](params.py): change one there and run the scripts again.

## State

| Step | State |
|---|---|
| Paper mock-up and mat cutting template | Ready to print: [Letter](mockup/mat-template-letter.pdf), [A4](mockup/mat-template-a4.pdf) |
| Layout for the separate screen and board | Planned and drawn: [layout.pdf](holder/layout.pdf) |
| 3D models, STEP and STL files | Not started. Waiting for a CAD tool |

## Planned layout

The main board does not go behind the screen. It lies in the 28 mm strip below it, hidden by the mat.

- **Card:** the underside of the board faces the back. The card lies in an opening of the back cover, about 5 mm deep, and slides out sideways. No tools needed.
- **USB-C:** next to the card, in the same opening, which is 49 x 23 mm. A straight plug fits inside it and the cable leaves towards the back.
- **Holder:** a ring that fills the frame opening and keeps the screen in the middle, in two halves.
- **Back cover:** in two parts, screwed to the ring and to the four M2.5 screw posts at the corners of the screen. It gets slots to let heat out.
- **Depth:** 19.5 mm from the lip of the frame to the back of the cover, mat included and the frame's glass taken out. In a frame 12.7 mm deep inside, 6.8 mm sticks out at the back.

Putting the board behind the screen would be about 4 mm deeper, with the Wi-Fi antenna right against the metal back of the screen.

`python3 holder/layout.py` checks clearances, cable lengths and printer size. All pass. The tightest are the card sliding past a 7 mm thick plug (0.5 mm) and the board to the cover (0.6 mm).

### What this layout needs from others

1. **Buy the board without soldered pins.** That is the plain `ESP32-P4-WIFI6`. The `-M` version and KIT-B have 11 mm pins on the side where the card is. They would make the frame about 8 mm deeper and put a row of pins on each side of the card.
2. **Check that the two cables are included.** KIT-B lists a 200 mm ribbon cable and a 2-pin to 4-pin power cable. The plain board lists neither, and we found no contents list for the screen on its own.
3. **The BOOT and RESET buttons face the mat**, so they cannot be reached once assembled. The circuit diagram shows the usual automatic reset over USB, so loading firmware should not need them. This is not tested. Where `docs/interfaces.md` asks for a button press, the prototype can use the touch screen, or we add a small push button to the back cover.

## Sizes and where they come from

| What | Size in mm | Source |
|---|---|---|
| Screen, outside | 239.0 x 147.0 | [A], [B] |
| Screen thickness | 6.6 to the metal back, 10.8 with the screw posts | [A], [C] |
| Picture area | 216.58 x 135.36 | [B], and 1280 x 800 pixels of 0.1692 |
| Screw posts, M2.5 | Corners 218.10 x 133.00 apart, middle 58.00 x 49.00 apart | [A], [C] |
| Main board | 71.06 x 21.00, 1.6 thick | [D] |
| Parts on the board | Up to 4.7 above it and 3.3 below it | [D] |
| microSD slot | On the underside, opening 10.1 from the USB-C end, in the middle of the width | [D] |
| USB-C | On that same short end | [D] |
| Pin headers, if soldered on | 11 below the board | [D] |
| Frame opening | 254 x 203 | `docs/interfaces.md` |
| Frame lip over the mat | 6.35 per side ("about 1/4 inch") | [E] |
| Mat window | 214.58 x 133.36 | Our choice: 1 mm smaller than the picture on each side |

The drawing [A] gives 217.18 x 135.96 for the picture. That is 0.3 mm more on each side than the pixels fill, so we take it for the clear part of the glass and use the smaller size.

- [A] Dimension drawing on [Waveshare's screen page](https://www.waveshare.com/10.1-dsi-touch-a.htm)
- [B] [Waveshare's board page](https://www.waveshare.com/esp32-p4-wifi6.htm), which names the 10.1-DSI-TOUCH-A as its kit screen
- [C] [3D model of the screen](https://files.waveshare.com/wiki/10.1-DSI-TOUCH-A/10_1-DSI-TOUCH-A-20250702-3D.zip)
- [D] [Drawing and 3D model of the board](https://files.waveshare.com/wiki/ESP32-P4-WIFI6/ESP32-P4-WIFI6.zip), and its [circuit diagram](https://files.waveshare.com/wiki/ESP32-P4-WIFI6/ESP32-P4-WIFI6-datasheet.pdf)
- [E] [Blick Format Frame listing](https://www.dickblick.com/items/format-frame-8-x-10/)

## Frame depths from shop pages

Published figures for 8x10 frames, not our own measurements.

| Frame | Depth inside, mm |
|---|---|
| [Blick Emery](https://www.dickblick.com/items/blick-emery-gallery-wall-frame-white-8-x-10-with-easel-back/) | 8.7 |
| [Blick Theo](https://www.dickblick.com/items/blick-theo-frame-walnut-8-x-10/) | 11.1 |
| [Blick Simplon](https://www.dickblick.com/items/blick-simplon-frame-8-x-10-x-12-espresso/), [MCS Framatic](https://www.dickblick.com/items/mcs-framatic-frame-white-8-x-10-w5-x-7-opening-single-mat/) | 12.7 |
| [Blick Format](https://www.dickblick.com/items/format-frame-8-x-10/) | 15.9 |
| [Blick Wood Gallery](https://www.dickblick.com/items/blick-wood-gallery-frame-white-8-x-10/) | 38.1 |

## Guesses to replace

| Guess | Value in mm | How to settle it |
|---|---|---|
| Depth of your frame | 12.7 | Measure from the back of the glass to the back of the frame |
| Width of the frame itself | 15 | Measure from the opening to the outside edge |
| How far the card goes into the slot | 5.2 of 15 | Measure on the board |
| Space the ribbon cable needs to turn above its socket | 3 | Try it with the real cable |
| Length of a straight USB-C plug with the cable's first bend | 30 | Measure the cable you will use |

Not checked at all yet: which side the contacts of the ribbon cable must face after two folds, how warm the closed back gets, and Wi-Fi reception beside the metal edge of the screen.

## Files

| File | What it is |
|---|---|
| [params.py](params.py) | Every size, with its source |
| [mockup/make_template.py](mockup/make_template.py) | Makes the two paper templates |
| [holder/layout.py](holder/layout.py) | Checks the layout and draws [layout.pdf](holder/layout.pdf) |

The scripts need only Python.
