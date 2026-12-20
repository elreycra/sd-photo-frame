# Enclosure

**Goal:** a picture frame for the screen that anyone can print and put together with one screwdriver. See [decision 6](../docs/decisions/0006-printed-kit.md).

**State:** on hold until the screen and board are settled. The owner chose the Classic look on 2026-12-20. The stand is not decided, we suggest the turning leg. Classic is sketched for both options: around the [Guition all-in-one unit](older-ideas/looks/README.md), and around the [Waveshare screen and board](older-ideas/looks-waveshare/README.md). Nothing has been printed.

## Parts

- **Front:** printed in pieces, because it is larger than most printers. The joints are hidden or part of the design
- **Back:** replaces the back cover of the all-in-one unit, lets heat out, and leaves the card and USB-C reachable
- **Leg and wall mount:** for landscape and portrait. The owner picks the direction in the app and turns the leg to match

## Order of work

1. Choose a look. Done: Classic
2. Measure the first unit and correct [unit.py](older-ideas/unit.py)
3. Draw the chosen look in full, with every size as a named parameter
4. Print it, fit the real unit, and improve it
5. Offer more than one style

## Rules

- Outside within about 285 x 235 mm
- Every part prints on a 220 x 220 mm printer without supports
- One screwdriver. No soldering, glue, drilling or melted-in inserts
- One or two screw sizes that are sold everywhere
- Nothing sticks out at the back when it hangs on a wall
- The card comes out without tools
- It can be taken apart again
- It works just as well upright. The stand turns between landscape and portrait by hand in a few seconds, stands steady both ways, and leaves the card and the cable free both ways
- Keep the source files, and export STEP and STL

## Done when

A first-time builder can print it, put it together in an hour or less and take it apart again. The card can be changed without tools, and it runs for 8 hours without getting too hot.

## The backup parts

If the all-in-one unit fails its tests or is out of stock, we go back to the Waveshare screen and board. Their sizes are in [params.py](params.py), and the sketches for them in [looks-waveshare](older-ideas/looks-waveshare/README.md).

## The first version, for a store-bought frame

Before decision 6, the parts were made to fit inside an ordinary 8x10 frame from a shop. That version stays as an extra. Its files are in `fusion/`, `step/`, `print/`, `holder/` and `mockup/`, and [NOTES.md](older-ideas/NOTES.md) describes it. The sizes of the screen, board and cables in those notes are still valid.
