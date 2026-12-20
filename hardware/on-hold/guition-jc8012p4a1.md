# Guition JC8012P4A1, not used

**We do not use this unit, because it has a camera.** No part of the frame may have one, see [decision 8](../../docs/decisions/0008-waveshare-parts-and-version-1.md). You do not need this page to build a frame. It is kept for anyone who wants to run the software on this unit anyway. The firmware has a board file for it.

It is one unit with screen, touch, main chip, Wi-Fi and card slot. It has 16 MB of flash. All of this was read on 2026-12-20. **Nothing here was tested on hardware.**

## Price

$60.99 with free shipping at [AliExpress][gui], for version `JC8012P4A1C-I-W-Y`. That was a special offer. The page gives $69.31 as the normal price. The Waveshare screen and board cost $83.98 before shipping.

## Pins

**Where this comes from:** [Guition's circuit diagrams][gsch], checked against [Guition's own code][gbsp] and three projects that run on the unit: [HomeTiles][ht], [TinyDeskOS][td] and a [Windows 95 port][w95]. They agree on every pin they share. The Wi-Fi pins also match an [ESPHome example][exa]. The button, light, battery and spare signal pins are only in the diagrams. Only facts were taken from these projects. TinyDeskOS is GPL, so do not copy its code.

"Chip pin" is the number on the ESP32-P4 package, from [datasheet][ds] v0.7, table 2-1.

## Three versions, one pin map

| | V1 | V2 | V3 |
|---|---|---|---|
| How to tell | Number on the back 2627 or lower | "V2" on the label, or number 2628 or higher | The chip reports revision 3.x |
| Program | For chips before 3.0 | For chips before 3.0 | **Its own build**, for revision 3.x |
| Pixel clock | 60 MHz | 80 MHz | As V2 |
| Vertical pulse, back, front | 4, 8, 20 | 4, 10, 30 | As V2 |
| Screen start-up commands | Old list | New list | New list |

- **Same on all versions:** horizontal pulse, back, front 20, 20, 40, and 1500 Mbit/s per lane. The panel is 800 wide and 1280 high.
- **The pins are the same.** The only wiring difference we found between the older diagram and the one for V3 is chip pin 54, which gets power on V3 and is open before. HomeTiles reports the same pins on V2.
- **V2 timing is not certain.** HomeTiles uses the values above, and an owner confirmed them. [ESPHome][esph] uses 70 MHz and 4, 10, 20. For V1 it uses 1000 Mbit/s per lane.
- **Telling V1 from V2** needs the label. We found no way for the software to do it. The number rule comes from [EspControl][espc].
- **Start-up lists:** in Guition's code and in HomeTiles, under Apache 2.0.

## Screen

| Signal | GPIO | Chip pin | Notes |
|---|---|---|---|
| Picture data and clock | Fixed DSI pins | 35 to 40 | 2 lanes, JD9365 driver chip |
| Panel reset | 27 | 56 | Low = reset |
| Backlight | 23 | 25 | PWM, high = brighter. 20 kHz in Guition's code. Off until the firmware turns it on |

Regulator channel 3 at 2.5 V must be on before DSI starts.

## Touch and control bus

| Signal | GPIO | Chip pin | Notes |
|---|---|---|---|
| SDA | 7 | 7 | Pull-ups on the board |
| SCL | 8 | 8 | Pull-ups on the board |
| Touch reset | 22 | 24 | Low = reset |
| Touch signal | 21 | 23 | Keep it low while reset is released. That sets address `0x40` |

- **The GSL3680 forgets its program without power.** The firmware has to send it again at every start. Espressif has a [driver with that program][gsl] under Apache 2.0.
- **Speed:** HomeTiles starts at 400 kHz and falls back to 100 kHz.
- The sound chip, a clock chip (RX8025T, with a holder for a CR1220 battery) and the camera are on the same bus.

## microSD card, slot 0

| Signal | GPIO | Chip pin | Notes |
|---|---|---|---|
| D0, D1, D2, D3 | 39, 40, 41, 42 | 80, 81, 82, 83 | Fixed pins for slot 0 |
| CLK | 43 | 84 | |
| CMD | 44 | 86 | |
| Card power | Regulator channel 4 | 74 | Off until the firmware turns it on |
| Card inserted | None | | Only a failed read shows that the card is gone |

**This is the weak spot of the unit. Test it first.**

- **The chip itself powers the card.** Espressif allows 50 mA from this regulator and says to run a card from the 3.3 V supply instead ([guidelines][hdg]). Cards can need more while writing. All diagrams show it, V3 included.
- **Turn on channel 4 at 3.3 V before touching the card.** It also feeds the 5.1k pull-ups on all six lines. Without it the board seems to have none.
- **Stay at 3.3 V.** The fast modes need 1.8 V on the card lines, and here that would cut the card's own supply too.
- **To restart a stuck card:** stop the bus, release the pins, turn channel 4 off, wait, turn it on again. Start with 100 ms and measure it.
- **If a card fails, try 20 MHz.** HomeTiles starts at 40 MHz and falls back to 20.
- **Known reports:** cards work on the HomeTiles maker's V2 and on V3. On [one other V2][i55] a card never worked, and the retries crashed the Wi-Fi.

## Wi-Fi chip, ESP32-C6

| Signal | P4 GPIO | Chip pin | C6 pin |
|---|---|---|---|
| D0, D1, D2, D3 | 14, 15, 16, 17 | 15, 16, 17, 18 | IO20, IO21, IO22, IO23 |
| CLK | 18 | 19 | IO19 |
| CMD | 19 | 20 | IO18 |
| Reset, low = reset | 54 | 98 | EN |
| Spare signal | 6 | 6 | IO2 |

- The C6's serial port and boot pin only go to header CN5 on the board.
- On V1, HomeTiles only got a stable link with 1 data line at 40 MHz and reads split into 512 bytes.

## USB, button, light

The three USB-C sockets sit in a row and all of them power the unit. In order, ending next to the white 4 pin plug:

| Printed on the board | Goes to | Use |
|---|---|---|
| USB FULL SPEED | GPIO24 (D-) and 25 (D+) | USB built into the P4 |
| USB HIGH SPEED | The P4's fast USB pins | Not needed |
| USB_UART | CH340 serial chip, GPIO37 and 38 | Installing and the log. It can restart the P4 by itself |

| Signal | GPIO | Chip pin | Notes |
|---|---|---|---|
| BOOT button | 35 | 66 | Low = pressed. Not known if it can be reached with the back cover on |
| Colour light, WS2812 | 26 | 55 | On the board. Not known if it shows through the back cover |
| Battery voltage | 52 | 95 | Through 68k and 100k. Not used, the frame has no battery |
| Boot setting | 36 | 68 | 10k pull-up. Do not use |

## Not used by the frame

- **Camera and microphone.** This version has both: the C in `JC8012P4A1C` stands for the camera, says [Tessera][tess]. In [Guition's drawing][gdraw] the camera (OV02C10) sits at the edge, in the middle of one long side. It has no reset or power pin, so the firmware should simply never start it. The microphone works only through the sound chip.
- **Sound:** GPIO9 to 13. GPIO20 turns the amplifier on. A resistor keeps it off.

## Free pins

GPIO2 to 5, 28 to 34 and 45 to 48 go to the two flat sockets FPC3 and FPC4. GPIO49, 50, 51 and 53 go nowhere.

Avoid GPIO0 and 1 (32 kHz crystal), 2 to 5 (JTAG), 34 (read at start-up) and 45 to 48 (powered by the card's regulator).

## Check on the first unit

1. Chip revision with `esptool`, and the label on the back.
2. The voltage at the card while it writes, at 20 and 40 MHz.
3. Card and Wi-Fi together for days, then pulling the card while it is read.
4. Whether the unit starts by itself when power returns. Its power goes through a battery charger chip (IP5306).

[gui]: https://www.aliexpress.us/item/3256808603575314.html
[gsch]: https://github.com/guitionofficial/P4-series/blob/HEAD/JC8012P4A1C_I_W_Y/JC8012P4A1C_I_W_Y/5-Schematic/JC8012P4A1.pdf
[gdraw]: https://github.com/guitionofficial/P4-series/blob/HEAD/JC8012P4A1C_I_W_Y/JC8012P4A1C_I_W_Y/3-Structure_Diagram/JC8012P4A1.pdf
[gbsp]: https://github.com/guitionofficial/P4-series/blob/9f1510954d281e30b19cd8baf115e2ed2a65a90a/JC8012P4A1C_I_W_Y/JC8012P4A1C_I_W_Y/1-Demo/idf-examples/common_components/esp32_p4_function_ev_board/include/bsp/esp32_p4_function_ev_board.h
[ht]: https://github.com/GalusPeres/HomeTiles/tree/main/src/devices/guition_jc8012p4a1_v2
[td]: https://github.com/hoffimc89/tinydeskos/blob/HEAD/firmware/main/board.h
[w95]: https://github.com/winitboonkliang/windows95-esp32p4/blob/HEAD/esp/main/board_jc8012p4a1c.h
[exa]: https://github.com/p1ngb4ck/unofficial_guition_esp32p4_repo/blob/HEAD/JC8012P4A1C_I_W_Y/esphome_yaml_example/JC8012P4A1C_I_W_Y.yaml
[esph]: https://github.com/esphome/esphome/blob/dev/esphome/components/mipi_dsi/models/guition.py
[espc]: https://espcontrol.app/screens/jc8012p4a1
[tess]: https://tessera-maxgramser.on-forge.com/docs/screens/jc8012p4a1
[gsl]: https://github.com/esp-arduino-libs/ESP32_Display_Panel/blob/92b790ed6d24b0678e2f45b1fc85f0abd2d41b33/src/drivers/touch/port/esp_lcd_touch_gsl3680.c
[i55]: https://github.com/GalusPeres/HomeTiles/issues/55
[ds]: https://documentation.espressif.com/esp32-p4_datasheet_en.pdf
[hdg]: https://docs.espressif.com/projects/esp-hardware-design-guidelines/en/latest/esp32p4/schematic-checklist-esp32p4.html
