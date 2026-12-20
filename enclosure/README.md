# The 3D printed frame

**Not ready to print yet.** The first full version of Classic is drawn, but two faults are still open, see below. Nothing has been printed, and nobody in this project has held the screen or the board.

The look is Classic: like a wooden frame with a light inner edge. It stands in landscape and portrait on a leg that turns with a click, and it can hang on a wall both ways.

## Parts

All sizes come from a computer drawing. Plastic and time are estimates, not from a slicer, and may be off by a third.

| File in [classic/stl](classic/stl) | Print | PETG | Fast printer | Older printer |
|---|---|---|---|---|
| rail-top, rail-bottom | 1 each | 43 g each | 0.9 h each | 2.1 h each |
| rail-left, rail-right | 1 each | 33 g each | 0.7 h each | 1.6 h each |
| back-left | 1 | 52 g | 1.0 h | 2.5 h |
| back-right | 1 | 60 g | 1.2 h | 2.9 h |
| board-tray | 1 | 6 g | 0.1 h | 0.3 h |
| disc | 1 | 12 g | 0.2 h | 0.6 h |
| leg | 1 | 49 g | 1.0 h | 2.4 h |
| **Together** | **9 parts** | **331 g, 26 g of it light** | **6.6 h** | **16 h** |

- **Screws:** 7 of M2.5 x 10 with a pan head, all the same. They go into the metal threads of the screen. No glue, nuts or drilling.
- **Printer:** 220 x 220 mm. The files already lie the right way round and need no supports. The two long rails lie from corner to corner and fill 214 x 214 mm.
- **Light edge:** swap the filament of all four rails at a height of 19.1 mm. Without the swap the frame has one colour.

Left and right are meant as seen from the back.

## Still wrong

1. **The board tray does not go straight into the bottom rail.** The rail leans inwards and gets narrower at the back. It may go in at an angle, but that is not checked.
2. **A rib of the right back touches the bottom rail** on the way in, by 2.6 cubic mm.

## Still missing

- The small fit test for corner, screw hole and click
- Pictures of the building steps, the exploded view and the finished frame
- A check against Waveshare's own 3D models, and with the cables in place
- The building steps, how to take it apart, and the name plate for a gift

## What only a real print can show

- Whether the corners close without a gap
- Whether the click feels right and lasts
- Whether the disc snaps in and stays in
- How warm it gets, and how good the Wi-Fi is

## Files

| File | What it is |
|---|---|
| [classic/classic.f3d](classic/classic.f3d) | Fusion model. Every size has a name under Modify > Change Parameters |
| [classic/classic.step](classic/classic.step) | The whole frame, for other programs |
| [params.py](params.py) | Every size, with where it comes from |
| [scripts](scripts) | Draw, check and export the frame |
| [NOTES.md](NOTES.md) | Why it is built this way, and the sources |
| [older-ideas](older-ideas/README.md) | Earlier versions. Not needed |

3D parts: CC BY 4.0. Scripts: MIT. See [decision 9](../docs/decisions/0009-licences.md).
