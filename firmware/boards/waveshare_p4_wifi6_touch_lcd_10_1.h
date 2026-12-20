/* Waveshare ESP32-P4-WIFI6-Touch-LCD-10.1, the board and screen in one case.
 *
 * Not used for the frame: its card slot is inside the closed case, see
 * docs/decisions/0004. Kept because it shares nearly every pin.
 *
 * NOT TESTED ON HARDWARE. Read from documents on 2026-12-20.
 *
 * Sources
 *  [S] Schematic "7/8/10.1inch", shared by the 7, 8 and 10.1 inch boards:
 *      https://github.com/waveshareteam/ESP32-P4-WIFI6-Touch-LCD-X
 *      file schematic/ESP32-P4-WIFI6-Touch-LCD-X-Schematic.pdf
 *      at commit f813d1017542a03bab114b5dfa830b0b5aada4ea
 *  [B] Waveshare's board support component, version 2.0.4 (Apache-2.0):
 *      https://components.espressif.com/components/waveshare/esp32_p4_wifi6_touch_lcd_x
 *  [J] Espressif's panel driver esp_lcd_jd9365, version 2.0.2 (Apache-2.0):
 *      https://components.espressif.com/components/espressif/esp_lcd_jd9365
 *  [C] ESP32-C6 datasheet 1.6, pin tables: GPIO18 SDIO_CMD, GPIO19 SDIO_CLK,
 *      GPIO20 to GPIO23 SDIO_DATA0 to SDIO_DATA3:
 *      https://documentation.espressif.com/esp32-c6_datasheet_en.pdf
 *
 * Where a number is in both [S] and [B] they agree.
 */
#pragma once

#define PF_BOARD_NAME "Waveshare ESP32-P4-WIFI6-Touch-LCD-10.1"

/* microSD slot, SDMMC slot 0, 4 data lines [S][B] */
#define PF_SD_SLOT 0
#define PF_SD_BUS_WIDTH 4
#define PF_SD_CLK 43
#define PF_SD_CMD 44
#define PF_SD_D0 39
#define PF_SD_D1 40
#define PF_SD_D2 41
#define PF_SD_D3 42
/* The card's pull-up resistors hang on the chip's own supply LDO_VO4, so that
 * supply has to be on before the card is touched [S][B]. */
#define PF_SD_LDO_CHANNEL 4
#define PF_SD_LDO_POWERS_CARD 0
#define PF_SD_INTERNAL_PULLUPS 0
/* 40 MHz, as in [B]. The card gets a fixed 3.3 V [S]. */
#define PF_SD_MAX_FREQ_KHZ 40000
/* No card detect or write protect line is drawn [S]. Taking the card out can
 * only be noticed by a read that fails. */
#define PF_SD_CARD_DETECT (-1)
/* GPIO45 could switch the card's power, but its resistor R9 is marked NC (not
 * fitted), so the card is always powered and cannot be power cycled [S]. */
#define PF_SD_POWER_SWITCH (-1)

/* Screen: JD9365 panel, 2-lane MIPI DSI [S][B] */
#define PF_LCD_DSI_LANES 2
#define PF_LCD_DSI_LANE_MBPS 1500  /* [B][J] */
#define PF_LCD_DSI_LDO_CHANNEL 3   /* [S][B] */
#define PF_LCD_DSI_LDO_MV 2500     /* [B] */
#define PF_LCD_RESET 27            /* [S][B] */
#define PF_LCD_NATIVE_WIDTH 800
#define PF_LCD_NATIVE_HEIGHT 1280
/* Clockwise degrees from what the viewer sees to what the panel needs, for a
 * frame that hangs landscape (90 or 270) and portrait (0 or 180). Which ones
 * are right depends on which way round the board sits in the frame.
 * NOT KNOWN YET, check on the first board. */
#define PF_LCD_ROTATION_LANDSCAPE 90
#define PF_LCD_ROTATION_PORTRAIT 0
/* Timing [J], 60 Hz. The start-up commands for this exact panel are in [B]. */
#define PF_LCD_DPI_CLOCK_MHZ 80
#define PF_LCD_HSYNC_PULSE 20
#define PF_LCD_HSYNC_BACK_PORCH 20
#define PF_LCD_HSYNC_FRONT_PORCH 40
#define PF_LCD_VSYNC_PULSE 4
#define PF_LCD_VSYNC_BACK_PORCH 12
#define PF_LCD_VSYNC_FRONT_PORCH 30

/* Backlight. More PWM means brighter [B]. */
#define PF_LCD_BACKLIGHT_PWM 26    /* [S][B] */
#define PF_LCD_BACKLIGHT_HZ 5000   /* [B] */

/* Touch (GT911) and other chips on one I2C bus [S][B]. [B] uses the touch
 * without swapping or mirroring, so it reports the panel's own directions. */
#define PF_I2C_SDA 7
#define PF_I2C_SCL 8
#define PF_TOUCH_RESET 23          /* [S], not used by [B] */
#define PF_TOUCH_INT 33            /* [S], not used by [B] */

/* ESP32-C6 Wi-Fi chip over SDIO, on SDMMC slot 1. Which wire goes
 * where is in [S], what each wire means is in [C] */
#define PF_C6_SLOT 1
#define PF_C6_CLK 18
#define PF_C6_CMD 19
#define PF_C6_D0 14
#define PF_C6_D1 15
#define PF_C6_D2 16
#define PF_C6_D3 17
#define PF_C6_RESET 54

/* The only button a program can read is BOOT. Pressed is low [S]. */
#define PF_BUTTON_BOOT 35
