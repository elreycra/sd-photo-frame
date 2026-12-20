/* Guition JC8012P4A1, the all-in-one unit: screen, touch, main chip, Wi-Fi chip
 * and card slot in one piece, see docs/decisions/0007. ON HOLD since 2026-12-20:
 * it has a camera and a microphone built in, and the owner wants only a screen.
 *
 * There are three versions. They have the same pins, but two different screens
 * and two different chips. docs/guition-versions.md says how to tell them apart.
 *
 * NOT TESTED ON HARDWARE. Read from documents on 2026-12-20.
 *
 * Sources
 *  [S] The maker's schematic, 7 pages, V1.0 of 2024-11-25, SHA-256
 *      716ad3d9037d4663... It was drawn for the first version:
 *      https://github.com/guitionofficial/P4-series
 *      file JC8012P4A1C_I_W_Y/JC8012P4A1C_I_W_Y/5-Schematic/JC8012P4A1.pdf
 *      at commit c2dfeca968a0dc30fbb50c05a740cc91c1d3c43c
 *  [M] The maker's example code in the same place, folder 1-Demo, with a
 *      package for each version. The repository has no licence, so only facts
 *      were taken from it.
 *  [D] Datasheet of the ESP32-P4, pre-release v0.7:
 *      https://documentation.espressif.com/esp32-p4_datasheet_en.pdf
 *  [H] HomeTiles, whose users run it on the first two versions (MIT):
 *      https://github.com/GalusPeres/HomeTiles
 *      folders src/devices/guition_jc8012p4a1 and guition_jc8012p4a1_v2
 *  [T] Tessera, whose users run it on V3 (AGPL-3.0, facts only):
 *      https://github.com/MaxGramser/homeassistant_espscreen
 *      file docs/JC8012P4A1.md
 *  [W] Windows 95 port, one unit (BSD-3-Clause):
 *      https://github.com/winitboonkliang/windows95-esp32p4
 *  [C] ESP32-C6 datasheet 1.6, pin tables: GPIO18 SDIO_CMD, GPIO19 SDIO_CLK,
 *      GPIO20 to GPIO23 SDIO_DATA0 to SDIO_DATA3:
 *      https://documentation.espressif.com/esp32-c6_datasheet_en.pdf
 *
 * Where a pin is in more than one source, they agree. "ONE SOURCE" marks what
 * only one person or project says.
 */
#pragma once

#if CONFIG_PF_GUITION_SCREEN_FIRST
#define PF_BOARD_NAME "Guition JC8012P4A1, first version"
#elif CONFIG_ESP32P4_SELECTS_REV_LESS_V3
#define PF_BOARD_NAME "Guition JC8012P4A1 V2"
#else
#define PF_BOARD_NAME "Guition JC8012P4A1 V3"
#endif

/* microSD slot, SDMMC slot 0, 4 data lines [S][M][H][W] */
#define PF_SD_SLOT 0
#define PF_SD_BUS_WIDTH 4
#define PF_SD_CLK 43
#define PF_SD_CMD 44
#define PF_SD_D0 39
#define PF_SD_D1 40
#define PF_SD_D2 41
#define PF_SD_D3 42
/* The chip's own supply LDO_VO4 feeds the card itself, its pull-up resistors
 * and the chip's pins for it [S]. So the program can switch the card off and on.
 *
 * Never use the card's 1.8 V modes here: the voltage of the whole card would
 * drop with them. ESP-IDF only does that when asked. */
#define PF_SD_LDO_CHANNEL 4
#define PF_SD_LDO_POWERS_CARD 1
/* That supply gives 50 mA at most [D, table of power pins]. A card may take
 * 100 mA at up to 25 MHz, and 200 mA above that:
 * https://uk.transcend-info.com/products/images/modelpic/585/Product%20Sheet_USDC10M-2.pdf
 * So this unit can ask more of the chip than Espressif allows. [M], [H] and [W]
 * use 40 MHz. We start at 20 MHz, the lower of the two. Go to 40 MHz only after
 * the test in docs/first-board.md. */
#define PF_SD_MAX_FREQ_KHZ 20000
/* [S] draws 5.1 kOhm pull-up resistors on all six card lines. [M] and [H] do
 * without the chip's own and have working cards. [W] says there are none, and
 * that the card only answered with the chip's own switched on: ONE SOURCE.
 * Using both does no harm, so they are on. */
#define PF_SD_INTERNAL_PULLUPS 1
/* The contact for card detect is not connected [S]. Taking the card out can
 * only be noticed by a read that fails. */
#define PF_SD_CARD_DETECT (-1)
/* No switch of its own. Use the supply above. */
#define PF_SD_POWER_SWITCH (-1)

/* Screen: JD9365 panel, 2-lane MIPI DSI [S][M][H] */
#define PF_LCD_DSI_LANES 2
#define PF_LCD_DSI_LDO_CHANNEL 3   /* [S][M][H][W] */
#define PF_LCD_DSI_LDO_MV 2500     /* [M][H][W] */
#define PF_LCD_RESET 27            /* low is reset [S][M][H][W] */
/* High is on. A resistor keeps it off until the program starts. It goes to the
 * EN pin of the backlight chip, an MP3202 [S]. Brightness by switching it fast,
 * 20 kHz, works according to [H]: ONE SOURCE. */
#define PF_LCD_BACKLIGHT_PWM 23    /* [S][M][H][T][W] */
#define PF_LCD_NATIVE_WIDTH 800    /* [M][H][T] */
#define PF_LCD_NATIVE_HEIGHT 1280
/* Clockwise degrees from what the viewer sees to what the panel needs.
 *
 * Landscape is 90 or 270. NOT KNOWN YET, check on the first unit (section 6 of
 * docs/interfaces.md).
 *
 * Portrait follows from it. In the printed frame the USB-C side is on the right
 * in landscape and down in portrait, says the enclosure session. So the frame is
 * turned a quarter to the right, the other way than the backup parts. */
#define PF_LCD_ROTATION_LANDSCAPE 90
#define PF_LCD_ROTATION_PORTRAIT ((PF_LCD_ROTATION_LANDSCAPE + 270) % 360)
/* Timing, and the start-up commands that go with it. A wrong set gives a pale
 * picture with a coloured line across it [T].
 *
 * The commands come with M1. Both sets are in the Python part of ESPHome, which
 * is MIT, under JC8012P4A1 and JC8012P4A1-V2, without the last commands that
 * switch the panel on. Apart from those they are the same as in [M]:
 * https://github.com/esphome/esphome/blob/dev/esphome/components/mipi_dsi/models/guition.py
 *
 * In ESP-IDF, leave phy_clk_src at 0. The name MIPI_DSI_PHY_CLK_SRC_DEFAULT is
 * the clock of the older chips, and V3 stops on it [T]. */
#define PF_LCD_HSYNC_PULSE 20      /* [M][H] */
#define PF_LCD_HSYNC_BACK_PORCH 20
#define PF_LCD_HSYNC_FRONT_PORCH 40
#define PF_LCD_VSYNC_PULSE 4
#if CONFIG_PF_GUITION_SCREEN_FIRST
#define PF_LCD_DSI_LANE_MBPS 1500  /* [M][H] */
#define PF_LCD_DPI_CLOCK_MHZ 60    /* [M][H], 52 pictures a second */
#define PF_LCD_VSYNC_BACK_PORCH 8
#define PF_LCD_VSYNC_FRONT_PORCH 20
#else
/* Not settled: [M] has 840 in its V2 package, 1000 and 1500 in the one for V3,
 * and [H] uses 1500. At 70 MHz, 560 is enough for 16-bit colour. */
#define PF_LCD_DSI_LANE_MBPS 1000
/* [M] has 70, which makes 60 pictures a second. [H] uses 80. */
#define PF_LCD_DPI_CLOCK_MHZ 70
#define PF_LCD_VSYNC_BACK_PORCH 10
#define PF_LCD_VSYNC_FRONT_PORCH 30
#endif

/* Touch: GSL3680 on I2C, with 5.1 kOhm pull-up resistors [S]. The chip is empty
 * at every start and needs a block of data from its maker first, see
 * docs/guition-touch.md. [M] turns its vertical direction round.
 *
 * Also on this bus [S]: an RX8025T clock chip with a holder for a CR1220
 * battery, the sound chip, and the camera. */
#define PF_I2C_SDA 7               /* [S][M][H][T] */
#define PF_I2C_SCL 8
#define PF_TOUCH_RESET 22          /* low is reset [S][M][H][T] */
#define PF_TOUCH_INT 21            /* [S][M][H][T] */

/* ESP32-C6 Wi-Fi chip over SDIO, on SDMMC slot 1, with 51 kOhm pull-up
 * resistors. Which wire goes where is in [S] and [T], what each means in [C].
 *
 * On the first version [H] only got long transfers stable with 1 data line and
 * pieces of 512 bytes: ONE SOURCE, see docs/wifi-and-card.md. */
#define PF_C6_SLOT 1
#define PF_C6_CLK 18
#define PF_C6_CMD 19
#define PF_C6_D0 14
#define PF_C6_D1 15
#define PF_C6_D2 16
#define PF_C6_D3 17
#define PF_C6_RESET 54

/* Pressed is low [S]. It is on the circuit board, under the unit's back cover. */
#define PF_BUTTON_BOOT 35
