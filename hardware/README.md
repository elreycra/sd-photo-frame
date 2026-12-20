# Circuit board

**Our own board is on hold.** The kit uses a ready-made unit, the Guition JC8012P4A1, see [decision 7](../docs/decisions/0007-all-in-one-screen.md). What a builder buys is in the [shopping list](shopping-list.md).

**Goal of our own board:** a KiCad 10 project for a small board that replaces the ready-made ESP32-P4-WIFI6 board of the backup parts. It keeps the same screen and connects to it the same way. See [decision 4](../docs/decisions/0004-screen-and-frame.md).

## State

Steps 1 to 4 have a first version, 2026-12-20. **Checked on a computer only. No board has been made and nothing was ordered.**

| File | What it is |
|---|---|
| [shopping-list.md](shopping-list.md) | What to buy for one frame, with prices |
| [screen-choice.md](screen-choice.md) | Screens compared, and which one to use |
| [parts-and-cost.md](parts-and-cost.md) | Parts, prices, and our board against the Guition unit and the backup board |
| [kicad/](kicad/README.md) | Schematic, check results, and what is open before layout |
| [pinmap.md](pinmap.md) | Pins, for the firmware session |

## What it has

- ESP32-P4, chip revision 3.x, with its memory and flash
- ESP32-C6 module for Wi-Fi, connected over SDIO. Use a module that already has radio approval
- Screen connector for a 10.1 inch 1280x800 panel, 2-lane MIPI DSI, plus backlight driver with dimming
- microSD slot on the P4's slot 0, the one that supports the fast modes. Those need a 1.8 V supply for the card lines. The owner chose microSD over full-size on 2026-12-20, because full-size is too big for the strip below the screen
- USB-C, 5 V, for power and flashing
- Two buttons and one status light
- Test points on every power rail

## Order of work

1. Choose the screen first. Everything else depends on its connector, voltages and timing. Find one with at least two sellers.
2. Parts list with prices at 10, 100 and 1,000 units, each with its source.
3. Schematic, starting from Espressif's reference design and Waveshare's published schematic.
4. `pinmap.md`, shared with firmware.
5. Layout: 4 layers or more, controlled impedance for the screen and card lines, antenna kept clear.
6. Exports: STEP for the enclosure, production files, parts list.

## Done when

- The schematic and layout pass KiCad's electrical and design checks, and every waived warning has a reason
- The board fits inside 246 x 156 mm, with the card slot and USB-C reachable as described in the interfaces
- The price comparison with the ready-made board is written down

**Do not order anything.** There is a check point in the plan for that.
