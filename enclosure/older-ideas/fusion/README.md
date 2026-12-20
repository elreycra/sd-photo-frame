# 3D parts in Fusion

[photo-frame.f3d](photo-frame.f3d) is the editable model. In Fusion choose File > Open > Open from my computer. Every size is a named parameter under Modify > Change Parameters, with the same name as in [params.py](../params.py).

To print without changing anything, use the files in [print/](../print). They already lie the right way round.

## Fit the model to your frame

Change these first, they are guesses or depend on the frame you buy:

| Parameter | What to measure |
|---|---|
| `RABBET_DEPTH` | With the glass out, from the inside of the front lip to the back of the frame |
| `FRAME_BORDER` | From the opening to the outside edge of the frame |
| `FRAME_W`, `FRAME_H` | The opening for the mat, seen from the back |
| `FRAME_LIP` | How far the front of the frame covers the mat |

Put the same value in `params.py`, so the next build keeps it. `RABBET_DEPTH` only changes the clips, the stand and the stand-in for the frame. The holder and cover stay the same.

Parts whose name starts with `REF` are simple stand-ins for things you buy. They are not for printing.

## Scripts

| File | Runs in | What it does |
|---|---|---|
| [build.py](build.py) | Fusion | `build()` draws the whole model in an empty design from `params.py`. `pictures(folder)` takes the pictures in [pictures/](../pictures) |
| [check.py](check.py) | Fusion | Looks for parts that overlap, also with Waveshare's own 3D models, and tries other sizes |
| [export.py](export.py) | Fusion | `export()` writes the f3d, STEP and STL files to this folder. Nothing goes to the Fusion cloud |
| [stl.py](stl.py) | Python | Checks the STL files: closed, fits the printer, no supports needed |

`build()` empties the open design first, but only if this script made it. It stops if it finds anything else.

We ran the Fusion scripts through Claude's connection to Fusion. Starting them by hand from Fusion's own script window is not tested.
