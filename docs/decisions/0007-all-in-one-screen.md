# Decision 7: one all-in-one screen instead of a screen and a board

**Status:** under review, 2026-12-20. The owner said yes before being told that the unit has a camera and a microphone, and then asked for "a screen ONLY". Work on this unit is paused until they choose again. If it stays, it replaces the choice of parts in [decision 4](0004-screen-and-frame.md). The size of the frame in decision 4 stays.

## Context

The owner asked for a cheaper way to build the frame, and pointed out that complete units sell for less than the parts we had chosen. That is right. One complete unit costs about $23 less than our separate screen and board, and it leaves the builder with fewer cables.

## Decision

Build the frame around the **Guition JC8012P4A1**, the version without battery and speaker (`JC8012P4A1C_I_W_Y`). Screen, touch, ESP32-P4, Wi-Fi chip, microSD slot and USB-C come as one piece.

The Waveshare 10.1-DSI-TOUCH-A screen with the ESP32-P4-WIFI6 board stays as the **backup**, for when the Guition unit is out of stock or fails our tests. Its board file and its 3D parts stay in the repo.

| | Guition all-in-one | Waveshare screen and board |
|---|---|---|
| Price, read on 2026-12-20 | $60.99, listed with free shipping | $83.98 before shipping |
| Pieces | 1 | 2, and two cables between them |
| Picture | 10.1 inch, 1280x800, 216.58 x 135.36 mm | The same |
| Outside | 242.80 x 158.70 mm (maker) | Screen 239.0 x 147.0 mm |
| Depth | 22.51 mm (one shop) | 19.5 mm for the stack |
| Screen driver chip | JD9365 | JD9365 |
| Touch chip | GSL3680 | GT911 |
| Flash | 16 MB | 32 MB |
| Card | microSD, under a back cover that comes off by hand | microSD, we choose where it goes |

The $60.99 is a special offer. The page shows $69.31 as the normal price. Import tax is not included in this comparison, because we could not see whether the price covers it. Another shop asks $51.99 plus $27.32 for shipping to the US, so always compare the total.

## Why not a screen without touch

The plug-in screens without touch that we found with a price start at $121. Bare panels without touch cost about $10, but they are sold in bulk and need our own circuit board. Dropping touch would save a single builder nothing.

## Camera and microphone

This was missing when the owner first agreed. It belongs in the comparison:

| | Camera | Microphone | Screen and board, read on 2026-12-20 |
|---|---|---|---|
| Guition all-in-one | Yes, in the version with a C in its name, the only one we found for sale | Yes | $60.99, listed with free shipping |
| Waveshare screen and [ESP32-P4-NANO](https://www.waveshare.com/esp32-p4-nano.htm) | No, only a socket | Yes, on the board | $74.98, if the plain board is the lowest price in the shop's range, before shipping |
| Waveshare screen and ESP32-P4-WIFI6, the backup | No, only a socket | [Yes, on the board](https://www.waveshare.com/wiki/ESP32-P4-WIFI6) | $83.98 before shipping |
| Waveshare screen and [Adafruit Metro ESP32-P4 Hydra](https://www.adafruit.com/product/6536) | No, only a socket | None listed | $89.94 before shipping. The board was out of stock |

- Every board with Wi-Fi and a card slot that we checked has a microphone, except the Adafruit one, whose page does not mention any.
- Our software never starts the camera or the microphone. The printed frame can cover the lens, so it sees nothing.
- The authors of [one open source project](https://github.com/MaxGramser/homeassistant_espscreen/pull/296) say there is a version without the camera. We found no shop that sells it. [One shop](https://www.laskakit.cz/en/guition-jc8012p4a1c-esp32-p4-c6-m5-vyvojovy-modul-s-displejem-10-1--800x1280/) lists the camera as a module on a ribbon connector, so it may unplug. Not confirmed.

## What this costs us

- **The unit is deeper**, so the printed frame gets a little deeper too.
- **There are three versions, with different screens.** Two community guides say the wrong software gives a washed-out picture or a black screen. Our installer has to support each version or tell the builder which one they have.
- **The card sits under the unit's own back cover.** Our printed back has to make it reachable without opening the frame (ST2). No picture we found shows the slot with the cover on.
- **We depend on one maker for everything.** The backup above softens that.
- **There is little official documentation**, and the drawing we found gives the spacing of the six screw posts but not their thread.

## The card slot

Some people report trouble with the card on this unit:

- One owner's card never worked, and the cause was not found. The same software ran with a card on another unit of the same version.
- Other crashes come from the card and the Wi-Fi chip sharing one controller. Our backup board is wired the same way, so this is not a reason to prefer it. The firmware session is working on it.
- One project says this board has no pull-up resistors on the card lines. The circuit board session found them in Guition's circuit diagram: they only work once the firmware has switched on the supply they hang on.
- The same diagram shows the card getting its power from a pin of the main chip. Espressif allows 50 mA there, and a card can need more while writing. That may explain some of the reports, but it is a guess. The diagram seems to be for an older version of the unit. See the [shopping list](../../hardware/shopping-list.md) for the sources.

## Must be tested on the first unit

1. Card and Wi-Fi working at the same time, for days, with a lot of writing to the card.
2. Pulling the card out while the frame reads from it.
3. Where the slot, the plugs and the screw holes are, and which screws fit.
4. Which version it is, and whether the picture is right.
5. Heat with the unit closed inside a printed frame.

**If 1 fails and cannot be fixed in software, try the same test on the backup parts.** They share the controller design, but have their own pull-up resistors and a switch for the card's power, so they may do better.

## Sources

[AliExpress listing](https://www.aliexpress.us/item/3256808603575314.html), [maker's page](https://www.guition.com/esp32p4-display-module/10-1-inch-esp32p4-display-module), [manual with the back cover, copy](https://manuals.plus/ae/1005009147577522), [shop with the depth and shipping price](https://www.surenoo.com/products/23666319), versions: [Tessera](https://tessera-maxgramser.on-forge.com/docs/screens/jc8012p4a1) and [EspControl](https://espcontrol.app/screens/jc8012p4a1), card reports: [HomeTiles issue 55](https://github.com/GalusPeres/HomeTiles/issues/55) and [Windows 95 port](https://github.com/winitboonkliang/windows95-esp32p4), [screens without touch](https://riverdi.com/product-category/10-1-inch-lcd-displays). Everything here was read, not measured. Nobody in this project has held the unit yet.
