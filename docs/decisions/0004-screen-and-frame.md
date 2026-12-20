# Decision 4: screen and frame

**Status:** accepted for size and budget, 2026-12-20. Mat design proposed.

## Context

The owner wants something about the size of a normal 8x10 picture frame, and cheap.

A screen that fills 8x10 inches would be about 12.8 inches across in a 5:4 shape, which is not a common shape for small panels. The usual digital frame size is 10.1 inches.

## Decision

Use a 10.1 inch, 1280x800 panel behind a mat, inside **any ordinary 8x10 frame**. The builder picks a frame they like from a store. We design the mat, the holder behind it and the back cover.

| | Width x height |
|---|---|
| 8x10 frame opening | 254 x 203 mm |
| Prototype board, outside | 246 x 156 x 12 mm |
| Picture area | 217.18 x 135.96 mm |
| Space left around the board | 4 mm each side, 23.5 mm top and bottom |

## What this costs us

- Only 4 mm is left on each side, so cables and the card slot have to exit from the back, top or bottom.
- Store frames differ in depth, so the back part must work with several. Measure at least three real frames before finalising it.
- The mat makes the side borders narrower than the top and bottom ones. A printed mock-up will show whether that looks right.
- Heat needs a way out of a closed back.
