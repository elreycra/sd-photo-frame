# Large photos

How the frame shows a photo of any size with 32 MB of memory, and what was measured on 2026-12-20.

**Tested on a computer only.** Memory numbers should carry over to the frame, because the same C code runs there. Times do not.

## Result

A 48 megapixel JPEG becomes a screen-sized picture with about **0.1 MB** of working memory. Decoding it whole would take 97 MB. Size is no longer the problem for normal JPEGs. Progressive JPEGs still are.

| Photo | Size | File | Decoded at | Working memory | Largest single block | Time on the Mac |
|---|---|---|---|---|---|---|
| Small, made larger | 640x480, 4:2:0 | 0.0 MB | 8/8 | 108 KB | 17 KB | 8 ms |
| From our app, fills the screen | 2560x1600, 4:2:0 | 0.6 MB | 4/8 | 109 KB | 17 KB | 17 ms |
| From our app, 5 MP | 2560x1920, 4:2:0 | 0.7 MB | 4/8 | 105 KB | 17 KB | 24 ms |
| Phone, 12 MP | 4032x3024, 4:2:0 | 3.1 MB | 3/8 | 103 KB | 17 KB | 47 ms |
| Phone held upright, 12 MP | 4032x3024, 4:2:0 | 3.1 MB | 2/8 | 73 KB | 17 KB | 42 ms |
| Camera, 24 MP | 6000x4000, 4:2:2 | 10.4 MB | 2/8 | 89 KB | 17 KB | 123 ms |
| Phone, 48 MP | 8064x6048, 4:2:0 | 12.0 MB | 2/8 | 95 KB | 17 KB | 158 ms |
| Camera, 48 MP | 8064x6048, 4:4:4 | 32.7 MB | 2/8 | 83 KB | 17 KB | 373 ms |
| Progressive, 5 MP | 2560x1920, 4:2:0 | 0.7 MB | 4/8 | **14.2 MB** | 9.4 MB | 44 ms |
| Progressive, 12 MP | 4032x3024, 4:2:0 | 1.7 MB | refused | would need 35 MB | | |

- Working memory leaves out the finished picture, which is 2 MB at most.
- The camera file of 32.7 MB is above the 30 MB that "keep full size" allows over home Wi-Fi, so those photos are covered.
- Every normal photo was decoded with a hard limit of 1 MB, where `malloc()` fails like it would on the frame.
- The photos are made up: shapes, fine detail and noise. No real camera file has been tried.
- Times come from one run of an Intel program on an Apple chip, with libjpeg-turbo's fast paths for desktop processors switched off. Use them only to compare rows.

Run it again with `make -C firmware/test large`.

## How it works

1. **Look first.** `pf_image_probe()` reads the header and works out what the decoder will need. Files that do not fit are skipped with the reason `too_large`, before any work is done.
2. **Shrink while decoding.** libjpeg-turbo can decode at 1/8 to 8/8 of the size. We take the smallest step that is not below the screen size.
3. **Exact size.** Pixels are averaged one row at a time to the final size. A photo smaller than the screen is made larger by blending neighbouring pixels.
4. **Turn while writing.** The EXIF direction and the sideways panel are handled as each pixel is written, so no second picture is needed. Everything around the photo is black.

`pf_place()` decides the size and position. It is the same rule as in the app's preview: the whole photo, as large as the screen allows, centred. The tests use the app's own 16 examples, from `app/shared/vectors.json` on branch `app/phone-apps`.

Checked against a slow, exact version: at least 32 dB for every JPEG variant tried, where the 16 bit colour of the screen already costs a large part of the difference.

## Why libjpeg-turbo

| | libjpeg-turbo 3.2.0 | esp_jpeg (TJpgDec) | esp_new_jpeg | The chip's own decoder |
|---|---|---|---|---|
| Shrinks while decoding | 1/8 steps | 1/2, 1/4, 1/8 | Yes, sizes in multiples of 8 | No, always the full picture |
| Progressive | Yes | Not mentioned | No | No, baseline only |
| Same code runs on a computer | Yes | Yes | Only for Espressif chips | No |
| Packaged by Espressif | [Yes, all chips](https://components.espressif.com/components/espressif/libjpeg-turbo) | [Yes](https://components.espressif.com/components/espressif/esp_jpeg) | [Yes](https://components.espressif.com/components/espressif/esp_new_jpeg) | [Built in](https://docs.espressif.com/projects/esp-idf/en/latest/esp32p4/api-reference/peripherals/jpeg.html) |

Pages read on 2026-12-20. Licence: IJG and BSD 3-clause, which allow commercial use. They ask for a credit in the documentation, so add one before going public.

The price is speed: on the frame it runs plain C, without help from the chip.

**Plan B if it is too slow:** use the chip's decoder for photos from our app. It needs the full picture in one block, 9.8 MB for 2560x1920, so it can never do 12 MP and up.

## Memory plan for the frame

| What | Size | Source |
|---|---|---|
| Three pictures, 800x1280 at 16 bit: on the screen, the next photo, our own screens | 5.9 MB | calculated |
| Library of 20,000 photos | 2.3 MB, and 5.7 MB during a scan | measured on a Mac. Pointers are half the size on the frame, so a little less there |
| Decoder, normal photo | 0.1 MB | measured |
| Decoder, progressive photo | up to 14 MB, our limit | setting `PF_DECODE_MEMORY_MB` |
| One mailbox item while decrypting | up to 5 MB, and twice that after a reset of the invite | interfaces.md |
| Wi-Fi, web server, the rest | not known yet | measure on the board |

Only one photo is decoded at a time, for the screen or for a small picture in the app. The mailbox waits while the card is being scanned. So the worst usual case is 27.2 MB of 32. If memory still runs out, the mailbox tries again later and the slideshow goes on with another photo.

A progressive photo also needs one block of over 9 MB, which may not exist after days of running. If that happens, build libjpeg-turbo with `MAX_ALLOC_CHUNK=2000000L`, which makes it ask for smaller pieces. Not tried.

## The cache

`/.frame/cache/` may not be needed. The next photo is prepared while the current one is on screen, so a few seconds of decoding are invisible. Measure on the board first. The one clear use is keeping the last picture for a fast start (Q1 in the spec). Such a copy has to say which way it was made for, see [turning the frame](slideshow.md#rules).
