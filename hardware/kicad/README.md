# Schematic

KiCad 10 project for the custom board, Rev 0.1, 2026-12-20. Open `photoframe.kicad_pro`, or read [schematic.pdf](schematic.pdf).

**State: checked on a computer only.** No board exists and no second person has reviewed it. Passing these checks does not prove that it works. There is no board layout yet.

## Pages

| File | What is on it |
|---|---|
| `power` | USB-C, fuse, static protection, 3.3 V supply, test points |
| `mcu` | ESP32-P4, its core supply, flash, crystal, buttons, light |
| `wifi` | ESP32-C6-MINI-1 module |
| `card` | Full-size SD slot, power switch, static protection |
| `screen` | 22 pin socket and 5 V socket for the Waveshare 10.1-DSI-TOUCH-A. **Fitted** |
| `barepanel` | 40 pin socket and backlight driver for a bare panel. **Not fitted** |

To drop the bare panel: delete that page, the 1.8 V regulator on `power`, and the `LCD_RST` and `LCD_BL_PWM` labels on `mcu`.

## Check results

| Check | Result |
|---|---|
| KiCad 10.0.6 rules check, every rule switched on | 0 errors, 5 warnings. Report: [checks/erc.rpt](checks/erc.rpt) |
| Wiring compared with a list written by hand from the datasheets | 110 groups, 0 wrong. Run [checks/check_wiring.py](checks/check_wiring.py) |
| Pin numbers compared with the pads of each footprint | No pin without a pad. Three parts have no footprint yet |
| Faults put in on purpose | 3 of 3 found by the wiring check, 2 of 3 by KiCad. Run both |

KiCad leaves four of its rules off by default. They are switched on in this project, and with the defaults it reports no warnings. The files were loaded by KiCad's command line tool, not yet opened in its window.

### The five warnings

| Warning | Why it can stay |
|---|---|
| F101: footprint does not match the filter | The filter looks for "polyfuse" in the name. The part is a normal 1812 size |
| J401: footprint does not match the filter | No footprint yet. KiCad has none for this slot, so it must be drawn from the maker's drawing |
| Four lines meet in one point, 3 places: 5 V at C101, 3.3 V at C106, core supply feedback at R206 and R207 | All four lines belong together in each place. The wiring check confirms it |

## Choices

- **Based on** Espressif's reference schematic for chip revision 3.0 and later, and on Waveshare's schematics for the Wi-Fi bus, card and screen sockets.
- **Core supply chip U202:** Espressif accepts only ETA3485, RY3420, BL8028, LP3219 and TLV62569DBVR. Do not swap it for a lookalike.
- **Fuse F101 is 2.6 A, not 2 A.** The screen asks for 0.8 A and the board can draw about 0.75 A, our estimate. At 60 °C the 2 A part holds only 1.45 A, the 2.6 A part 1.94 A ([datasheet](https://datasheet.lcsc.com/datasheet/pdf/8bc242f1ecd6ef121cc8c5e13d541c35.pdf?productCode=C21003)).
- **Card power is off at start**, because a card that has switched to 1.8 V only goes back after losing power.
- **R501 to R506 or R601 to R606**, never both. They choose which screen gets the picture.

## Rule for layout

**The card slot sits on an edge of the board, with its opening facing out.** The owner must be able to change the card from outside, without tools and without opening the frame. This is a must, ST2 in the [spec](../../docs/spec.md). USB-C also has to be reachable, and neither may face the left or right side of the frame ([interfaces](../../docs/interfaces.md)).

## Open before layout

1. **The card slot does not fit the planned strip, so the rule above cannot be met there yet.** SD-101 needs 28.8 mm across its pads and the card sticks out 19.6 mm ([drawing](https://datasheet.lcsc.com/datasheet/pdf/a1164674e72b26922da9a09fccb4b6a5.pdf?productCode=C266601)). The strip below the screen is 28 mm high. A microSD slot would fit, as on the prototype board.
2. **Footprints:** draw J401, and choose one for SW201 and SW202. J601 uses the Hirose FH12 footprint. The cheaper AFC01 socket has the same pins, but its side tabs are slightly different.
3. **Crystal:** the load of this order code is unknown, so 12 pF for C237 and C238 is a starting value.
4. **Voltage at the screen:** it needs at least 4.75 V. A weak supply or thin cable can drop below that. Measure it on the prototype.
5. **Cable contacts:** confirm which way they face with the real cable.
6. **Chip revision:** this design needs ESP32-P4 revision 3.x.

## Licences

`lib/photoframe.pretty/ESP32-P4.kicad_mod` comes from [espressif/kicad-libraries](https://github.com/espressif/kicad-libraries), commit d5b68fd, and is unchanged. The other symbols come from the KiCad libraries, except ESP32-P4NRW32X and TPS61169DCK, which were drawn for this project from their datasheets. Both libraries use CC BY-SA 4.0 with an exception for designs made with them. Keep this note with the files.
