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
| Click is a springy arm on the leg | It also presses out the play |

## Cables

The frame uses the two cables that come with the screen.

| Cable | Length | Needs | Spare |
|---|---|---|---|
| Ribbon, 22 pins | About 200 mm | 163 mm in loose bends, in a deeper frame | 37 mm |
| Power, 2-pin to 4-pin | About 150 mm | 104 mm | 46 mm |

- **Red must go to V and black to G.** The wrong way round could damage the screen. Check it before you switch on
- **Do not fold the ribbon and do not pull it tight.** Waveshare says so in the [safety notes of the screen](https://www.waveshare.com/wiki/10.1-DSI-TOUCH-A)
- Which side its contacts have to face at the board is not checked

### Not solved yet: the way of the ribbon

Our first plan folded the ribbon flat. That was wrong. It also ran through a screw post of the screen, because only its length had been checked.

Both sockets stand upright, so the ribbon needs a loose bend at each end and two loose loops in between. A loop with a bend radius of 2.5 mm is 5.3 mm high. With 0.1 mm of air on both sides, the least it needs is:

| Place | Room now | Needs | Missing |
|---|---|---|---|
| Between the screen and the ring of the disc | 3.8 mm | 5.5 mm | **1.7 mm** |
| Under the two ribbon sockets of the board | 3.6 mm | 5.5 mm | **1.9 mm** |
| Above the ribbon socket of the screen, with 3 mm of straight cable | 5.0 mm | 5.8 mm | 0.8 mm |

A trial frame that is 2.5 mm deeper (29.5 mm instead of 27 mm) has room for it, with 0.6 mm to spare at the tightest place. The ribbon was compared there with our parts and with Waveshare's models of screen and board, on a computer only. That frame needs screws of 12 mm instead of 10 mm.

Waveshare's model also shows a raised plate on the back of the screen, 2.6 mm high, and a ridge near its lower edge, 1.7 mm high. The trial counts both.

### USB-C cable

The smallest bend is 19 mm, standing and on a wall.

## Standing

Worked out with `python3 scripts/stand.py`. The screen counts as 400 g, a guess.

| | Landscape | Portrait |
|---|---|---|
| Push on the picture that tips it, worst spot | 4.6 N | 3.1 N |
| Push from behind at the top that tips it | 1.5 N | 1.3 N |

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
| Plastic around each screw | Complete for all seven |
| Print files | Closed, flat on the bed, within 220 x 220 mm. The longest bridge is 12 mm, held on all sides. Nothing hangs free by more than 0.7 mm |

**Guessed and not measured:** the size of the USB-C plug, how far a card sticks out, how the ribbon bends, and the weight of the screen.

## Sources

- Screen: [product page](https://www.waveshare.com/10.1-dsi-touch-a.htm) with its drawing, and [3D model](https://files.waveshare.com/wiki/10.1-DSI-TOUCH-A/10_1-DSI-TOUCH-A-20250702-3D.zip)
- Board: [drawing and 3D model](https://files.waveshare.com/wiki/ESP32-P4-WIFI6/ESP32-P4-WIFI6.zip), [product page](https://www.waveshare.com/esp32-p4-wifi6.htm)
- Screw head: ISO 7045
