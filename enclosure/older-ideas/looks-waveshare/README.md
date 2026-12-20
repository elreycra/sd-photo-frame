# Three looks around the Waveshare screen and board

These are the backup parts in [decision 7](../../../docs/decisions/0007-all-in-one-screen.md). The parts are being chosen again, so this version may come back. The sketches for the Guition unit are in [looks](../looks/README.md).

**The owner chose Classic on 2026-12-20.** The other two stay here as ideas for later styles. The stand is not decided yet.

**These are sketches. Nothing has been printed or built.** They show the outside, the main sizes and how the stand works. Ribs, catches and cable guides are not drawn yet.

![Three looks, both ways up](all-three.jpg)

| | Classic | Slim | Photo corners |
|---|---|---|---|
| Outside, mm | 283 x 201 | 252 x 171 | 283 x 201 |
| Depth without the leg, mm | 24 | 23 | 22 |
| Border around the picture, mm | 34 | 19 | 34 |
| Main board | Below the screen | Behind the screen | Below the screen |
| Printed parts, with the turning leg | 8 | 8 | 12 |
| Screws, all M2.5 x 8 | 19 | 19 | 21 |
| Plastic, about | 340 g | 225 g | 340 g |
| Printing time, fast printer, about | 7 hours | 4.5 hours | 7 hours |
| Printing time, older printer, about | 16 hours | 11 hours | 17 hours |
| Smallest printer bed, mm | 211 x 211 | 179 x 179 | 182 x 182 |
| Joints on the front | Thin lines at the corners | Thin lines at the corners | Covered by the corner pieces |

Plastic and time are worked out from the shapes, not from a slicer. Expect them to be off by about a third either way. The borders are even all around, so every look works the same way in landscape and portrait.

## Classic

![Classic](classic.jpg)

Looks like a wooden picture frame with a mat. Four whole rails meet at the corners, where real frames have their joints too.

- The light inner edge is the same part as the rail. You swap the filament once while printing. Without the swap it has one colour.
- The rails print standing on their outer side, so the layer lines run along them, like wood grain.
- Catch: the corners have to fit well, or a gap shows.

## Slim

![Slim](slim.jpg)

The smallest, fastest and cheapest, but smaller than a normal 8x10 frame.

- Catch: the board sits behind the metal back of the screen, which can weaken the Wi-Fi. That has to be tested first.
- Catch: the front is plain and flat, so small errors at the corners show the most.
- Catch: in portrait the cable leaves halfway up the back, so you see more of it. In landscape it passes under the leg.

## Photo corners

![Photo corners](corners.jpg)

The joints are the design. Four corner pieces hold plain rails, like the paper corners in an old photo album. Pick any two colours.

- The corner pieces lie over the ends of the rails, so small printing errors stay hidden.
- The rails are straight and simple. A broken or ugly part is quick to print again.
- Catch: it has the most parts and screws, and it looks playful, not traditional.

## Turning the stand

![Two ways to turn the stand](stands.jpg)

Both work with all three looks. The stand sits equally far from the bottom edge both ways, so the same leg fits landscape and portrait.

| | A. Turning leg | B. Pull-out leg |
|---|---|---|
| How | Lift the frame, turn the leg a quarter until it clicks | Pull the leg out, turn it, plug it in again |
| Hands | One holds the frame, one turns | The same, plus getting the leg back into its hole |
| Steady | Same footprint. The disc needs a little play to turn, about half a millimetre at the foot | Same footprint. Sits tight if the catch is tight |
| Printing | Two small parts and three screws | One part, no screws |
| Losing it | Stays on. The leg only comes off to hang the frame on a wall | Loose in your hand every time |
| Breaking it | The click bends a long tongue a little | The catch bends hard every time. If it snaps, print a new leg |

**We suggest A, the turning leg.** It is the easier one for someone who did not build the frame, and it cannot get lost between two positions. It costs one more small part and three screws.

In A the round disc cannot fall out, because its rim is behind the back. It stops at both ends, so it cannot be turned the wrong way. In B the lower edge hooks in and the upper edge clicks, because the weight of the frame always pulls at the lower edge.

## Does it work both ways up?

Worked out on a computer with `python3 stand.py` and checked in Fusion with the leg, cable and table in place. Not tested on a real frame.

| Check | Landscape | Portrait |
|---|---|---|
| Push on the picture that tips it, worst spot | 4.5 N | 2.6 N |
| Push from behind at the top that tips it forward | 1.1 N | 1.0 N |
| Card comes out with the cable plugged in | Yes | Yes |
| Cable squeezed under the frame | No | No, it leaves the back 28 mm above the table, 116 mm with Slim |
| Tightest bend in the cable | 25 mm radius | 25 mm radius |
| Heat slots covered by the leg or the table | No | No |
| Leg hits the cable while turning | No | No |

![Card and cable, both ways up](card-and-cable.jpg)

- **Touching the screen:** one study measured about 0.5 N for a tap, 0.8 to 1.2 N for a swipe and 2 N for spreading two fingers ([13 people](https://pubmed.ncbi.nlm.nih.gov/28314216/), read through a search result). So taps and swipes are safe. A hard two-finger spread at the very top in portrait comes close. On a smooth table the frame may slide before it tips.
- **Falling forward:** the first sketches stood on their back edge and would have fallen forward at a nudge of only about 0.3 to 0.5 N. Now all four sides slope by 15 degrees, the same as the frame leans, so it stands flat on its whole edge.
- **Cable:** the first sketches led it out through the bottom edge, where it would have been squeezed. Now it leaves through the back in one wide curve.
- **Space:** the frame needs a shelf about 14 cm deep.
- **Weight used:** 640 to 765 g. The screen counts as 400 g, a careful guess, because Waveshare lists [493 g](https://www.waveshare.com/10.1-dsi-touch-a.htm) and may include the box.

## The same for all three

- **One screwdriver, one screw size.** M2.5 fits the threads in the screen. The same screws cut their own thread in the plastic.
- **Back:** flat, in two parts. The joint is only visible from behind.
- **Wall:** two keyholes, one for landscape and one for portrait. Nothing sticks out once the leg is off. Grooves lead the cable to the bottom edge.
- **Card and USB-C:** in an opening in the back. The card slides out by hand.

## Board below or behind the screen

| | Below | Behind |
|---|---|---|
| Narrowest even border | About 34 mm | About 19 mm |
| Depth | 22 to 24 mm | 23 mm |
| Wi-Fi | Antenna is beside the metal of the screen | Antenna is behind it, at its edge |

Behind saves border, not depth.

## Plastic

We suggest PETG. Prusa lists a heat resistance of about 70 to 90 °C for PETG and 50 to 60 °C for PLA in its [material guide](https://help.prusa3d.com/cs/materials) (Czech page, read through a search result). PLA is easier to print, but how warm the frame gets is not tested yet.

## Not worked out yet

- Flat against a wall, the heat slots in the back are covered. It needs a small gap or slots in the edges
- The exact shape of the click, and how the leg hooks onto the disc
- What holds the main board in place
- Whether one screw size is strong enough everywhere
- Wi-Fi and heat, which need real parts

## Files

| File | What it does |
|---|---|
| [looks.py](looks.py) | Draws all looks and both stands inside Fusion, checks clearances, makes the pictures |
| [stand.py](stand.py) | Sizes of the stand, tipping and the path of the cable. Plain Python |
| [sheets.py](sheets.py) | Puts the pictures together. Python with Pillow |

The screen and board sizes come from [params.py](../params.py).
