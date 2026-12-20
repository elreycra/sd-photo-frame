# Design notes

Checked on a computer only. Sizes are in [params.py](params.py).

## Why it is built this way

| Choice | Why |
|---|---|
| 7 screws instead of 19 | The sketch had screws into plastic all around. Now the side rails reach over the screen's corner posts, and a tongue at each corner holds the top and bottom rail |
| Screws only into metal | Threads in plastic wear out, and the screen has threads already |
| Sides slope by 15 degrees | The frame stands on its whole edge and does not fall forwards. The rails also lie flat on this side while printing |
| Rails end 2.5 mm behind the back | Air and the cable have room on a wall, and the screw heads do not touch it |
| Board in its own tray | Walls that would need supports inside a rail print flat in a tray. The board hooks in at the bottom, and the back holds it at the top, so it needs no screws |
| Tray goes in from the inner side | The rails lean inwards, so it cannot drop in from behind |
| Disc and leg are two parts | Both print flat. On a wall the leg comes off and the disc keeps the hole closed |
| No separate name plate | A text pressed into the left back needs no extra part |
| 29.5 mm deep, not 27 mm | The ribbon cable needs the room for two loose loops, see [below](#the-way-of-the-ribbon) |
| Click is a springy arm on the leg | It also presses out the play |

## Cables

The frame uses the two cables that come with the screen.

| Cable | Length | Needs | Spare |
|---|---|---|---|
| Ribbon, 22 pins | About 200 mm | 179 mm in loose loops | 21 mm, the first loop takes it up |
| Power, 2-pin to 4-pin | About 150 mm | 104 mm | 46 mm |

- **Red must go to V and black to G.** The wrong way round could damage the screen. Check it before you switch on
- **Do not fold the ribbon and do not pull it tight.** Waveshare says so in the [safety notes of the screen](https://www.waveshare.com/wiki/10.1-DSI-TOUCH-A)

### The way of the ribbon

Both sockets stand upright, so the ribbon needs a loose bend at each end and two loose loops in between. The smallest bend has a radius of 2.5 mm, so a loop is 5.3 mm high. With 0.1 mm of air on both sides it needs:

| Place | Room | Needs |
|---|---|---|
| Between the screen and the ring of the disc | 6.3 mm | 5.5 mm |
| Under the two ribbon sockets of the board | 6.1 mm | 5.5 mm |
| Above the ribbon socket of the screen, with 3 mm of straight cable | 7.5 mm | 5.8 mm |

`scripts/ribbon.py` works out the way, and `ribbon()` in `scripts/check.py` compares it with every part, once as drawn and once with the whole cable used up. The radius is our choice. Waveshare gives no number.

### Which side the contacts are on

**Not proven. The test on the table decides.** The circuit diagram and the 3D models do not show it. Waveshare's photos show the same kind of socket on both, with a gold comb on one side and a dark latch on the other:

| Socket | The gold comb is on the side towards | Source |
|---|---|---|
| Screen | The middle of the screen | [Photo of the back](https://www.waveshare.com/media/catalog/product/1/0/10.1-dsi-touch-a-4_4.jpg) |
| Board, DISPLAY | The USB-C socket | [Photos of the board](https://docs.waveshare.com/ESP32-P4-WIFI6) |

In the frame these two sides point in opposite directions. The ribbon has its contacts on opposite faces ("opposite sides" on the [product page](https://www.waveshare.com/10.1-dsi-touch-a.htm)), and our way does not turn it over. So it should fit as drawn. If the table test shows something else, the way of the ribbon has to change.

### USB-C cable

The smallest bend is 20 mm, standing and on a wall.

## Screws

All seven are M2.5 x 12 mm and go through the same thickness of plastic, 9.2 mm. `grip()` in `scripts/check.py` measures it at each screw.

| Case | In the thread | Left to the bottom of the 4.2 mm thread |
|---|---|---|
| As drawn | 2.8 mm | 1.4 mm |
| Back and tab both print 0.2 mm too thin, and 0.1 mm of play closes | 3.3 mm | 0.9 mm |
| The same, and the screw is 0.35 mm too long, a guess | 3.65 mm | 0.55 mm |

## Standing

Worked out with `python3 scripts/stand.py`. The screen counts as 400 g, a guess.

| | Landscape | Portrait |
|---|---|---|
| Push on the picture that tips it, worst spot | 4.7 N | 3.2 N |
| Push from behind at the top that tips it | 1.5 N | 1.4 N |

A swipe is about 0.8 to 1.2 N ([13 people](https://pubmed.ncbi.nlm.nih.gov/28314216/), read through a search result). The frame needs about 14 cm of shelf.

## What was checked

On a computer only. `scripts/check.py` runs inside Fusion, the others need only Python.

| Check | Result |
|---|---|
| Building it step by step, as in the [README](README.md#3-build-it) | No part is in the way |
| Finished frame, both ways up, with the cable, standing and on a wall | No part is in the way |
| Card out with a 15 mm finger, plug in place | Free |
| Turning the leg | Free. Only its springy tip presses on the back, on purpose |
| Waveshare's own 3D models of screen and board | Free. A part put in the wrong place on purpose was found |
| Ribbon cable on its way, against all our parts and Waveshare's models | Free, as drawn and with the whole cable used up. A back placed 5 mm too close on purpose was found |
| Plastic around each screw | Complete for all seven |
| Room below each screw | At least 0.9 mm when the plastic prints 0.2 mm too thin |
| Print files | Closed, flat on the bed, within 220 x 220 mm. The longest bridge is 12 mm, held on all sides. Nothing hangs free by more than 0.7 mm |

**Guessed and not measured:** the size of the USB-C plug, how far a card sticks out, how stiff the ribbon is and how tightly it may bend, and the weight of the screen.

## Sources

- Screen: [product page](https://www.waveshare.com/10.1-dsi-touch-a.htm) with its drawing, and [3D model](https://files.waveshare.com/wiki/10.1-DSI-TOUCH-A/10_1-DSI-TOUCH-A-20250702-3D.zip)
- Board: [drawing and 3D model](https://files.waveshare.com/wiki/ESP32-P4-WIFI6/ESP32-P4-WIFI6.zip), [product page](https://www.waveshare.com/esp32-p4-wifi6.htm)
- Screw head: ISO 7045
