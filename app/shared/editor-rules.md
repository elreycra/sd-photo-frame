# Editor rules both apps follow

There are two apps, one in Swift and one in Kotlin. They must crop, turn and colour a photo in the same way, so the rules are written here once and [vectors.json](vectors.json) holds worked examples. Both test suites read that file. Change a rule here first, then in `make_vectors.py`, then in both apps.

## The edits

An edit is a small list of numbers. The photo itself is never touched until the finished picture is made.

| Field | Meaning |
|---|---|
| `turns` | Quarter turns clockwise, 0 to 3 |
| `tilt` | Straightening in degrees, -20 to 20. Positive turns the photo clockwise |
| `shape` | `fill` (the frame's shape), `whole` (the whole photo) or `free` (any shape) |
| `way` | `landscape` or `portrait`, which way the frame in the preview is turned. `hangs` in the frame's settings is the same thing for the real one |
| `box` | The part of the photo to keep: centre `cx, cy` and size `w, h`, as fractions of the photo after its quarter turns |
| `light` | `brightness`, `contrast`, `colour`, each -100 to 100 |

Coordinates start at the top left, x to the right and y down.

## From photo to picture

1. Turn the photo upright using its own rotation tag, then apply `turns`. Call the result the turned photo, `TW x TH`.
2. The crop box is a rectangle in the turned photo, rotated by `-tilt` around its own centre. A point of the finished picture at fraction `(u, v)` comes from

   `centre + rotate(-tilt) * ((u - 0.5) * box width, (v - 0.5) * box height)`

3. **The box must stay inside the photo**, so no empty corners appear. With `ex = (w*cos + h*sin)/2` and `ey = (w*sin + h*cos)/2` (absolute values), first shrink the box by `min(1, TW/(2*ex), TH/(2*ey))`, then move its centre to lie between `ex` and `TW-ex`, and between `ey` and `TH-ey`. This is worked out each time from the box the person chose, so straightening and then going back gives the first box again.

## Suggested crop

If filling the screen keeps at least 70% of the photo, suggest `fill`. Otherwise suggest `whole`, so a portrait photo on a landscape frame does not lose most of a person.

A `fill` box is the largest one with the frame's shape. It is centred from side to side. When the top and bottom are trimmed, one third comes off the top and two thirds off the bottom, because faces are more often in the upper half.

## Size of the finished picture

- Never larger than the crop itself. We do not invent pixels.
- Longest side at most 2560, unless "keep full size" is on.
- `fill`: an exact multiple of the screen's shape. For 1280x800 the shape is 8:5, so the size is `8k x 5k` with the largest even `k` that fits, and at least 2. The frame fills the screen only when the shape matches exactly.
- `whole` and `free`: scaled by one factor and rounded to whole pixels.

## Where the frame puts it

From section 3 of the [interfaces](../../docs/interfaces.md): same shape fills the screen, anything else is shown whole, centred, with black around it. A picture smaller than the screen is enlarged until it fits. In whole pixels:

`s = min(SW/w, SH/h)`, size `round(w*s) x round(h*s)`, left and top are `floor` of half the space left over.

Rounding is `floor(x + 0.5)` everywhere.

## Brightness, contrast and colour

Worked out on sRGB values from 0 to 1, as one matrix, limited to 0..1 only at the end. With `b`, `c`, `s` being the sliders divided by 100:

```
sat  = 1 + s        if s < 0, else 1 + 0.8 s
con  = 1 + 0.5 c    if c < 0, else 1 + 0.6 c
grey = 0.2126 R + 0.7152 G + 0.0722 B
out  = con * (grey + sat * (in - grey)) + 0.5 * (1 - con) + 0.25 b
```

## The drawing of the frame

The look is in [frame-look.json](frame-look.json) and nowhere else in `shared/`. It shows the **Classic** frame that the owner chose. **It can still change**, because the frame has not been printed yet and other styles may follow. The picture, its shape and the placing rule do not change with it.

How to draw any look:

1. Draw the `layers` from first to last, each on top of the one before. There can be any number of them, also none.
2. Draw the screen on top, black, and the picture in it. Only what is inside `window` can be seen.
3. Everything is centred on the same point. `corner` is the radius of the corners. All sizes are millimetres in landscape. Swap width and height for portrait.
4. The preview is scaled so that the first layer fits. With no layers, so that the window fits.

Each app keeps its copy in **one** file, sizes and colours together, with a test that compares it with `frame-look.json`. No screen, icon or other drawing may have a frame size or colour of its own. A new look is then one changed file per app.

| Part today | Size | Source |
|---|---|---|
| `rail` | 282.58 x 201.36 | The window and an even border of 34, from [looks-waveshare](../../enclosure/older-ideas/looks-waveshare/README.md) |
| `inner slope` | 264.58 x 183.36 | Starts 9 from the outside, in `looks.py`. Darker, because it faces inwards |
| `liner` | 242.58 x 161.36 | Starts 20 from the outside, in `looks.py` |
| `window` | 214.58 x 133.36 | `enclosure/params.py`. It hides 1 mm, about 6 pixels, of the picture per side |
| `picture` | 216.58 x 135.36 | The lit area of the screen, section 6 of the interfaces |
