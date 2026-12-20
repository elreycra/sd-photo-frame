# Three looks to choose from

**Nothing has been printed or built.** These are computer drawings that show the outside and the main sizes. Ribs, catches and cable paths are drawn after a look is chosen.

![Classic, Slim and Photo corners, at the same scale](all-three.jpg)

| | Classic | Slim | Photo corners |
|---|---|---|---|
| Outside, mm | 279 x 197 | 252 x 171 | 283 x 201 |
| Depth, mm | 24 | 23 | 22 |
| Border around the picture, mm | 32 | 19 | 34 |
| Main board | Below the screen | Behind the screen | Below the screen |
| Printed parts | 7 | 7 | 11 |
| Screws, all M2.5 x 8 | 16 | 16 | 18 |
| Plastic, about | 330 g | 220 g | 345 g |
| Printing time, fast printer, about | 7 hours | 4 hours | 7 hours |
| Printing time, older printer, about | 16 hours | 11 hours | 17 hours |
| Smallest printer bed, mm | 212 x 212 | 176 x 176 | 193 x 193 |
| Joints on the front | Thin lines at the corners | Thin lines at the corners | Covered by the corner pieces |

Plastic and time are worked out from the shapes, not from a slicer. Expect them to be off by about a third either way.

## Classic

![Classic](classic.jpg)

Looks like a wooden picture frame with a mat. Four whole rails meet at the corners, where real frames have their joints too. A rail with slanted ends is up to 279 mm long and still fits a 220 mm printer, lying diagonally.

- The light inner edge is the same part as the rail. You swap the filament once while printing. Without the swap it has one colour.
- The rails print standing on their outer side, so the layer lines run along them, like wood grain.
- Catch: the corners have to fit well, or a gap shows.

## Slim

![Slim](slim.jpg)

The smallest, fastest and cheapest. It is smaller than a normal 8x10 frame, and the only one that also fits a 180 mm printer.

- The back slopes inwards, so from the side you mostly see an 11 mm edge.
- Catch: the board sits behind the metal back of the screen, which can weaken the Wi-Fi. That has to be tested first.
- Catch: the front is plain and flat, so small errors at the corners show the most.

## Photo corners

![Photo corners](corners.jpg)

The joints are the design. Four corner pieces hold plain rails, like the paper corners in an old photo album. Pick any two colours.

- The corner pieces lie over the ends of the rails, so small printing errors stay hidden.
- The rails are straight and simple. A broken or ugly part is quick to print again.
- Catch: it has the most parts and screws, and it looks playful, not traditional.

## The same for all three

- **One screwdriver, one screw size.** M2.5 fits the threads in the screen. The same screws cut their own thread in the plastic.
- **Back:** flat, in two parts. The joint is only visible from behind.
- **Leg:** plugs into a square socket. Turn it a quarter for portrait. Take it out to hang the frame, and nothing sticks out.
- **Wall:** two keyholes, one for landscape and one for portrait.
- **Card and USB-C:** in an opening in the back. The card slides out by hand. The cable leaves through a groove at the bottom edge, so it also works flat against a wall.
- **Heat:** slots above and below, and behind the board.

## Board below or behind the screen

| | Below | Behind |
|---|---|---|
| Narrowest even border | About 32 mm | About 19 mm |
| Depth | 22 to 24 mm | 23 mm |
| Wi-Fi | Antenna is beside the metal of the screen | Antenna is behind it, at its edge |

Behind saves border, not depth.

## Plastic

We suggest PETG. Prusa lists a heat resistance of about 70 to 90 °C for PETG and 50 to 60 °C for PLA in its [material guide](https://help.prusa3d.com/cs/materials) (Czech page, read through a search result). PLA is easier to print, but how warm the frame gets is not tested yet.

## Not worked out yet

- How the leg locks into its socket, and whether the frame stands steady
- What holds the main board in place
- Whether one screw size is strong enough everywhere
- Wi-Fi and heat, which need real parts

## Files

[looks.py](looks.py) draws all three inside Fusion, with the sizes of each look at the top. It takes the screen and board sizes from [params.py](../params.py). [sheets.py](sheets.py) puts the pictures together.
