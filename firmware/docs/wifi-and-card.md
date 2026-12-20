# Wi-Fi and the card on one controller

The card (slot 0) and the Wi-Fi chip (slot 1) share the one SD controller of the ESP32-P4. Trouble with the card can therefore stop Wi-Fi. Wi-Fi is not built yet (M2), but the card code is ready for it.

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

**Tested on a computer only**, with the settings of the Guition unit and of the backup board. The pretend controller never gets stuck, so fault 4 has to be tried on the unit.

## The card on the Guition unit

From the maker's [schematic](https://github.com/guitionofficial/P4-series/blob/master/JC8012P4A1C_I_W_Y/JC8012P4A1C_I_W_Y/5-Schematic/JC8012P4A1.pdf), drawn for the first version. Not measured.

**The card gets its power from the chip**, through the chip's small supply number 4. That has a good and a bad side.

- **Good: the program can switch the card off and on.** `main/card.c` does so before every mount, with 0.2 seconds off. One owner's card [only came back after the plug was pulled](https://github.com/winitboonkliang/windows95-esp32p4), and now a new try does the same.
- **Bad: that supply is small.** Espressif gives [50 mA at most](https://documentation.espressif.com/esp32-p4_datasheet_en.pdf) (table of power pins). A card may ask for [100 mA up to 25 MHz and 200 mA above that](https://uk.transcend-info.com/products/images/modelpic/585/Product%20Sheet_USDC10M-2.pdf). Many cards work, as owners show. But a hungry one could fail, or fail only now and then while writing. It might explain the [card that never worked](https://github.com/GalusPeres/HomeTiles/issues/55), which is a guess.

So our program starts at 20 MHz, where a card may ask for half as much. That makes the problem smaller, it does not solve it. Only tests with several cards can tell. The backup board feeds its card from its own 3.3 V, so it does not have this problem.

**Pull-up resistors.** The schematic has them, 5.1 kOhm on every line. The maker's program and HomeTiles rely on them. Only the Windows 95 port says there are none. Our program switches on the chip's own as well, which does no harm.

**Never use the card's 1.8 V modes here.** The whole card would go down to 1.8 V with them. ESP-IDF stays at 3.3 V unless it is asked.

## Rules for M2

- **Start Wi-Fi before the first `pf_card_mount()`.** The Wi-Fi chip has to have answered once, a connection is not needed. This solves 3.
- **No card is not the end.** The start-up program stops there now. From M2 on, the frame starts, joins Wi-Fi, says that the card is missing, and tries again every few seconds.
- Mount and unmount only with `card.c`. Never call `sdmmc_host_deinit()`, because it removes both slots.
- Do not stop Espressif's Wi-Fi component while the card is in use. The same fault exists the other way round.
- Read the card in small pieces, 16 KB as now. Wi-Fi has to wait while a piece is read.
- **Restart the whole chip, not only the program.** After a software restart the link to the Wi-Fi chip can stay stuck. [Tessera](https://github.com/MaxGramser/homeassistant_espscreen/blob/main/docs/JC8012P4A1.md) saw that on a V3 about once in five restarts, and solved it that way.
- **On the first version, expect trouble with 4 data lines.** [HomeTiles](https://github.com/GalusPeres/HomeTiles/issues/30) only got long transfers stable there with 1 line and pieces of 512 bytes. Their V2 does not need it. One project, one owner.
- The unit comes with Espressif's program on the Wi-Fi chip. The maker's newest is [2.3.2](https://github.com/guitionofficial/P4-series/tree/master/JC8012P4A1C_I_W_Y/JC8012P4A1C_I_W_Y/8-Burn%20operation/Burn%20files). Check that our side works with it, because a builder cannot easily change it.
- Espressif's Wi-Fi code restarts the frame if its link keeps failing. If the frame restarts when the card is pulled out, look at fault 4 first.

## Which ESP-IDF for M2

v6.0.3 is fine to build M2 with. Decide before M2 is finished, when fault 4 has been tried on the board:

- **The first 6.0 or 6.1 release with fault 4 fixed.** The fix is in both branches, but there is no date. 6.1 also has a largely different FAT code (`ff.c`), so there the power cut tests matter most.
- **v5.5.7** is out now and has neither fault. Only read, not tried: our code was never built with it, and it is the older line. Its FAT code misses one check for read errors that v6.0.3 has.

A change means installing that version, and running all tests and the first board list again.

If nothing else works, there is the card over SPI, which does not use this controller. One user gets [about 2 MB/s](https://github.com/martijnbuts/sd-card), so a 33 MB photo would take more than 16 seconds just to read.
