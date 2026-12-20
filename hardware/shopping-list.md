# Shopping list for one frame

**No part on this list has a camera. The board has one microphone soldered on, and our software never starts it.**

Every price was read on 2026-12-20, in US dollars, before sales tax. **Nobody in this project has bought or tested these parts yet.**

| # | What | Price | Shipping | Where | Second source |
|---|---|---|---|---|---|
| 1 | Screen, Waveshare **10.1-DSI-TOUCH-A** (SKU 30052) | $54.99 | Seen at checkout | [Waveshare][screen] | [OpenELAB][oe], $67.99, shipping and duty included |
| 2 | Board, Waveshare **ESP32-P4-WIFI6 without soldered pins** (SKU 32020) | $28.99 | Same order | [Waveshare][board], choose "Board only (Standard Ver.)" | [The Pi Hut][ph], UK, £15.10 with tax, choose "With Loose Headers" |
| 3 | microSD card, 32 GB, comes as FAT32 | $13.95 | Seen at checkout | [PiShop.us][card] | Any shop you trust |
| 4 | USB-C supply, 5.1 V 3 A, US plug, fixed cable | $8.80 | Same order as 3 | [PiShop.us][psu] | [Adafruit][ada], $8.74 |
| 5 | USB-A to USB-C **data** cable, only to install the software | $4.95 | Same order as 3 | [PiShop.us][cable] | One you already own |
| 6 | PETG plastic in two colours, 1 kg each | $33.98 | $6.99, [free over $59][bship] | [Bambu Lab][petg] | [Polymaker][poly], $37.98, [shipping $5.99][pship] |
| 7 | **Not final:** 19 screws, M2.5 x 8, Phillips pan head. Buy 20 | $1.00 | Seen at checkout | [Bolt Depot][bolt] | [Zoro][zoro], $13.78 for 250 |

## What it costs

| | Two colours | One colour |
|---|---|---|
| **You buy everything** | **$153.65** | $136.66 |
| You own a card, a supply and a data cable | $125.95 | $108.96 |
| You also own enough PETG | $84.98 | $84.98 |

**You will pay more than this.** Waveshare, PiShop and Bolt Depot only show their shipping at checkout, so it is not included. Sales tax is not included either. Neither is import duty, which [Waveshare leaves to the buyer][wship]. Only the $6.99 from Bambu Lab is in these totals.

**Compare before you order the screen.** OpenELAB asks $13 more than Waveshare, but ships free within the 48 connected US states and includes the duty. It is a sale price, so it can change.

## Do not buy the wrong board

The pins have to be **missing**. Several versions have almost the same name:

| Name | Why not |
|---|---|
| ESP32-P4-WIFI6**-M**, or "with pre-soldered header" | Its pins are 11 mm long and do not fit in the frame. PiShop sells this one for $20.95, so it looks like a bargain |
| **KIT-A** and **KIT-B** | They have the pins and also contain a camera ([package list][board]) |
| ESP32-P4-WIFI6 with "POE-ETH", "DEV-KIT" or "Touch-LCD" in the name | Other boards |

For the screen, look for **10.1-DSI-TOUCH-A**. The "10.1inch DSI LCD (C)" is another model.

## Already in the boxes

**With the screen** ([package list][screen]):

| In the box | Do you need it? |
|---|---|
| 2 ribbon cables, 22 pins, about 200 mm | Yes, one. It carries the picture |
| Power cable, 2 pins to 4 pins, about 150 mm | Yes. It powers the screen from the board |
| Display cable, 12 cm | No |
| Power cable, 2 pins to 3 pins | No |
| Pack of screws | No. The page does not give their size |

**With the board:** two loose rows of pins. Leave them out. Nothing in this frame is soldered.

## Good to know

- **Camera and microphone:** we checked the board in its [circuit diagram][sch]. It has an empty socket for a camera. The screen's [page][screen] and [wiki][wiki] mention neither a camera nor a microphone.
- **Card:** cards over 32 GB usually come as exFAT, and the frame has to erase those first ([decision 3](../docs/decisions/0003-card-file-system.md)). This card comes without an adapter for a computer.
- **Supply:** the screen alone needs 0.8 A or more ([wiki][wiki]). Use one that gives 5 V and 3 A. Outside the US, buy one with your own plug.
- **Data cable:** the supply's cable is fixed to it, so it cannot connect the frame to a computer. Some cables only charge. The shop does not say outright that this one carries data.
- **Plastic:** about 340 g for the whole frame, both colours together. That is an estimate and can be off by a third. The second colour is only for the light inner edge.
- **Screws:** the number and size can still change with the final 3D parts. These fit a normal Phillips #1 screwdriver. Shipping will probably cost more than the screws, so try a local shop first.
- **Not checked:** shops outside the US, apart from the one listed. If you find a better one, [tell us](../CONTRIBUTING.md).

[screen]: https://www.waveshare.com/10.1-dsi-touch-a.htm
[oe]: https://openelab.com/products/waveshare-10-1inch-dsi-point
[board]: https://www.waveshare.com/esp32-p4-wifi6.htm?sku=32020
[ph]: https://thepihut.com/products/esp32-p4-wi-fi-6-dev-board
[card]: https://www.pishop.us/product/microsd-card-32-gb-class-10-blank/
[psu]: https://www.pishop.us/product/raspberry-pi-15w-power-supply-us-black/
[ada]: https://www.adafruit.com/product/4298
[cable]: https://www.pishop.us/product/usb-type-c-to-usb-2-0-a-male-cable-3ft/
[petg]: https://us.store.bambulab.com/products/petg-basic
[bship]: https://us.store.bambulab.com/policies/shipping-policy
[poly]: https://shop.polymaker.com/products/petg
[pship]: https://shop.polymaker.com/policies/shipping-policy
[bolt]: https://boltdepot.com/Product-Details?product=6821
[zoro]: https://www.zoro.com/boltsandnutscom-m25-045-x-8-mm-phillips-pan-machine-screw-zinc-plated-steel-125-pk-m25c08pphmsz-125/i/G414475668/
[wship]: https://www.waveshare.com/shipping
[wiki]: https://www.waveshare.com/wiki/10.1-DSI-TOUCH-A
[sch]: https://files.waveshare.com/wiki/ESP32-P4-WIFI6/ESP32-P4-WIFI6.pdf
