# Notes on the version for a store-bought frame

This version goes inside an ordinary 8x10 frame from a shop. It stays as an extra. The main design is now a fully printed frame, see [README.md](../README.md) and the [three looks](looks/README.md).

**Nothing has been printed or fitted yet.** Everything here was checked on a computer only, against Waveshare's drawings and 3D models. No part has been bought. The sizes are in [params.py](params.py).

## State

| Step | State |
|---|---|
| Paper mock-up and mat cutting template | Ready to print: [Letter](mockup/mat-template-letter.pdf), [A4](mockup/mat-template-a4.pdf) |
| Layout for the separate screen and board | Drawn: [layout.pdf](holder/layout.pdf) |
| Holder, back cover, stand, clips, printable mat | First version drawn in Fusion. Ready for a test print once a real frame is measured |

Pictures: [front](pictures/front-landscape.png), [front, portrait](pictures/front-portrait.png), [back](pictures/back-landscape.png), [back, portrait](pictures/back-portrait.png), [inside](pictures/inside.png), [card opening](pictures/card-opening.png).

## Layout

The main board does not go behind the screen. It lies in the 28 mm strip below it, hidden by the mat.

- **Card:** the underside of the board faces the back. The card lies in an opening of the back cover, about 5 mm deep, and slides out sideways. No tools needed.
- **USB-C:** next to the card, in the same opening, which is 49 x 22 mm. A straight plug fits inside it and the cable leaves towards the back. Two slots beside it take a cable tie.
- **Screen:** turned by 180 degrees, so its sockets are on the side of the board. The firmware may have to turn the picture.
- **Holder:** a ring that fills the frame opening and keeps the screen in the middle, in two halves.
- **Back cover:** in two parts, screwed to the holder and to the four M2.5 screw posts at the corners of the screen. Slots let heat out.
- **Stand:** one part for landscape and portrait. Turn it a quarter and use the same four screws. In portrait the USB-C side is down.
- **Clips:** four, screwed to the back of a wooden frame. They only work if the cover sticks out of the frame.
- **Depth:** 19.5 mm from the lip of the frame to the back of the cover, mat included and the frame's glass taken out. In a frame 12.7 mm deep inside, 6.8 mm sticks out at the back.
- **Visible mat:** about 13 mm at the short ends and 28 mm along the long sides.

### Cables

Waveshare's page lists them with the screen, see [decision 4](../../docs/decisions/0004-screen-and-frame.md).

| Cable | Length | Path in our layout | Spare |
|---|---|---|---|
| 22-pin ribbon | About 200 mm | 171 mm | 29 mm |
| Power, 2-pin to 4-pin | About 150 mm | 97 mm | 53 mm |

The 12 cm display cable on the same list is too short for this layout. Before the screen was turned, the power cable had only 12 mm to spare.

## Parts to print

All fit a 220 x 220 mm printer and need no supports. The files in [print/](print) already lie the right way round.

| File | How many | Size on the printer, mm | Plastic if solid |
|---|---|---|---|
| [holder-a](print/holder-a.stl) | 1 | 101.2 x 201.5 x 15.5 | 35 cm3 |
| [holder-b](print/holder-b.stl) | 1 | 151.2 x 201.5 x 15.5 | 42 cm3 |
| [cover-a](print/cover-a.stl) | 1 | 81.2 x 201.5 x 7.2 | 38 cm3 |
| [cover-b](print/cover-b.stl) | 1 | 171.2 x 201.5 x 7.2 | 76 cm3 |
| [stand](print/stand.stl) | 1 | 137.8 x 83.0 x 50.0 | 50 cm3 |
| [frame-clip](print/frame-clip.stl) | 4 | 21.0 x 9.8 x 14.0 | 1 cm3 each |
| [mat-to-print-a](print/mat-to-print-a.stl), [b](print/mat-to-print-b.stl) | 1 each, only without a card mat | 126.4 x 202.0 x 1.5 | 17 cm3 each |

The printed mat has a visible joint in the middle. A card mat looks better.

Screws: 13 of M3 x 10 (9 for the cover, 4 for the stand), 4 M3 nuts, 4 of M2.5 x 10 into the screen, and 4 wood screws of about 3 x 10 for the clips. The M2.5 screws go about 2.8 mm into threads that are 4.2 mm deep. Do not use longer ones.

## What was checked on the computer

| Check | Result |
|---|---|
| Our parts and the stand-ins against each other | No overlaps |
| Waveshare's own models of the screen and board against our parts | No overlaps, also with the board pushed to each side within its play |
| Same checks with a board placed wrongly on purpose | Found, so the checks work |
| Frame depth 8.7 and 15.9, frame opening about 1 mm larger and smaller, thicker mat and cover | Model still builds, no overlaps. All put back |
| STL files | Closed, fit the printer, nothing hangs in the air |
| Layout and cable lengths, `python3 holder/layout.py` | All 14 pass |

The tightest places are the card sliding past a 7 mm thick plug (0.5 mm) and the board to the cover (0.6 mm).

**Not checked:** which side the contacts of the ribbon cable must face after two folds, how warm the closed back gets, Wi-Fi beside the metal edge of the screen, whether the stand is steady, and how strong the parts are.

### Known limits

1. **Use the board without soldered pins,** the plain `ESP32-P4-WIFI6`. The `-M` version has 11 mm pins on the side where the card is, and they do not fit.
2. **Deep frames need another way to hold the cover.** In a frame 38 mm deep the cover sits 18.6 mm inside, so the clips and the stand do not fit.
3. **BOOT and RESET face the mat** and cannot be reached once assembled.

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
| Depth of your frame | 12.7 | Take the glass out. Measure from the inside of the front lip to the back of the frame |
| Width of the frame itself | 15 | Measure from the opening to the outside edge |
| How far the card goes into the slot | 5.2 of 15 | Measure on the board |
| Space the ribbon cable needs to turn above its socket | 3 | Try it with the real cable |
| Length of a straight USB-C plug with the cable's first bend | 30 | Measure the cable you will use |

## Files

| File | What it is |
|---|---|
| [params.py](params.py) | Every size, with its source |
| [mockup/make_template.py](mockup/make_template.py) | Makes the two paper templates |
| [holder/layout.py](holder/layout.py) | Checks the layout and draws [layout.pdf](holder/layout.pdf) |
| [fusion/photo-frame.f3d](fusion/photo-frame.f3d) | The editable 3D model |
| [fusion/](fusion/README.md) | How to change the model, and the scripts that build, check and export it |
| [step/](step) | Every printed part as STEP, in its place in the frame |
| [print/](print) | Every printed part as STL, ready for the printer |

`params.py`, the two layout scripts and `fusion/stl.py` need only Python. The other scripts in `fusion/` run inside Fusion.
