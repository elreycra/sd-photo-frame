# Shopping list for one frame

**First version, 2026-12-20. Nothing has been bought or tried, so do not order from this list yet.** Prices are in US dollars from shops that ship within the US, before sales tax.

| # | What | Price | Shipping | Where |
|---|---|---|---|---|
| 1 | Guition JC8012P4A1, version `JC8012P4A1C-I-W-Y` | $60.99 | Free | [AliExpress][unit] |
| 2 | microSD card, 32 GB, SanDisk Ultra | $13.95 | Seen at checkout | [PiShop.us][card] |
| 3 | USB-C supply, 5.1 V 3 A, with US plug and fixed cable | $8.80 | Same order | [PiShop.us][psu] |
| 4 | USB-A to USB-C data cable, only to install the software | $4.95 | Same order | [PiShop.us][cable] |
| 5 | PETG plastic, 1 kg on a spool | $16.99 | $6.99 for the order, [free over $59][bship] | [Bambu Lab][petg] |
| 6 | **Open:** screws, M2.5 x 8, pack of 20 | $1.04 | Same order | [Bambu Lab][screws] |
| | **Total** | **$106.72** | **$6.99**, plus PiShop's | |

**Honest total: $113.71, plus shipping from PiShop and tax.** PiShop only shows its shipping at checkout, so we could not read it.

| If you | Goods cost |
|---|---|
| Buy everything | $106.72 |
| Already have the data cable, and count only the plastic used | $90.56 |
| Only count the unit, the card and the supply | $83.74 |

**The earlier goal of $70 is out of reach** unless you already own a card, a supply and some plastic. The unit alone leaves $9.

## Notes

- **This unit has a camera and a microphone.** The frame does not use them. See the [pin map](pinmap.md).
- **The unit's price can change.** $60.99 is a special offer, and the page shows $69.31 as the normal price. We could not see whether import tax is included.
- **Card:** 32 GB cards come as FAT32, which the frame can read ([PiShop][card] says so too). Larger ones come as exFAT, and the frame has to erase those first ([decision 3](../docs/decisions/0003-card-file-system.md)). The card comes without an adapter for a computer.
- **The card may still change after the first test.** In the unit's [circuit diagram][tf] the card gets its power from a pin of the main chip, and [Espressif][hdg] allows 50 mA there. Cards can need more while writing.
- **Supply:** the maker gives about 0.7 A at 5 V for the unit, so 3 A is plenty. A USB-C phone charger should also work, because the [circuit diagram][usb] has the resistors that such chargers look for. Not tested.
- **Cable:** the supply's own cable is fixed to it, so it cannot connect the frame to a computer. Any USB data cable you own will do. The shop does not say outright that this one carries data.
- **Plastic:** the enclosure session estimates about 340 g for the chosen look, off by up to a third, and that was before the deeper unit. At this price 340 g is $5.78. A second colour is optional and needs a second spool.
- **Screws are not settled.** The [maker's drawing][draw] shows six screw posts with 2.5 mm holes, but not which thread they have. These screws also need a small hex key, and [decision 6](../docs/decisions/0006-printed-kit.md) allows one screwdriver. The price is only there to show the size of the cost.

## Not checked

- Import and sales tax, and shops outside the US.
- Whether this card and this supply work with the unit. Nobody in the project has held one yet.
- Which of the three versions of the unit the shop sends. The page does not say, see the [pin map](pinmap.md).

[unit]: https://www.aliexpress.us/item/3256808603575314.html
[card]: https://www.pishop.us/product/microsd-card-32-gb-class-10-blank/
[psu]: https://www.pishop.us/product/raspberry-pi-15w-power-supply-us-black/
[cable]: https://www.pishop.us/product/usb-type-c-to-usb-2-0-a-male-cable-3ft/
[petg]: https://us.store.bambulab.com/products/petg-basic
[bship]: https://us.store.bambulab.com/policies/shipping-policy
[screws]: https://us.store.bambulab.com/products/m2-5-button-head-cap-machine-screws-bhcs-1
[usb]: https://github.com/guitionofficial/P4-series/blob/HEAD/JC8012P4A1C_I_W_Y/JC8012P4A1C_I_W_Y/5-Schematic/6_USB.png
[tf]: https://github.com/guitionofficial/P4-series/blob/HEAD/JC8012P4A1C_I_W_Y/JC8012P4A1C_I_W_Y/5-Schematic/4_CONN.png
[hdg]: https://docs.espressif.com/projects/esp-hardware-design-guidelines/en/latest/esp32p4/schematic-checklist-esp32p4.html
[draw]: https://github.com/guitionofficial/P4-series/blob/HEAD/JC8012P4A1C_I_W_Y/JC8012P4A1C_I_W_Y/3-Structure_Diagram/JC8012P4A1.pdf
