# Classic, around the Guition all-in-one unit (on hold)

**On hold since 2026-12-20.** This is a sketch for the Guition unit only. That unit has a camera and microphones built in, and the parts are being chosen again. Nothing new is drawn here until that is settled. The sketches for the separate screen and board are in [looks-waveshare](../looks-waveshare/README.md).

**The owner chose Classic on 2026-12-20, before the unit changed.** This page shows it again, built around the Guition JC8012P4A1 from [decision 7](../../../docs/decisions/0007-all-in-one-screen.md). Slim and Photo corners are ideas for later styles. They were drawn around the unit too, only to compare, and nothing more is planned for them now.

**Not decided yet:** the stand, and when to draw the frame in full.

**These are sketches. Nothing has been printed or built, and nobody here has held the unit yet.** Catches, ribs and rounded edges are not drawn.

![Classic, both ways up and from behind](classic.jpg)

## Compared with the other two looks

![Three looks, both ways up](all-three.jpg)

| | Classic | Slim | Photo corners |
|---|---|---|---|
| Outside, mm | 283 x 201 | 256 x 175 | 283 x 201 |
| Depth without the leg, mm | 33 | 29 | 31 |
| Border around the picture, mm | 34 | 21 | 34 |
| Printed parts | 6 | 6 | 10 |
| Screws | 6 | 6 | 6 |
| Plastic, about | 290 g | 210 g | 300 g |
| Printing time, fast printer, about | 6 hours | 4 hours | 6 hours |
| Printing time, older printer, about | 14 hours | 10 hours | 15 hours |
| Smallest printer bed, mm | 212 x 212 | 206 x 206 | 206 x 206 |

Plastic and time are worked out from the shapes, not from a slicer. Expect them to be off by about a third either way.

**Classic** looks like a wooden frame with a mat. The light inner edge is a change of filament while printing. The corners have to fit well, or a gap shows.

| | |
|---|---|
| ![Slim](slim.jpg) | **Slim.** Smallest and cheapest. The corners are now square, so that the rails print without supports. In portrait the cable leaves only 15 mm above the table |
| ![Photo corners](corners.jpg) | **Photo corners.** The corner pieces cover the ends of the rails, so small printing errors stay hidden. Most parts, and it looks playful |

## What the new unit changes

| | Waveshare screen and board | All-in-one unit |
|---|---|---|
| Printed parts, Classic | 8 | 6 |
| Screws, Classic | 19 | 6 |
| Cables inside | 2 | None |
| Depth, Classic | 24 mm | 33 mm |

**Six screws is as low as we suggest.** The unit has six threaded posts, and each screw does several jobs: it holds the rails, the unit and the back together. With fewer, the rails would be loose in the middle. Clips could replace some screws, but they wear out when the frame is opened often.

How it goes together: take the unit's back cover off by hand, push the rails onto the unit from its four sides, put the back on, and turn in six screws. Then click the leg in.

## Getting the card out

![Taking the card out, both ways up](card-and-cable.jpg)

| | Leave the unit's cover on | Our back replaces the cover |
|---|---|---|
| Card by hand | No. The maker's pictures show a slit near the slot, but the slot looks several millimetres further in. The [manual](https://manuals.plus/ae/1005009147577522), read through a search result, says to take the cover off | Yes. A finger fits in from behind, both ways up |
| Bare electronics | Covered | Covered. Around the card there is a wall with a hole just big enough for the card |
| Depth | The same | The same. Maybe 3 mm less once we have measured the unit |
| Building | One step less | The cover comes off by hand, once |
| Risk | Changing the card means opening the frame | The Wi-Fi antenna may be stuck to the cover. Then it has to move too |

**We suggest replacing the cover.** It is the only way that meets the rule that the card comes out by hand, without opening the frame. Our back also fits over the unit with its cover on, if you leave out the wall at the card.

The unit sits upside down compared with the maker's pictures. That puts the card opening at the bottom, away from the leg. The firmware has to turn the picture by 180 degrees.

## The stand

![Turning the stand, and hanging it up](turning.jpg)

**This turning leg is our suggestion. The owner has not decided on the stand yet.**

It is now one part and needs no screws. Its round end has three claws that go into the back and hold it there. Turn it a quarter to change between landscape and portrait. It only comes out in a position that is never used for standing, so it cannot fall out or get lost by accident.

On a wall the leg comes off and a small printed cap closes the hole. Print the cap only if you hang the frame up. The rails then stay 6 mm or more away from the wall, so the cable fits behind them and the warm air can leave.

The earlier idea of a leg that is pulled out and plugged in again is in the [older sketches](../looks-waveshare/README.md#turning-the-stand).

## Does it work both ways up?

Worked out on a computer with `python3 stand.py`, and checked in Fusion with the leg, cable, table and a finger in place. Not tested on a real frame. The table shows the weakest of the three looks.

| Check | Landscape | Portrait |
|---|---|---|
| Push on the picture that tips it, worst spot | 5.6 N | 3.3 N |
| Push from behind at the top that tips it forward | 1.3 N | 1.2 N |
| Card comes out by hand with the cable plugged in | Yes | Yes |
| Cable squeezed under the frame | No | No, it leaves 29 mm above the table, 15 mm with Slim |
| Tightest bend in the cable, radius | 20 mm | 20 mm |
| Leg hits the cable while turning | No | No |
| Air openings covered | No | No |

- **Steadier than before**, because the unit is heavier. A tap takes about 0.5 N, a swipe up to 1.2 N and spreading two fingers about 2 N ([13 people](https://pubmed.ncbi.nlm.nih.gov/28314216/), read through a search result).
- **Weight:** 760 to 850 g in total. A shop lists [about 550 g](https://www.laskakit.cz/en/guition-jc8012p4a1c-esp32-p4-c6-m5-vyvojovy-modul-s-displejem-10-1--800x1280/) for the unit.
- **Heat:** the unit uses [about 700 mA at 5 V](https://www.guition.com/esp32p4-display-module/10-1-inch-esp32p4-display-module), so about 3.5 W. We only checked that the air openings stay free. How warm it gets is not known.
- **Space:** it needs a shelf about 15 cm deep.

## What is known and what is guessed

All sizes of the unit are in [unit.py](../unit.py), each with its source. We found the maker's drawing in [this collection of the maker's files](https://github.com/Massmore/GuitionP4_10.1_JC8012P4A1C_SKU-0249-6/tree/main/3-Structure_Diagram). It has no licence, so we only read numbers from it.

| Known from the maker's drawing | Measured off a photo, about 2 mm | Guessed |
|---|---|---|
| Outside 242.8 x 158.7 mm, depth 22.51 mm | Where the card slot is | How high the board, card and plugs sit |
| Six posts, 15 mm from the edges | Where the three USB-C plugs are | How deep the screw threads are |
| The box on the back, 138.35 x 93.5 mm | Where the warm chip is | How far a card sticks out |
| Picture 216.58 x 135.36 mm | | Which of the three plugs takes the power |

The picture is not quite in the middle of the unit: about 1.4 mm sideways and 1.2 mm up or down. The border is drawn even around the picture. Which way it is off is a guess.

People have published stands and wall mounts for this unit. Those sites do not allow automated reading, so we did not see the files or their licences, and nothing was copied. One search result says a [wall mount](https://makerworld.com/en/models/2027800-guition-10-1-esp32p4-jc8012p4a1c-wall-mount) uses six M2.5 x 8 screws. Our sketch uses M2.5 x 10.

## An idea for a first test print

One corner of Classic as a small test piece. It shows whether the joint at the corner closes well, which is the weak spot of this look, and it uses little plastic. It is not drawn yet. The rest waits until the first unit has been measured, so that nothing has to be drawn twice.

## Check on the first unit

1. Where the Wi-Fi antenna is. One shop lists a [connector for an external antenna](https://www.laskakit.cz/en/guition-jc8012p4a1c-esp32-p4-c6-m5-vyvojovy-modul-s-displejem-10-1--800x1280/), so it may be stuck to the cover
2. Whether the unit starts by itself when the power is plugged in. The same shop says it has a power button, and our back would cover that button
3. The guessed sizes above, before anyone buys screws
4. Whether a finger can push the card in and pull it out
5. Heat after 8 hours

## Files

| File | What it does |
|---|---|
| [../unit.py](../unit.py) | All sizes of the unit and the cable, with their sources |
| [looks.py](looks.py) | Draws the looks inside Fusion, checks clearances, makes the pictures |
| [stand.py](stand.py) | Sizes of the back and the stand, tipping and the path of the cable. Plain Python |
| [sheets.py](sheets.py) | Puts the pictures together. Python with Pillow |
