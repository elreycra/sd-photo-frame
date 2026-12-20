# Hardware

**To build a frame, you only need the [shopping list](shopping-list.md).** You buy a ready-made screen and a ready-made board and plug them together with two cables.

**Nobody needs our own circuit board.** It is a design on paper, for people who may want to make many frames one day. It has never been made, never been tested, and nobody else has reviewed it. There is no board layout yet, so there is nothing to order.

| File | What it is |
|---|---|
| [shopping-list.md](shopping-list.md) | **What to buy for one frame,** with prices |
| [pinmap.md](pinmap.md) | Pins of the ready-made board and of our own, for firmware work |
| [screen-choice.md](screen-choice.md) | Why this screen, and bare panels for our own board |
| [parts-and-cost.md](parts-and-cost.md) | What our own board would cost, and when it could pay off |
| [kicad/](kicad/README.md) | Circuit diagram of our own board, with check results |
| [on-hold/](on-hold/guition-jc8012p4a1.md) | A unit we do not use, because it has a camera |

## Our own board

It would replace the ready-made ESP32-P4-WIFI6 board and use the same screen and the same two cables. It has:

- ESP32-P4, chip revision 3.x, with 16 MB of flash
- ESP32-C6 module for Wi-Fi
- microSD slot, USB-C for power and installing, two buttons, one status light
- Connector for the Waveshare screen, and a circuit for a bare panel that is drawn but not fitted
- **No camera, no camera socket and no microphone**

By our estimate it does not pay off below about 100 frames. See [the costs](parts-and-cost.md).

### What has been checked

| Check | Result |
|---|---|
| KiCad's rules check | 0 errors, 4 warnings, [each with a reason](kicad/README.md#the-four-warnings) |
| Wiring against a list written by hand from the datasheets | 109 groups, 0 wrong |
| On a real board | **Never** |

Passing these checks does not prove that the board works.

### What has to be done before anyone orders it

1. **Review.** Someone who has designed boards like this reads the whole circuit diagram.
2. **Open points.** Settle the list in [kicad/README.md](kicad/README.md#open-before-layout), such as the two buttons without a footprint.
3. **Layout.** It does not exist. It needs 4 layers or more, lines of the right impedance for the screen and the card, free space around the antenna, and the card slot at an edge.
4. **Checks of the layout.** KiCad's design rules, and the factory's own rules.
5. **Fit.** The printed frame is made for the ready-made board, 71.06 x 21.00 mm. Another size needs a new holder.
6. **Parts.** Check stock and prices again. On 2026-12-20, one of the two shops we looked at had no main chips.
7. **Firmware.** It has no file for this board yet. The Wi-Fi module also needs its own program once.
8. **A few test boards first.** Measure every supply before connecting a screen, then test the screen, the card and the Wi-Fi together. Expect to need a second version.
9. **If you sell it:** radio, safety and recycling rules are up to you.

Want to take one of these on? See [CONTRIBUTING.md](../CONTRIBUTING.md).

## Licences

- **The board design,** everything in `kicad/` except the footprint, the script and the documents named below: [CERN-OHL-P-2.0](../LICENSES/CERN-OHL-P-2.0.txt).
- **Documents,** every `.md` file: [CC BY 4.0](../LICENSES/CC-BY-4.0.txt).
- **The script** `kicad/checks/check_wiring.py`: [MIT](../LICENSE).

### From others

| What | Where | Made by | Licence |
|---|---|---|---|
| Footprint of the ESP32-P4, unchanged | `kicad/lib/photoframe.pretty/ESP32-P4.kicad_mod` | Espressif, [kicad-libraries][esp], commit d5b68fd | [CC BY-SA 4.0][by], with the exception below |
| 28 symbols, as copies inside the circuit diagram | `kicad/*.kicad_sch` | [KiCad libraries][klib] | [CC BY-SA 4.0][by], with the same exception |
| 24 footprints, only named and not included | Come with KiCad | [KiCad libraries][klib] | [CC BY-SA 4.0][by], with the same exception |

**The exception:** a design that uses these symbols and footprints may have its own licence ([KiCad][klic], [Espressif][elic]). So the board can be CERN-OHL-P-2.0. The footprint file itself stays CC BY-SA 4.0, also when you copy it into another library.

**Our own:** the symbols `ESP32-P4NRW32X` and `TPS61169DCK` in `kicad/lib/photoframe.kicad_sym` were drawn for this project from the datasheets.

**Read, but not copied:** Espressif's reference circuit and Waveshare's circuit diagrams. We took facts from them, such as which pin goes where, and drew everything ourselves.

[esp]: https://github.com/espressif/kicad-libraries
[klib]: https://gitlab.com/kicad/libraries
[by]: https://creativecommons.org/licenses/by-sa/4.0/legalcode
[klic]: https://www.kicad.org/libraries/license/
[elic]: https://github.com/espressif/kicad-libraries/blob/d5b68fd/LICENSE.md
