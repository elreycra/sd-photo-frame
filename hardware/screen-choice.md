# Screen choice

**What the kit uses, since [decision 7](../docs/decisions/0007-all-in-one-screen.md):**

- **Guition JC8012P4A1.** Screen, touch, main chip, Wi-Fi and card slot in one piece. It needs no separate screen, so it is not in the table below.
- **Backup: Waveshare 10.1-DSI-TOUCH-A** with the ESP32-P4-WIFI6 board.
- **The bare panels below are only for our own circuit board**, which is on hold.

Prices read on 2026-12-20, in US dollars, without shipping or tax. **No screen has been bought or tested.**

## Recommendation for our own board

1. **First version: Waveshare 10.1-DSI-TOUCH-A.** It is in stock, its cable pinout is published, and Waveshare publishes ESP32-P4 code for it.
2. **Before building in numbers: get a quote for a bare panel** with a JD9365DA driver chip and the 40 pin order of the FX panel below. The Waveshare screen costs about $52. Bare panels are listed at about $10 to $20 in quantity. No other part saves this much.

**What is not solved:** the brief for our own board asks for a screen with two sellers. We do not have that yet. The Waveshare screen comes from one maker. For the 40 pin bare panel we found one datasheet without a price, and the bare panels with a price either use another connector or do not say which one they use.

The schematic covers both. The 22 pin socket for the Waveshare screen is fitted. The bare panel circuit is drawn but not fitted.

## Options

All are 10.1 inch, 800 x 1280 pixels, with MIPI DSI. They are upright (portrait) panels, so the firmware has to turn the picture for a landscape frame.

| | Waveshare 10.1-DSI-TOUCH-A | FX 10.1 WXGA | Ronbo RB101M31N01B | Ask Display ASK1010NC01N8012R01C01 | HYS-101BM8S4P004-T1 |
|---|---|---|---|---|---|
| Type | Finished screen with touch and its own electronics | Bare panel | Bare panel | Bare panel | Bare panel with touch |
| Price, 10 | $53.39 | Not published | $10.30 | $30, as a sample | Not published |
| Price, 100 | $52.27 | Not published | $9.70 | $20 | Not published |
| Price, 1,000 | $52.27 | Not published | $9.30 | $16 | Not published |
| Driver chip | JD9365, going by Waveshare's code | JD9365DA-H3 | JD9365DA | JD9365DA | JD9365DA-H3 |
| Connector | 22 pin, 0.5 mm, plus a 5 V cable | 40 pin, 0.5 mm | 31 pin, 0.3 mm | Not stated | 40 positions, another pin order |
| Supply | 4.75 to 5.3 V, 0.8 A or more | 3.3 V, and 1.8 or 3.3 V for logic | 1.8 and 3.3 V | 3.3 V | 2.8 to 3.4 V |
| Backlight | Built in, set over the control bus | 24 V, current unclear, see below | 3 in series, 9 rows. Current not stated | Not stated | 22.4 to 25.6 V, 100 mA |
| Brightness, cd/m² | 400 | 400 | 280 | 280 | Not compared |
| Outside, mm | 239.0 x 147.0 x 10.8 | 228.6 x 143 x 2.6 | 228.64 x 143.04 x 2.6 | 228.6 x 143 x 2.5 | 247 x 157 x 4.26 |
| Datasheet | Wiki and 3D model, no full datasheet | Yes, with start-up code | No link found | No link found | Yes |
| Source | [shop][w1], [wiki][w2], [code][w3] | [page][f1], [datasheet][f2] | [listing][r] | [listing][a] | [page][h1], [datasheet][h2] |

Also seen, but not worth pursuing now:

- [Orient Display AFC8001280A0-10.1INTM-I][o]: $84.87, 18 in stock. Too expensive.
- [Startek SQ101WXFID011][s]: JD9365DA, 300 cd/m², no price.
- [Zhunyi Z101027-Y1-04][z]: JD9365DA-H3. The title says 31 pins and the table says 24.

## Two lanes are enough

The ESP32-P4 has two DSI data lanes of up to 1.5 Gbit/s each. Most of these panels are sold as four lane.

- **The driver chip can use two.** The [JD9365DA-H3 datasheet][jd] has a register for the number of lanes, and [Waveshare's code][w3] sets it to two.
- **The speed fits.** 80 MHz x 24 bits / 2 lanes = 960 Mbit/s per lane, before overhead. These settings give about 68 pictures a second.
- **One seller disagrees.** The FAQ on lcddisplay.co says the P4 needs 30 Hz or 18 bit colour at this size. The sum above and Waveshare's published settings do not support that. Check it on the prototype.

The start-up code in the FX datasheet is for four lanes: register `0x80` is `0x03`. For the P4 it has to be `0x01`.

## Know this before choosing a bare panel

- **There is no standard pinout.** FX and HYS use the same driver chip and a 40 position cable, but the pins are in a different order. A wrong match puts about 24 V on the wrong pins.
- **The order we drew is the FX one.** Waveshare's all-in-one ESP32-P4 unit uses the same order on its socket J11, except pin 4, which is ground on FX and open on Waveshare ([schematic][j11]).
- **The FX backlight data contradicts itself.** The table says 24 V, 140 mA and 21 LEDs. The drawing says 32 LEDs, 22.4 to 25.6 V and 80 mA. The circuit is set to the safer 80 mA. Ask the seller.
- **It needs a new holder.** A bare panel is 2.6 mm thick, with no metal back and no screw posts.

## Questions for sellers

1. Is the cable 40 pin, 0.5 mm, in the FX pin order? Which side are the contacts on?
2. Is two lane mode supported, and can you send the start-up code for it?
3. What are the backlight voltage and current?
4. What is the price at 10, 100 and 1,000, with shipping?
5. How long will this model be made?

## Not checked

- Everything above comes from datasheets, shop pages and published code. Nothing was measured.
- Which way the contacts face on the 22 pin cable after it is folded behind the screen. The socket on our board needs them facing the board.
- Any price for a 40 pin panel in the FX order.

[w1]: https://www.waveshare.com/10.1-dsi-touch-a.htm
[w2]: https://www.waveshare.com/wiki/10.1-DSI-TOUCH-A
[w3]: https://github.com/waveshareteam/Waveshare-ESP32-components/tree/master/bsp/esp32_p4_platform
[f1]: https://lcddisplay.co/en/10-1-inch-800x1280-wxga-lcd-panel/
[f2]: https://lcddisplay.co/wp-content/uploads/2023/01/10.1WXGA.pdf
[r]: https://ronboelectronics.en.made-in-china.com/product/bAvprIVDnohj/China-10-1-TFT-Display-800X1280-Tablet-IPS-LCD-Panel-with-Driver-Jd9365da.html
[a]: https://askdisplay.en.made-in-china.com/product/hnurjawxgSRq/China-2024-10-1-Inch-TFT-LCD-High-Resolution-800X1280-High-Quality-Touch-LCD-TFT-Display.html
[h1]: https://hys-display.com/product/10-1inch-8001280-ips-tft-lcd-display/
[h2]: https://hys-display.com/wp-content/uploads/2026/02/10.1inch-8001280-IPS-TFT-LCD-Display.pdf
[o]: https://orientdisplay.com/products/10-1-ips-tft-with-pcap-800x1280-all-viewing-angle-medium-brightness-mipi-interface/
[s]: http://en.starteque.com/product/1694-SQ101WXFID011-10.1-inch-IPS-800x1280-MIPI-Interface-high-contrast-JD9365DA-Driver-IC-Industrial-LCD-display-module.html
[z]: https://www.globalsources.com/product/10-1-inch-tft-lcd_1194578595f.htm
[jd]: https://dl.espressif.com/AE/esp-iot-solution/JD9365DA-H3_DS_V0.01_20200819.pdf
[j11]: https://raw.githubusercontent.com/waveshareteam/ESP32-P4-WIFI6-Touch-LCD-X/HEAD/schematic/ESP32-P4-WIFI6-Touch-LCD-X-Schematic.pdf
