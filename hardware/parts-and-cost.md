# Parts and cost

**The kit uses the Guition JC8012P4A1, at $60.99 with the screen included. Our own board is on hold.** With the Waveshare screen, our board costs more at 10, 100 and 1,000 pieces. Only a bare panel could change that, from roughly 25 to 50 frames. We have not found a panel that is confirmed to fit.

What a builder pays for one whole frame is in the [shopping list](shopping-list.md).

Prices read on 2026-12-20 in US dollars. Those for our board, the Waveshare parts and the bare panels are without shipping, duty or tax. **These are calculations from price lists, not quotes.** Nothing was ordered.

## Our board against the all-in-one unit

Electronics and screen together, for one frame:

| | 10 units | 100 units | 1,000 units |
|---|---|---|---|
| **[Guition JC8012P4A1][gui]**, listed with free shipping | $60.99 | $60.99 | $60.99 |
| Our board + Waveshare screen | $84.47 | $66.68 | $63.94 |
| Our board costs more by | $23.48 | $5.69 | $2.95 |
| Our board + bare panel, low to high | $43.15 to $62.85 | $24.93 to $35.23 | $21.61 to $28.31 |

**So the conclusion in the [plan](../docs/plan.md) is right for the listed prices.** Three things to know:

- **$60.99 is the price of one piece on a special offer.** The page shows $69.31 as the normal price and allows 20 pieces per buyer. The figures for 100 and 1,000 assume the same price, because we have no quote.
- **At $69.31 the order turns around.** Our board with the Waveshare screen would then be $2.63 cheaper at 100 and $5.37 at 1,000. Shipping for our parts is not in those figures and could use that up.
- **The gap at 1,000 is too small to rely on.** Waveshare lists no price above 100 either.

### When a bare panel would pay off

Our estimate of how many frames it takes before our board is cheaper than the Guition unit:

| What is counted | Panel at the low price | Panel at the high price |
|---|---|---|
| Parts and assembly only | Under 10 | 12 |
| The same, plus one round of 10 test boards, about $330 | 15 | 33 |
| The same, plus two rounds. The plan expects two | 24 | 51 |
| The same, plus $10 a frame for touch | 33 | 100 |

**Not a reason to start now.** These panels have no touch and no housing, and the Guition unit has both. The low-price one, from Ronbo, does not fit the circuit as drawn. The high-price one, from Ask Display, does not say which connector it has.

- **From price lists:** the parts, the assembly fees and the panels. Low is $10.30 up to 99 pieces and $9.70 from 100. High is $30 and $20, where the $30 is a price for samples.
- **Estimated:** the bare circuit board at any number other than 100, the two rounds of test boards, and the $10 for touch, which is a plain guess.
- **Left out:** shipping, duty, a housing, design work, and radio and safety tests. All of them push the number up.

## Our board against the backup board, ESP32-P4-WIFI6

This compares our board with the board of the backup parts. With the same screen, ours costs about $2.80 more at 10 units and saves about $14 from 100.

Board alone:

| | 10 units | 100 units | 1,000 units |
|---|---|---|---|
| **Our board**, for the Waveshare screen | $31.08 | $14.41 | $11.67 |
| Ready-made ESP32-P4-WIFI6 | $28.31 | $28.31 | $28.31 |
| Our board | costs $2.77 more | saves $13.90 | saves $16.64 |

Board and screen together:

| | 10 units | 100 units | 1,000 units |
|---|---|---|---|
| **Our board** + Waveshare screen | $84.47 | $66.68 | $63.94 |
| Ready-made board + Waveshare screen | $81.70 | $80.58 | $80.58 |
| **Our board** + bare panel, low to high | $43.15 to $62.85 | $24.93 to $35.23 | $21.61 to $28.31 |

## Prices of the backup board and its kits

From [Waveshare's shop][p4w]. All were listed as in stock.

| Version | SKU | One | Four or more | What is in it |
|---|---|---|---|---|
| **ESP32-P4-WIFI6**, plain. The one we need | 32020 | $28.99 | $28.31 | Board, two loose pin headers |
| ESP32-P4-WIFI6-M | 31647 | $29.99 | $29.31 | Board with soldered pins |
| ESP32-P4-WIFI6-KIT-A | 32021 | $40.99 | $39.63 | The -M board, speaker, camera, cables |
| ESP32-P4-WIFI6-KIT-B | 32022 | $84.99 | $82.95 | The -M board, 10.1-DSI-TOUCH-A screen, speaker, cables |

- The [10.1-DSI-TOUCH-A][dsi] screen alone is $54.99, $53.39 from 10 and $52.27 from 100.
- One plain board and one screen cost $83.98, about $1 less than KIT-B. KIT-B lists the cables we need, but its soldered pins make the frame about 8 mm deeper ([decision 4](../docs/decisions/0004-screen-and-frame.md)).
- Waveshare lists no price for 1,000. A quote could be lower.

It is not quite like for like. The ready-made board also has sound and a camera socket. Ours has a second button, a card-inserted signal and a light the firmware can control instead.

## What our board costs

With the socket for the Waveshare screen:

| | 10 units | 100 units | 1,000 units |
|---|---|---|---|
| Parts | $13.32 | $10.66 | $9.54 |
| Bare circuit board | $4.28 | $1.06 | $0.77 |
| Assembly | $13.48 | $2.69 | $1.36 |
| **Board, finished** | $31.08 | $14.41 | $11.67 |

With the bare panel circuit instead: $32.85, $15.23 and $12.31.

How this was worked out:

- **Parts:** each price is the one for the quantity needed, rounded up to the seller's smallest pack. No spares are included.
- **Bare board:** 100 x 100 mm, 4 layers. 100 boards cost $106.30 at [JLCPCB][pcb], in a post from March 2024. The figures for 10 and 1,000 are our estimate from the same price per area. Controlled impedance, which we need, is not included. A smaller board saves little: a quarter of this size would take off about $0.50 each at 100 units.
- **Assembly:** [JLCPCB's fee list][asm] of 2026-10-22, standard service, parts on one side. Setup $25.56, stencil $8.21, $1.53 for each of 39 kinds of part, fixtures, $0.0016 for each of 532 joints, and one X-ray per board.

**Not included:** shipping, duty, tax, failed boards, testing, the design itself, radio and safety tests, power supply, holder, frame and card.

## Supply problems

- **ESP32-P4NRW32X, the main chip.** LCSC had none. DigiKey Ireland had 1,032, so 1,000 units would take nearly all of them. The assembly house may need them sent in, which costs extra.
- **10 nF capacitor C15195.** None in stock. This is a common part with many replacements.

## Parts list

Price for one piece at each build size. One board has 133 parts of 39 kinds.

| Part | Order code | Per board | 10 units | 100 units | 1,000 units | Source |
|---|---|---|---|---|---|---|
| Main chip, 32 MB memory | ESP32-P4NRW32X | 1 | 5.56 | 4.68 | 4.36 | [DigiKey](https://www.digikey.ie/en/products/detail/espressif-systems/ESP32-P4NRW32X/30310797) |
| Wi-Fi module | ESP32-C6-MINI-1-N4 | 1 | 3.51 | 2.91 | 2.79 | [C5736265](https://www.lcsc.com/product-detail/C5736265.html) |
| Flash, 16 MB | GD25Q128ESIGR | 1 | 1.08 | 0.86 | 0.69 | [C2928891](https://www.lcsc.com/product-detail/C2928891.html) |
| microSD slot | 1040310811 | 1 | 0.54 | 0.41 | 0.33 | [C585350](https://www.lcsc.com/product-detail/C585350.html) |
| Capacitor 0.1 uF | CL05B104KB54PNC | 27 | 0.0086 | 0.0064 | 0.0047 | [C307331](https://www.lcsc.com/product-detail/C307331.html) |
| Card static protection | TPD4E05U06DQAR | 2 | 0.0998 | 0.0722 | 0.0645 | [C138714](https://www.lcsc.com/product-detail/C138714.html) |
| USB-C socket | TYPE-C-31-M-12 | 1 | 0.19 | 0.15 | 0.11 | [C165948](https://www.lcsc.com/product-detail/C165948.html) |
| USB static protection | USBLC6-2SC6 | 1 | 0.16 | 0.13 | 0.0959 | [C7519](https://www.lcsc.com/product-detail/C7519.html) |
| Capacitor 10 uF | CL05A106MQ5NUNC | 8 | 0.0192 | 0.0192 | 0.0098 | [C15525](https://www.lcsc.com/product-detail/C15525.html) |
| Capacitor 22 uF | CL21A226MAQNNNE | 3 | 0.0504 | 0.0411 | 0.0324 | [C45783](https://www.lcsc.com/product-detail/C45783.html) |
| 5 V socket for the screen | 532610471 | 1 | 0.14 | 0.11 | 0.0841 | [C696092](https://www.lcsc.com/product-detail/C696092.html) |
| Resettable fuse, 2.6 A | SMD1812P260TF | 1 | 0.13 | 0.10 | 0.0881 | [C21003](https://www.lcsc.com/product-detail/C21003.html) |
| 22 pin screen socket | AFC01-S22FCA-00 | 1 | 0.13 | 0.10 | 0.0786 | [C262668](https://www.lcsc.com/product-detail/C262668.html) |
| Crystal 40 MHz | X322540MPB4SI | 1 | 0.11 | 0.0859 | 0.0652 | [C9010](https://www.lcsc.com/product-detail/C9010.html) |
| Coil 2.2 uH | ANR4030T2R2M | 2 | 0.0490 | 0.0391 | 0.0304 | [C6364806](https://www.lcsc.com/product-detail/C6364806.html) |
| Core supply chip | TLV62569DBVR | 1 | 0.0821 | 0.0663 | 0.0514 | [C141836](https://www.lcsc.com/product-detail/C141836.html) |
| Card power switch | AO3401A | 1 | 0.0795 | 0.0627 | 0.0469 | [C15127](https://www.lcsc.com/product-detail/C15127.html) |
| 3.3 V supply chip | TPS563201DDCR | 1 | 0.0643 | 0.0517 | 0.0451 | [C116592](https://www.lcsc.com/product-detail/C116592.html) |
| Surge protection | SMBJ5.0A | 1 | 0.0591 | 0.0489 | 0.0438 | [C113974](https://www.lcsc.com/product-detail/C113974.html) |
| Capacitor 10 uF 25 V | CL21A106KAYNNNE | 2 | 0.0222 | 0.0167 | 0.0125 | [C15850](https://www.lcsc.com/product-detail/C15850.html) |
| Capacitor 1 uF | CL05A105KA5NQNC | 9 | 0.0044 | 0.0044 | 0.0030 | [C52923](https://www.lcsc.com/product-detail/C52923.html) |
| Push button | TS-1187A-B-A-B | 2 | 0.0198 | 0.0151 | 0.0130 | [C318884](https://www.lcsc.com/product-detail/C318884.html) |
| Capacitor 4.7 uF | CL10A475KO8NNNC | 2 | 0.0137 | 0.0103 | 0.0077 | [C19666](https://www.lcsc.com/product-detail/C19666.html) |
| Resistor 0R | 0402WGF0000TCE | 20 | 0.0011 | 0.0008 | 0.0007 | [C17168](https://www.lcsc.com/product-detail/C17168.html) |
| Capacitor 1 uF 50 V | CL21B105KBFNNNE | 1 | 0.0209 | 0.0162 | 0.0142 | [C28323](https://www.lcsc.com/product-detail/C28323.html) |
| Capacitor 12 pF | CL05C120JB5NNNC | 2 | 0.0064 | 0.0064 | 0.0051 | [C26406](https://www.lcsc.com/product-detail/C26406.html) |
| Resistor 51k | 0402WGF5102TCE | 11 | 0.0011 | 0.0009 | 0.0007 | [C25794](https://www.lcsc.com/product-detail/C25794.html) |
| Resistor 10k | 0402WGF1002TCE | 11 | 0.0010 | 0.0007 | 0.0005 | [C25744](https://www.lcsc.com/product-detail/C25744.html) |
| Capacitor 22 pF | CL05C220JB5NNNC | 1 | 0.0083 | 0.0083 | 0.0066 | [C70464](https://www.lcsc.com/product-detail/C70464.html) |
| Status light | KT-0603R | 1 | 0.0077 | 0.0077 | 0.0059 | [C2286](https://www.lcsc.com/product-detail/C2286.html) |
| Capacitor 10 nF | CL05B103KB5NNNC | 2 | 0.0030 | 0.0030 | 0.0023 | [C15195](https://www.lcsc.com/product-detail/C15195.html) |
| Resistor 499k | 0402WGF4993TCE | 2 | 0.0018 | 0.0018 | 0.0014 | [C25793](https://www.lcsc.com/product-detail/C25793.html) |
| Resistor 22R | 0402WGF220JTCE | 2 | 0.0010 | 0.0010 | 0.0008 | [C25092](https://www.lcsc.com/product-detail/C25092.html) |
| Resistor 1k | 0402WGF1001TCE | 2 | 0.0010 | 0.0010 | 0.0008 | [C11702](https://www.lcsc.com/product-detail/C11702.html) |
| Resistor 2.2k | 0402WGF2201TCE | 2 | 0.0010 | 0.0010 | 0.0008 | [C25879](https://www.lcsc.com/product-detail/C25879.html) |
| Resistor 5.1k | 0402WGF5101TCE | 2 | 0.0008 | 0.0008 | 0.0006 | [C25905](https://www.lcsc.com/product-detail/C25905.html) |
| Resistor 4.02k | 0402WGF4021TCE | 1 | 0.0013 | 0.0013 | 0.0010 | [C43251](https://www.lcsc.com/product-detail/C43251.html) |
| Resistor 33.2k | 0402WGF3322TCE | 1 | 0.0011 | 0.0011 | 0.0008 | [C122548](https://www.lcsc.com/product-detail/C122548.html) |
| Resistor 100k | 0402WGF1003TCE | 1 | 0.0010 | 0.0010 | 0.0007 | [C25741](https://www.lcsc.com/product-detail/C25741.html) |

The main chip was priced in euros at DigiKey Ireland and converted at 1.0704, the rate of 2026-12-18 from [frankfurter.dev](https://api.frankfurter.dev/v1/latest?base=EUR&symbols=USD). LCSC listed it at $8.08 for 10 and $7.39 for 100.

### Extra parts for a bare panel

These replace the two screen sockets and their small parts. The circuit also uses a few more of the common resistors and capacitors above.

| Part | Order code | Per board | 10 units | 100 units | 1,000 units | Source |
|---|---|---|---|---|---|---|
| 40 pin screen socket | FH12-40S-0.5SH(55) | 1 | 0.60 | 0.46 | 0.39 | [C202114](https://www.lcsc.com/product-detail/C202114.html) |
| Backlight driver | TPS61169DCKR | 1 | 0.42 | 0.31 | 0.21 | [C71045](https://www.lcsc.com/product-detail/C71045.html) |
| 1.8 V regulator | ME6211C18M5G-N | 1 | 0.0651 | 0.0519 | 0.0454 | [C236671](https://www.lcsc.com/product-detail/C236671.html) |
| Coil 10 uH | ANR4030T100M | 1 | 0.0440 | 0.0347 | 0.0301 | [C6808095](https://www.lcsc.com/product-detail/C6808095.html) |
| Diode | SS16 | 1 | 0.0221 | 0.0221 | 0.0188 | [C2481](https://www.lcsc.com/product-detail/C2481.html) |
| Resistor 2.55R | 0603WAF255KT5E | 1 | 0.0023 | 0.0023 | 0.0017 | [C407529](https://www.lcsc.com/product-detail/C407529.html) |
| Resistor 12k | 0402WGF1202TCE | 1 | 0.0009 | 0.0009 | 0.0007 | [C25752](https://www.lcsc.com/product-detail/C25752.html) |

Panel prices: [Ronbo][ronbo] at $10.30, $9.70 and $9.30 is the low end. [Ask Display][ask] at $30, $20 and $16 is the high end. Ronbo's panel has a 31 pin cable, so it does **not** fit the circuit as drawn. Ask Display does not state its connector.

[gui]: https://www.aliexpress.us/item/3256808603575314.html
[p4w]: https://www.waveshare.com/esp32-p4-wifi6.htm?sku=32020
[dsi]: https://www.waveshare.com/10.1-dsi-touch-a.htm
[pcb]: https://jlcpcb.com/blog/special-discount-on-quality-4-layers-pcbs
[asm]: https://jlcpcb.com/help/article/pcb-assembly-price
[ronbo]: https://ronboelectronics.en.made-in-china.com/product/bAvprIVDnohj/China-10-1-TFT-Display-800X1280-Tablet-IPS-LCD-Panel-with-Driver-Jd9365da.html
[ask]: https://askdisplay.en.made-in-china.com/product/hnurjawxgSRq/China-2024-10-1-Inch-TFT-LCD-High-Resolution-800X1280-High-Quality-Touch-LCD-TFT-Display.html
