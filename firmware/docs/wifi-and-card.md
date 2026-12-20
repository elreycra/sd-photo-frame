# Wi-Fi and the card on one controller

The card (slot 0) and the Wi-Fi chip (slot 1) share the one SD controller of the ESP32-P4. Trouble with the card can therefore stop Wi-Fi.

## What goes wrong in ESP-IDF

Read in the code and repeated with that code on a computer. For 2, the handler of v6.1.1 was put into v6.0.3:

1. **An empty card slot crashes the frame.** After a failed mount, ESP-IDF removes the card's slot. The controller itself stays, as long as Wi-Fi uses it. But the interrupt handler looks up the slot that was used last, which is now gone. The next interrupt from the Wi-Fi chip then reads from address zero (`sd_host_isr` in `sd_host_sdmmc.c`). [Others saw this too](https://github.com/martijnbuts/sd-card).
2. **Newer versions do not crash, but can leave Wi-Fi asleep.** v6.1 throws that interrupt away. Espressif's Wi-Fi code waits for it [without a time limit](https://github.com/espressif/esp-hosted-mcu/blob/main/host/mcu/eh_host_mcu_transport/src/eh_host_bus_sdio.c).

Read only, not repeated:

3. **Without Wi-Fi, a failed mount switches the whole controller off.** If Wi-Fi is just starting, it is left with nothing. This is the [restart loop on the Tab5](https://github.com/hey-its-brian/tab5-cyberdeck/pull/2).
4. **A broken off transfer can block both slots.** Espressif [fixed this on 2026-11-18](https://github.com/espressif/esp-idf/commit/b7a7acbb1f): after it, every command on any slot failed. Pulling out the card while it is read could cause it. v6.0.3 does not have the fix, and card code cannot repair it from outside.

| ESP-IDF, checked 2026-12-20 | Fault 1 | Fault 4 |
|---|---|---|
| v6.0.3, which we use | there | there |
| v6.1.1, newest 6.1 release | fixed, but see 2 | there |
| v5.5.7, newest 5.5 release | never had it, its handler does not look up a slot | fixed |
| Branch `release/v6.0`, not released | there | fixed |
| Branch `release/v6.1`, not released | fixed, but see 2 | fixed |

## What our code does

`main/card.c` uses the Wi-Fi chip's slot once, just before it lets go of the card's slot. It only reads a version number. The handler then always finds a slot that exists. This solves 1 and 2, on old and new versions.

`make -C firmware/test sdmmc` runs `card.c` on ESP-IDF's own driver, mount code and FAT code, with a pretend controller. The Wi-Fi chip speaks up at every possible moment, with no card, with a card that does not mount, and while photos are read. The card is also pulled out at every moment while Wi-Fi sends and receives. Nothing was lost. Without the extra step the same test crashes.

**Tested on a computer only.** The pretend controller never gets stuck, so fault 4 has to be tried on a board.

Wi-Fi starts before `app_main()`, and so before the first card. This solves 3. If the Wi-Fi chip does not answer, the frame goes on without it.

## The card's power

A card that got stuck only listens again after its power was off. GPIO45 switches the power of the card, low is on ([schematic](https://files.waveshare.com/wiki/ESP32-P4-WIFI6/ESP32-P4-WIFI6.pdf)). `main/card.c` takes it away for 0.2 seconds before every mount, and holds the card's lines low meanwhile, because a card can live on what comes through them. Not measured yet.

**Never use the card's 1.8 V modes.** ESP-IDF stays at 3.3 V unless it is asked.

## Rules

- **No card is not the end.** The frame starts, joins Wi-Fi, says that the card is missing, and tries again every few seconds.
- Mount, erase and unmount only with `card.c`. Never call `sdmmc_host_deinit()`, because it removes both slots.
- Do not stop Espressif's Wi-Fi component while the card is in use. The same fault exists the other way round.
- Read the card in small pieces, 16 KB as now. Wi-Fi has to wait while a piece is read.
- The board comes with Espressif's program on the Wi-Fi chip. Our side is esp_hosted 3.1, which by its own documentation also talks to the older 1.x and 2.x programs. A builder cannot easily change that program, so this has to be tried early.
- If the frame restarts when the card is pulled out, look at fault 4 first.

## Which ESP-IDF

Built with v6.0.3. Decide again when fault 4 has been tried on a board:

- **The first 6.0 or 6.1 release with fault 4 fixed.** The fix is in both branches, but there is no date. 6.1 also has a largely different FAT code (`ff.c`), so there the power cut tests matter most.
- **v5.5.7** is out now and has neither fault. Only read, not tried: our code was never built with it, and it is the older line. Its FAT code misses one check for read errors that v6.0.3 has.

A change means installing that version, and running all tests and the first board list again.

If nothing else works, there is the card over SPI, which does not use this controller. One user gets [about 2 MB/s](https://github.com/martijnbuts/sd-card), so a 33 MB photo would take more than 16 seconds just to read.
