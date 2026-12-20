# Enclosure

**Goal:** turn any ordinary 8x10 picture frame into a digital one, with 3D printed parts and a mat.

## Parts

- **Mat:** outer size 254 x 203 mm, with a window slightly smaller than the picture area, 216.58 x 135.36 mm on the prototype. Card for cutting by hand, plus a printable version
- **Holder:** keeps the screen centred and flat against the mat
- **Back cover:** holds the electronics, lets heat out, and leaves the card slot, USB-C and buttons reachable
- **Stand and wall mount:** portrait and landscape

## Order of work

1. Simple full-size mock-up, to see whether the border looks right
2. Version for the prototype: a 239.0 x 147.0 x 10.8 mm screen with a small open board behind it. See [decision 4](../docs/decisions/0004-screen-and-frame.md)
3. Version for the custom board, once `hardware/exports/` has a STEP file

## Rules

- Must print on a common 220 x 220 mm printer. The back is wider than that, so split it into parts that join
- No supports if possible, and only common screws
- Keep the source files and export STEP and STL
- Measure at least three real 8x10 frames. Their depth varies and we have no measurements yet

## Done when

A prototype sits in a store-bought frame, the card can be changed without tools, and it runs for 8 hours without getting too hot.
