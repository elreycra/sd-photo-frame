# Research notes

Collected 2026-12-20. Prices and limits change, so check again before relying on them.

## Other frames

| Frame | Subscription | Where photos live | SD card |
|---|---|---|---|
| Frameo (many brands) | None needed. Frameo+ is $16.99 a year | On the frame, about 16 GB | Import only, up to 32 GB, according to a competitor |
| Aura | None | Aura's cloud | Not mentioned |
| Skylight | Optional, $39 a year | 8 or 16 GB on the frame. Oldest photos are replaced when full | Not mentioned |
| Nixplay | Free tier, then $19.99 or $29.99 a year | Nixplay's cloud | Not checked |
| Lexar Pexar 10.1 and 11 inch | None found | On the frame, 32 GB | Plays straight from the card. Lexar's pages say up to 256 GB (10.1 inch) and 1 TB (11 inch), formatted as FAT32 |

Caution: most of these pages are written by companies that sell frames or earn from links. The Frameo card limits come from Pix-Star, a competitor, and one shop listing says the slot does expand storage on some models.

Frameo's own help pages do describe saving a *backup* or an export to a card, with 32 GB or less on almost all frames.

### What this means for us

**Pexar is the closest rival.** It already has no subscription that we found, a large card slot, and playback from the card. So neither "no subscription" nor "bigger cards" is new by itself.

What we have not found in any product:

1. Photos sent by phone saved **straight to the card** as normal files. For Pexar this is unconfirmed, and it is the first thing to check, by asking Lexar or trying one.
2. A fully open design that you can build, repair and change.
3. Remote sending that does not depend on any company staying in business.

If Pexar turns out to do the first, points 2 and 3 are the product.

Security is a second real argument. In 2025 researchers found that several popular Android frames using the Uhale platform downloaded malware when they started up.

## Closest open source project

[EspFrame](https://espframe.com/) also runs on an ESP32-P4 with a 10.1 inch screen. It needs an Immich photo server and does not mention SD cards as a photo source. Its licence is PolyForm Noncommercial, so **do not copy its code into this project**.

## Prototype board

See [decision 4](decisions/0004-screen-and-frame.md) for the choice and why it changed. Another all-in-one, the Guition JC8012P4A1 (242.80 x 158.70 mm, seen between about $52 and $62), has a card slot, but we found nothing that says whether it can be reached from outside.

## Sources

- [Pix-Star on Frameo](https://www.pix-star.com/blog/?p=3802)
- [Frameo vs Aura vs Skylight](https://digitalphotoframeapp.com/frameo-vs-aura-vs-skylight/)
- [Subscription costs compared](https://time-box.store/blogs/news/digital-picture-frame-subscription-costs-frameo-aura-skylight-nixplay)
- [Pexar 11 inch](https://americas.lexar.com/product/pexar-11-digital-picture-frame/), [Pexar 10.1 inch](https://americas.lexar.com/product/pexar-10-1-digital-picture-frame/), [Pexar 11 inch manual, copy](https://manuals.plus/asin/B0DB1BM71Q)
- [Frameo: backup to a card](https://support.frameo.com/hc/en-us/articles/360021672160--How-to-Make-a-Backup-of-a-Frame), [Frameo: export](https://support.frameo.com/hc/en-us/articles/360021231619--How-to-Export-Photos)
- [Uhale malware report](https://www.bleepingcomputer.com/news/security/popular-android-based-photo-frames-download-malware-on-boot/)
- [Waveshare board](https://www.waveshare.com/esp32-p4-wifi6-touch-lcd-7-8-10.1.htm), [its files](https://github.com/waveshareteam/ESP32-P4-WIFI6-Touch-LCD-X), [size and price report](https://www.cnx-software.com/2026/01/17/tablet-like-esp32-p4-based-7-8-and-10-1-inch-hmi-displays-integrate-wi-fi-6-connectivity-5mp-camera/)
- [ESP32-P4 JPEG decoder](https://docs.espressif.com/projects/esp-idf/en/latest/esp32p4/api-reference/peripherals/jpeg.html), [SD card host](https://docs.espressif.com/projects/esp-idf/en/latest/esp32p4/api-reference/peripherals/sdmmc_host.html), [FAT and exFAT](https://docs.espressif.com/projects/esp-idf/en/latest/esp32p4/api-reference/storage/fatfs.html)
- [Cloudflare Workers limits](https://developers.cloudflare.com/workers/platform/limits/), [Durable Objects pricing](https://developers.cloudflare.com/durable-objects/platform/pricing/), [deploy button](https://developers.cloudflare.com/workers/platform/deploy-buttons/)
- [Guition manual, copy](https://manuals.plus/m/b30101f19070b0518d86669052b85e2d0358768656950a7018f5d01716429e70)
- [Apple Developer Program](https://developer.apple.com/programs/)
