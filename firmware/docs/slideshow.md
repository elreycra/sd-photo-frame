# Slideshow, and turning the frame

The owner chooses `landscape` or `portrait` in the app (`hangs` in [home-api.md](../../docs/home-api.md)). The picture turns right away. The code is in `pf_slideshow.c` and `pf_view.c`.

## What happens

1. The new setting is saved on the chip. If that fails, nothing turns and the app gets an error.
2. If a picture is being made for the old way, that stops at once.
3. The photo on the screen is made again for the new way and shown. Until then the old picture stays.
4. The next photo is made again too. No photo is skipped, and the turned photo gets its full time on screen.

How long step 3 takes is how long one photo takes to decode. **Not known until it runs on a board.**

## Rules

- **Every picture belongs to one way of hanging.** There are no copies on the card yet, only two pictures in memory, and each remembers which way it was made for. If `/.frame/cache/` is ever used for finished pictures, the file has to say it too, and a copy for the other way is made again. Never stretch or crop one to fit.
- **Touch follows the picture on the screen, not the setting.** For a moment after a change they differ. Use `pf_slideshow_touch()`.
- **Everything else drawn on the screen turns too**, such as the code for joining. Use `pf_view_of()`.
- The two turns of each board are in its board file. They are the only thing to change if the picture is upside down.
- `status` answers with the setting, also while the new picture is still being made. `display.width` and `height` stay 1280 and 800.

## Where the setting is kept

In the chip's own storage (NVS), so it stays when the card is changed. A new frame, or one with unreadable storage, starts in landscape. The storage is never erased to repair it, because the Wi-Fi password and mailbox key will be in it too.

Tested with the storage code of ESP-IDF on a computer: 28,066 power cuts while saving. The old or the new setting was always there, and the text next to it was never damaged.
