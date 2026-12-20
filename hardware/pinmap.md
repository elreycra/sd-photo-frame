# Pin map

For anyone who works on the firmware. Version 0.3, 2026-12-20. **Nothing here was tested on hardware.** You do not need this page to build a frame.

- [The board in the frame](#the-board-in-the-frame), Waveshare ESP32-P4-WIFI6
- [Our own board](#our-own-board), a design on paper

The firmware keeps one file per board in [firmware/boards](../firmware/boards). The pins of the Guition unit, which we do not use, are on [their own page](on-hold/guition-jc8012p4a1.md).

## The board in the frame

Waveshare ESP32-P4-WIFI6 with the 10.1-DSI-TOUCH-A screen. From [Waveshare's schematic][ws] and [its code][bsp]. The firmware's own board file was written separately from the same documents, and the pins agree.

| Signal | GPIO | Notes |
|---|---|---|
| Picture data and clock | Fixed DSI pins | 2 lanes |
| Control bus SDA, SCL | 7, 8 | Touch and brightness |
| Screen reset, backlight, touch reset, touch signal | None | Not in the cable |
| Card D0, D1, D2, D3 | 39, 40, 41, 42 | microSD, slot 0 |
| Card CLK, CMD | 43, 44 | |
| Card power | 45 | Low = on. **On** at start. The card gets a fixed 3.3 V |
| Card inserted | None | Only a failed read shows that the card is gone |
| Wi-Fi D0, D1, D2, D3 | 14, 15, 16, 17 | To the ESP32-C6 |
| Wi-Fi CLK, CMD | 18, 19 | |
| Wi-Fi reset | 54 | Low = reset |
| BOOT button | 35 | Low = pressed. The only button a program can read |
| Log out, log in | 37, 38 | Through a serial chip to the USB-C socket |
| Sound and microphone | 9 to 13, and 53 | Not used. Our software never starts them |

- **Supplies inside the chip:** regulator channel 3 at 2.5 V must be on before DSI starts. Channel 4 feeds the pull-ups of the card lines, so turn it on before touching the card.
- **Flash:** 32 MB.
- **Status light:** none that the firmware can control.
- **Camera:** there is an empty socket and no camera.
- **Updating the Wi-Fi chip by wire:** by hand, on header H4.

## Our own board

**This board does not exist.** The pins come from schematic Rev 0.1 in [kicad/](kicad/README.md), which was checked on a computer only. It uses the same pins as the board above for the picture, the control bus, the card lines and the Wi-Fi bus. These differ:

| | Board in the frame | Our own board |
|---|---|---|
| Card power | GPIO45, low = on. On at start | GPIO21, low = on. **Off** at start |
| Card inserted signal | None | GPIO10, low = card in |
| Buttons | GPIO35 | GPIO35 and GPIO9 |
| Status light | None | GPIO22, high = on |
| USB-C | Through a serial chip to GPIO37 and 38 | Straight to the chip, GPIO24 and 25 |
| Flash | 32 MB | 16 MB |
| Wi-Fi chip update by wire | By hand on header H4 | The main chip can do it, GPIO28, 29, 30 |
| Sound and microphone | Yes | None |

"Chip pin" below is the number on the ESP32-P4 package, from its [datasheet][ds] v0.7, table 2-1.

### Screen: Waveshare 10.1-DSI-TOUCH-A

| Signal | GPIO | Chip pin | Notes |
|---|---|---|---|
| Picture data and clock | Fixed DSI pins | 35 to 40 | 2 lanes |
| Control bus SDA | 7 | 7 | 2.2k pull-up on the board |
| Control bus SCL | 8 | 8 | 2.2k pull-up on the board |

- **No reset or backlight pin.** Waveshare's code sets the brightness by writing 0 to 255 to register `0x96` at I²C address `0x45`, at 100 kHz.
- **Touch** is a GT911 at address `0x5D` or `0x14` in the same code.
- **Screen power:** internal regulator channel 3 at 2.5 V must be on before DSI starts.
- **Settings in Waveshare's code:** 1500 Mbit/s per lane, pixel clock 80 MHz. Horizontal pulse, back, front: 20, 20, 40. Vertical: 4, 10, 30.
- The panel is 800 wide and 1280 high. Landscape needs a quarter turn in software.

### microSD card, slot 0

| Signal | GPIO | Chip pin | Notes |
|---|---|---|---|
| D0, D1, D2, D3 | 39, 40, 41, 42 | 80, 81, 82, 83 | Fixed pins for slot 0 |
| CLK | 43 | 84 | |
| CMD | 44 | 86 | |
| Card power | 21 | 23 | **Low = on.** Off until firmware turns it on |
| Card inserted | 10 | 11 | Low = card in. microSD has no write protect switch |

The card lines run from internal regulator channel 4, at 3.3 V or 1.8 V.

**To restart a card that has switched to 1.8 V, remove its power:**

1. Stop the bus and release the card pins.
2. Turn off regulator channel 4.
3. Set GPIO21 high and wait. The supply drains with a time constant of about 10 ms, so start with 100 ms and measure it.
4. Set channel 4 to 3.3 V, then GPIO21 low.

### Wi-Fi module, ESP32-C6

| Signal | P4 GPIO | Chip pin | C6 pin |
|---|---|---|---|
| D0, D1, D2, D3 | 14, 15, 16, 17 | 15, 16, 17, 18 | IO20, IO21, IO22, IO23 |
| CLK | 18 | 19 | IO19 |
| CMD | 19 | 20 | IO18 |
| Reset, low = reset | 54 | 98 | EN |
| Spare signal | 6 | 6 | IO2 |
| Boot select, low = update mode | 30 | 60 | IO9 |
| P4 sends | 28 | 57 | RXD0 |
| P4 receives | 29 | 58 | TXD0 |

To update the C6: hold GPIO30 low, pulse GPIO54 low, then talk over GPIO28 and 29. Leave GPIO30 as an input in normal use. A new module does not contain the network firmware this design needs, so this step is required once.

### Buttons, light, USB, log

| Signal | GPIO | Chip pin | Notes |
|---|---|---|---|
| Button 1, also BOOT | 35 | 66 | Low = pressed. Held at power-on, it starts download mode |
| Button 2, NEXT | 9 | 10 | Low = pressed |
| Status light | 22 | 24 | High = on |
| USB D- | 24 | 52 | Built-in USB serial and JTAG |
| USB D+ | 25 | 53 | |
| Log out, TXD0 | 37 | 69 | Test pad |
| Log in, RXD0 | 38 | 70 | Test pad |
| Boot setting | 36 | 68 | 10k pull-up. Do not use |

### Only with a bare panel

Not fitted on the first board. See [screen-choice.md](screen-choice.md).

| Signal | GPIO | Chip pin | Notes |
|---|---|---|---|
| Backlight | 26 | 55 | PWM, 5 to 100 kHz, high = brighter. 0% turns the driver off |
| Panel reset | 27 | 56 | Low = reset |

### Free pins on our own board

GPIO0, 1, 11, 12, 13, 20, 23, 31, 32, 33 and 49 to 53.

Avoid these:

- **GPIO2 to 5:** JTAG.
- **GPIO34:** read by the chip at start-up.
- **GPIO45 to 48:** they share the card's supply, so they move between 3.3 V and 1.8 V and have no power when the card is off.

Turn on the internal pull-up or pull-down for unused pins, as Espressif's [design guidelines][hdg] advise.

### Chip revision

Our own board works **only with ESP32-P4 revision 3.x**, because pin 54 is a supply pin there. For the board in the frame, Waveshare's shop page names ESP32-P4NRW32X, the 3.x part, but its schematic says ESP32-P4NRW32. Read the real revision with `esptool` when the board arrives.

[ws]: https://files.waveshare.com/wiki/ESP32-P4-WIFI6/ESP32-P4-WIFI6-datasheet.pdf
[bsp]: https://github.com/waveshareteam/Waveshare-ESP32-components/tree/master/bsp/esp32_p4_platform
[ds]: https://documentation.espressif.com/esp32-p4_datasheet_en.pdf
[hdg]: https://docs.espressif.com/projects/esp-hardware-design-guidelines/en/latest/esp32p4/schematic-checklist-esp32p4.html
