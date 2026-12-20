# Enclosure

**Goal:** a picture frame for the screen that anyone can print and put together with one screwdriver. See [decision 6](../docs/decisions/0006-printed-kit.md).

**State:** the owner chose the [Classic look](looks/README.md#classic) on 2026-12-20. The stand is still open: a [leg that turns or one that is pulled out](looks/README.md#turning-the-stand). Only sketches so far, nothing has been printed yet.

## Parts

- **Front:** printed in pieces, because it is larger than most printers. The joints are hidden or part of the design
- **Back:** holds the screen and the main board, lets heat out, and leaves the card and USB-C reachable
- **Leg and wall mount:** for landscape and portrait. The owner picks the direction in the app and turns the leg to match

## Order of work

1. Choose a look. Done: Classic
2. Draw the chosen one in full, with every size as a named parameter
3. Print it, fit the real screen and board, and improve it
4. Offer more than one style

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

## The first version, for a store-bought frame

Before decision 6, the parts were made to fit inside an ordinary 8x10 frame from a shop. That version stays as an extra. Its files are in `fusion/`, `step/`, `print/`, `holder/` and `mockup/`, and [NOTES.md](NOTES.md) describes it. The sizes of the screen, board and cables in those notes are still valid.
