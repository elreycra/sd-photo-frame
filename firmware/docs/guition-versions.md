# The three versions of the Guition unit

Guition sells three versions of the JC8012P4A1 under one name. The pins are the same. The screen and the main chip are not, and each version needs its own program.

**On hold since 2026-12-20**, because the unit has a camera and a microphone built in.

**Nothing here was tested by us.** It comes from the maker's files and from owners' reports, read on 2026-12-20.

## Which one is it?

**Look at the label on the back of the unit.** The end of the long number tells you:

| | First version | V2 | V3 |
|---|---|---|---|
| Number on the label | `10153001` | `10153001-V2` | `10153001-V3` |
| Main chip | 1.x, owners report 1.3 | 1.x, owners report 1.3 | 3.x, owners report 3.2 |
| Screen | First | New | New |
| Maker's package | Old Panel | New Panel | P4V3x, New Panel |

`10153001` is the unit without battery, which we want. `10153002` has one.

The rule with the label is the [maker's own](https://github.com/guitionofficial/P4-series/tree/master/JC8012P4A1C_I_W_Y/JC8012P4A1C_I_W_Y/8-Burn%20operation), written for V2. For V3 there are owners' labels ([one](https://github.com/MaxGramser/homeassistant_espscreen/issues/500)).

**Then ask the chip**, because a V2 may come without V2 on its label ([EspControl](https://espcontrol.app/screens/jc8012p4a1)). The first board guide has the [command](first-board.md#1-which-version). It splits V3 from the other two with certainty.

**Still in doubt between the first version and V2?** Try the V2 program. If the picture is pale, with a coloured line across it, it is the first version's turn. An owner saw exactly that with [the programs the other way round](https://github.com/MaxGramser/homeassistant_espscreen/issues/92). Do not leave a wrong one running for long, because nobody knows what it does to the screen.

Do not go by the number in brackets on the label. One guide says that V2 starts at 2628, but [an owner's V2](https://github.com/GalusPeres/HomeTiles/issues/18) says 2627.

A new unit is probably a V3. One owner writes that Guition only [ships those now](https://github.com/cptkirki/BETTA-HA-PANEL/issues/5).

## Which program?

| Version | Settings to build with |
|---|---|
| V3 | `sdkconfig.defaults` |
| V2 | and `sdkconfig.rev1` |
| First | and `sdkconfig.rev1` and `sdkconfig.first` |

The commands are in the [README](../README.md#build-for-the-frame). For V3 and V2, choose the Guition unit in `idf.py menuconfig` under Photo frame first. It is not the default. The program names its version in the first line of the log.

## Can the frame find out by itself?

Only half of it, so there are three programs.

- **V3 or not: no mistake possible.** One program cannot run on both chips. The flashing tool reads the chip and refuses the wrong one. We checked that our three programs carry the right limits.
- **First version or V2: no.** Both have the same chip. Both screens also give the same answer when asked who they are, `93 65 04`: [first version](https://github.com/esp-arduino-libs/ESP32_Display_Panel/issues/201), [V2](https://github.com/MaxGramser/homeassistant_espscreen/issues/92). Nothing stops the wrong program, only the picture shows it.

Two rules follow:

- **Our installer** reads the chip first and only asks about the label when the chip is 1.x.
- **Updates** (SU2) must carry the name of their version, and the frame must refuse any other. The chip cannot tell a first version's update from a V2's.

## What differs in the program

| | First | V2 and V3 |
|---|---|---|
| Start-up commands for the screen | 197 | 204, nearly all different |
| Pixel clock | 60 MHz | 70 MHz |
| Lines before and after the picture | 8 and 20 | 10 and 30 |

The numbers are in [boards/guition_jc8012p4a1.h](../boards/guition_jc8012p4a1.h). The commands come with M1. Take them from [ESPHome's Python file](https://github.com/esphome/esphome/blob/dev/esphome/components/mipi_dsi/models/guition.py), which is MIT: the maker's repository has no licence. We compared them, and apart from the last commands, which switch the panel on, they are the same.
