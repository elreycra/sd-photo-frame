# Print and build the frame

![The finished frame in landscape](classic/pictures/finished-landscape.jpg)

A picture frame for your own photos, printed at home and held together by seven screws. It stands in landscape or portrait on a leg that clicks, and it can hang on a wall. No soldering, glue or drilling.

**Nobody has printed it yet.** Everything was checked on a computer only, so print the [small fit test](#1-print-the-fit-test) first. All pictures here are computer drawings, not photos.

![All parts, pulled apart](classic/pictures/exploded.jpg)

## What you need

- A 3D printer with a bed of 220 x 220 mm or more
- About 345 g of PETG in the main colour and 32 g in a light colour
- **7 screws, M2.5 x 12 mm**, pan head with a cross. Use exactly this length: shorter ones hardly grip, longer ones can damage the screen
- A small Phillips screwdriver, size PH1
- Screen, board, card and power supply from the [shopping list](../hardware/shopping-list.md)
- Two strips of household tape

PETG copes better with warmth than PLA. How warm the frame gets is not tested yet.

## 1. Print the fit test

![Four small test pieces](classic/pictures/fit-test.jpg)

[fit-test.stl](classic/stl/fit-test.stl) takes about 20 minutes on a fast printer and 45 on an older one. It shows whether your printer is exact enough before you spend a day on the big parts.

| Try this | Good | If not |
|---|---|---|
| Push the two corner pieces together | They slide in by hand and close without a gap | Too tight: turn down the flow a little, or sand the tongue. Open only at the outer tip: the first layer is squeezed too wide |
| Put the hooks of the leg piece into the two windows and push | It clicks and stays in | Check that the first layer is not squeezed too wide |
| Put a screw through the hole | It drops through | Turn a 3 mm drill bit in it by hand |

## 2. Print the parts

Print each file once. They already lie the right way round, so do not let the slicer turn them over.

| File | Lies on the bed with | Walls | PETG | Fast printer | Older printer |
|---|---|---|---|---|---|
| [rail-top](classic/stl/rail-top.stl) | Its sloping outside | 2 | 45 g | 0.9 h | 2.2 h |
| [rail-bottom](classic/stl/rail-bottom.stl) | Its sloping outside | 2 | 44 g | 0.9 h | 2.2 h |
| [rail-left](classic/stl/rail-left.stl) | Its sloping outside | 3 | 47 g | 0.9 h | 2.3 h |
| [rail-right](classic/stl/rail-right.stl) | Its sloping outside | 3 | 46 g | 0.9 h | 2.2 h |
| [back-left](classic/stl/back-left.stl) | The outside of the back | 2 | 51 g | 1.0 h | 2.5 h |
| [back-right](classic/stl/back-right.stl) | The outside of the back | 2 | 60 g | 1.2 h | 2.9 h |
| [board-tray](classic/stl/board-tray.stl) | Its floor | 2 | 7 g | 0.1 h | 0.3 h |
| [disc](classic/stl/disc.stl) | The side with the two windows | 3 | 14 g | 0.3 h | 0.7 h |
| [leg](classic/stl/leg.stl) | One of its flat sides | 3 | 63 g | 1.2 h | 3.0 h |
| **Together** | | | **377 g** | **7.5 h** | **18 h** |

These are estimates from the shapes, not from a slicer. They may be off by a third.

- **Settings:** layers of 0.2 mm, 15 percent filling
- **Supports off.** The longest bridge is 12 mm, inside the disc, and it rests on all four sides
- **Skirt and brim off.** If a corner lifts off the bed, add a thin brim. Next to the long rails there is only room for 2 mm, so check that the line your printer draws before it starts does not cross them
- **Start with the disc and the right back.** Press the disc in as in step 1 of the build. The fit test cannot show this snap, and you find out before the long prints

**The long rails on your printer**

| Bed | What to do |
|---|---|
| 220 x 220 mm or larger, square | Nothing. They lie from corner to corner and fill 215 x 215 mm |
| 250 x 210 mm, such as the Prusa MK3 and MK4 | Turn both by 7 degrees clockwise, seen from above. Then they fill 235 x 192 mm |
| 180 x 180 mm | They do not fit |

### The light inner edge

![Where to swap the filament](classic/pictures/colour-swap.jpg)

Swap to the light colour **at a height of 19.1 mm** in all four rails. Slicers call this a colour change or a filament change. It also works by hand, with a pause. Skip it for a frame in one colour.

### A message for a gift

The left half of the back has a large empty area. With the text tool of your slicer you can press a few words into its outside, about 0.6 mm deep, for example "For Grandma, with love". To change the text later, print only this part again. We have not tried this yet.

## 3. Build it

Plan about an hour. Install the software on the board before you start, because its small buttons are hard to reach later. Work on a soft cloth. Left and right are meant as seen from the back.

1. Press the disc into the ring of the right back until it snaps in. The side with the two windows goes through the hole.

   ![Disc goes into the right back](classic/pictures/step-1.jpg)

2. Slide the tray into the bottom rail, between the two ribs.

   ![Tray goes into the bottom rail](classic/pictures/step-2.jpg)

3. You have already tested the parts on the table. Now lay both long rails face down, a few millimetres too far apart. Lay the screen in, face down, with its two sockets on the right. Then push the rails together.

   ![Screen goes between the long rails](classic/pictures/step-3.jpg)

4. Slide in the side rails. Their tongues go into the long rails, and their holes end up over the screw posts of the screen.

   ![Side rails slide in](classic/pictures/step-4.jpg)

5. **The power is off and the USB-C plug is out.** Hold the board in your hand and plug in both cables, the same way round as in your [test on the table](../docs/build-guide.md#3-wake-it-up-on-the-table).

   - **Two-wire cable:** red goes to V and black to G, see [the note on cables](NOTES.md#cables)
   - **Wide cable:** at the board, use the socket marked DISPLAY, not the one marked CAMERA. Open the latch, push the cable in, close the latch

   **Lay the wide cable in two loose loops,** as in the picture. You look from the other long side there.

   - **First loop, at the screen:** the cable leaves its socket towards the near short side, turns back and runs down to the tray
   - **Second loop, under the board:** it turns back once more and goes up into its socket
   - Both loops stay round, about 5 mm high. **Do not fold the cable and do not pull it tight.** If some is left over, make the first loop longer
   - If your cable only reaches its socket with a twist, stop and tell us. There is no room for a twist

   Slide the lower edge of the board into the tray at a slant, under the lip, then lay it down.

   ![Board goes into the tray at a slant](classic/pictures/step-5.jpg)

6. Put on both halves of the back. Start all seven screws by hand, then tighten them gently. If one does not find its thread, loosen the others and move that half a little: each hole has 0.35 mm of play all around.

   ![Both halves of the back and seven screws](classic/pictures/step-6.jpg)

7. Push in the card and the USB-C plug. Leave the power supply out of the wall socket for now.

   ![Card and USB-C plug](classic/pictures/step-7.jpg)

8. Put the hooks of the leg into the two windows and push it up until it clicks.

   ![Leg goes into the disc](classic/pictures/step-8.jpg)

9. Stand the frame up and plug the power supply into the wall. The screen says hello and leads you through the rest.

   ![The frame stands and says hello](classic/pictures/step-9.jpg)

## 4. Use it

**Landscape or portrait:** lift the frame and turn the leg a quarter, until it clicks again. In portrait the side with the cable is down.

| ![Turning the leg](classic/pictures/turn-leg.jpg) | ![The finished frame in portrait](classic/pictures/finished-portrait.jpg) |
|---|---|

**The card** comes out with your fingers, standing or hanging, with the cable plugged in.

**On a wall:** slide the leg down and take it out. The frame hangs on one screw with a head of up to 8.5 mm and a shaft of up to 4 mm. Leave the head 6 mm away from the wall. There is one keyhole for landscape and one for portrait, and a gap in the edge for the cable.

## 5. Take it apart

1. Unplug the cable and take the card out
2. Push the top of the leg towards the frame, slide it down and lift it out
3. Turn out the seven screws and lift off both halves of the back
4. Tilt the board out of its tray and unplug both cables
5. Pull the side rails off to the left and right, then the long rails

No part is glued, so you can print a broken one again and swap it.

## What only a real print can show

- Whether the corners close without a gap
- Whether the click feels right, and still does after many turns
- Whether the disc snaps in and stays in
- How warm the frame gets, and how good the Wi-Fi is
- Whether the real screen, board and cables have the sizes we were given

If you build one, please tell us how it went.

## Change it

| File | What it is |
|---|---|
| [classic.f3d](classic/classic.f3d) | The Fusion model. Every size has a name under Modify > Change Parameters |
| [classic.step](classic/classic.step) | The whole frame, for other programs |
| [params.py](params.py) | Every size, with where it comes from |
| [scripts](scripts) | Draw, check, export and picture the frame. Each one says at the top how to run it |
| [NOTES.md](NOTES.md) | Why it is built this way, what was checked, and the sources |
| [older-ideas](older-ideas/README.md) | Earlier versions. Not needed |

3D parts and pictures: CC BY 4.0. Scripts: MIT. See [decision 9](../docs/decisions/0009-licences.md).
