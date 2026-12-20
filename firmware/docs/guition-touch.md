# Touch on the Guition unit

The touch chip is a GSL3680 from Silead. It is empty at every start. The program has to send it 16.5 KB of data first, or it never reports a finger. The data is made for this exact glass.

**On hold since 2026-12-20**, like the unit itself. **Not tested by us**, read on 2026-12-20.

## May we ship that data?

**Yes, the copy that Espressif publishes, with its notice.** One doubt stays, see below.

| What | Licence | Use it? |
|---|---|---|
| The data in [Espressif's ESP32_Display_Panel](https://github.com/esp-arduino-libs/ESP32_Display_Panel/blob/92b790ed6d24b0678e2f45b1fc85f0abd2d41b33/src/drivers/touch/port/esp_lcd_touch_gsl3680_fw.h) | Apache-2.0, with Espressif's name on it | **Yes** |
| The same data in the [maker's repository](https://github.com/guitionofficial/P4-series) | None given | No |
| `gsl_point_id.c`, Silead's code that follows several fingers | GPL 2 or later | **No.** The whole program would have to be GPL |
| The drivers of EspControl and Tessera | They contain that same file | No |
| ESPHome's `gsl3670` driver | GPL 3 for the C++ part | No |

We compared the first two: all 4,356 entries are the same. The maker has the same file in the packages for all three versions, so one copy does for all.

Apache-2.0 allows commercial use. It asks us to ship the licence text and keep the notice.

**The doubt.** The data was made by Silead or with its tools, and we found no word from Silead itself. A [collection of such files](https://github.com/onitake/gsl-firmware) warns that they may be covered by a proprietary licence. Espressif putting its name and licence on this one is a good sign, not proof.

So touch must never be the only way to do something. If we ever have to take the data out, the frame still works with the app. That matters for SU1, the proposed Wi-Fi setup on the touch screen: it needs a second way.

## For whoever writes the driver (M1)

- Write our own small driver. We need one finger, which needs no code from Silead. The steps to start the chip are in [Espressif's driver](https://github.com/esp-arduino-libs/ESP32_Display_Panel/blob/92b790ed6d24b0678e2f45b1fc85f0abd2d41b33/src/drivers/touch/port/esp_lcd_touch_gsl3680.c), Apache-2.0 as well.
- After loading, read register `0xB0`. It must say `5a 5a 5a 5a`. If it does not, load once more, then go on without touch. A frame with broken touch still has to show photos.
- A stuck touch chip can need the plug pulled ([Tessera](https://github.com/MaxGramser/homeassistant_espscreen/blob/main/docs/JC8012P4A1.md)). A restart or a reset is not always enough.
- On V3, one driver loaded the data without an error and then saw no finger. Longer resets helped there. Another owner has [touch working on V3](https://github.com/MaxGramser/homeassistant_espscreen/issues/500) with a newer version of that same driver. Not settled.
- The maker turns the vertical direction round. One owner's touch only counted to 1024 instead of 1280, so part of the glass seemed dead. Check all four corners.
