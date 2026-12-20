# Circuit diagram of our own board

**You do not need this to build a frame.** See the [shopping list](../shopping-list.md) for that.

KiCad 10 project, Rev 0.1, 2026-12-20. Open `photoframe.kicad_pro`, or read [schematic.pdf](schematic.pdf).

**A design on paper, checked on a computer only.** No board exists and no second person has reviewed it. Passing these checks does not prove that it works. There is no board layout yet. What has to be done before ordering is in the [hardware readme](../README.md#what-has-to-be-done-before-anyone-orders-it).

## Pages

| File | What is on it |
|---|---|
| `power` | USB-C, fuse, static protection, 3.3 V supply, test points |
| `mcu` | ESP32-P4, its core supply, flash, crystal, buttons, light |
| `wifi` | ESP32-C6-MINI-1 module |
| `card` | microSD slot, power switch, static protection |
| `screen` | 22 pin socket and 5 V socket for the Waveshare 10.1-DSI-TOUCH-A. **Fitted** |
| `barepanel` | 40 pin socket and backlight driver for a bare panel. **Not fitted** |

To drop the bare panel: delete that page, the 1.8 V regulator on `power`, and the `LCD_RST` and `LCD_BL_PWM` labels on `mcu`.

## Check results

| Check | Result |
|---|---|
| KiCad 10.0.6 rules check, every rule switched on | 0 errors, 4 warnings. Report: [checks/erc.rpt](checks/erc.rpt) |
| Wiring compared with a list written by hand from the datasheets | 109 groups, 0 wrong. Run [checks/check_wiring.py](checks/check_wiring.py) |
| Pin numbers compared with the pads of each footprint | No pin without a pad. The two buttons have no footprint yet |
| Faults put in on purpose | 5 of 5 found by the wiring check, only 2 of 5 by KiCad. Always run both |

KiCad leaves four of its rules off by default. They are switched on in this project, and with the defaults it reports no warnings. The files were loaded by KiCad's command line tool, not yet opened in its window.

### The four warnings

| Warning | Why it can stay |
|---|---|
| F101: footprint does not match the filter | The filter looks for "polyfuse" in the name. The part is a normal 1812 size |
| Four lines meet in one point, 3 places: 5 V at C101, 3.3 V at C106, core supply feedback at R206 and R207 | All four lines belong together in each place. The wiring check confirms it |

## Choices

- **microSD, not full-size SD.** Chosen by the owner on 2026-12-20. The full-size slot needs 28.8 mm across its pads and the strip below the screen is 28 mm high. The card is held by friction: push it in, pull it out.
- **Based on** Espressif's reference schematic for chip revision 3.0 and later, and on Waveshare's schematics for the Wi-Fi bus, card and screen sockets.
- **Core supply chip U202:** Espressif accepts only ETA3485, RY3420, BL8028, LP3219 and TLV62569DBVR. Do not swap it for a lookalike.
- **Fuse F101 is 2.6 A, not 2 A.** The screen asks for 0.8 A and the board can draw about 0.75 A, our estimate. At 60 °C the 2 A part holds only 1.45 A, the 2.6 A part 1.94 A ([datasheet](https://datasheet.lcsc.com/datasheet/pdf/8bc242f1ecd6ef121cc8c5e13d541c35.pdf?productCode=C21003)).
- **Card power is off at start**, because a card that has switched to 1.8 V only goes back after losing power.
- **R501 to R506 or R601 to R606**, never both. They choose which screen gets the picture.

## Rule for layout

**The card slot sits on an edge of the board, with its opening facing out.** The owner must be able to change the card from outside, without tools and without opening the frame. This is a must, ST2 in the [spec](../../docs/spec.md). USB-C also has to be reachable, in landscape and in portrait ([interfaces](../../docs/interfaces.md)).

## Open before layout

1. **Strip below the screen:** 28 mm high in the first frame design. Check it against the final 3D parts. The card slot is 11.95 x 11.40 mm and the card sticks out 4 mm ([Molex drawing](https://datasheet.lcsc.com/datasheet/pdf/541e9f28cb856b9ee4390625509ae3af.pdf?productCode=C585350)), so it fits. Whether the whole board fits is only known after layout.
2. **Footprints:** choose one for SW201 and SW202. J601 uses the Hirose FH12 footprint. The cheaper AFC01 socket has the same pins, but its side tabs are slightly different.
3. **Crystal:** the load of this order code is unknown, so 12 pF for C237 and C238 is a starting value.
4. **Voltage at the screen:** it needs at least 4.75 V. A weak supply or thin cable can drop below that. Measure it on the first board.
5. **Cable contacts:** confirm which way they face with the real cable.
6. **Chip revision:** this design needs ESP32-P4 revision 3.x.

## Licences

The design is under [CERN-OHL-P-2.0](../../LICENSES/CERN-OHL-P-2.0.txt). One footprint and most symbols come from others, see [the list](../README.md#from-others). Keep that list with the files.
