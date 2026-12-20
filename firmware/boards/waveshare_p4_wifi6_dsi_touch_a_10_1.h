/* Waveshare ESP32-P4-WIFI6 (the plain board) with the Waveshare
 * 10.1-DSI-TOUCH-A screen. The default while the choice of parts is open, see
 * docs/decisions/0004.
 *
 * The board has a microphone soldered on (MIC1, through the ES8311 sound chip)
 * and a socket for a camera, without a camera [S]. The firmware uses neither.
 *
 * NOT TESTED ON HARDWARE. Read from documents on 2026-12-20.
 *
 * Sources
 *  [S] Waveshare's schematic of the board, 3 pages, SHA-256 d0627576942baab7...:
 *      https://files.waveshare.com/wiki/ESP32-P4-WIFI6/ESP32-P4-WIFI6.pdf
 *  [B] Waveshare's board support component, version 2.1.0. This screen is its
 *      default, BSP_LCD_TYPE_800_1280_10_1_INCH_A:
 *      https://components.espressif.com/components/waveshare/esp32_p4_platform
 *  [J] The panel driver [B] uses, waveshare/esp_lcd_jd9365 version 2.0.0:
 *      https://components.espressif.com/components/waveshare/esp_lcd_jd9365
 *  [W] Waveshare's page about the screen:
 *      https://www.waveshare.com/wiki/10.1-DSI-TOUCH-A
 *  [C] ESP32-C6 datasheet 1.6, pin tables: GPIO18 SDIO_CMD, GPIO19 SDIO_CLK,
 *      GPIO20 to GPIO23 SDIO_DATA0 to SDIO_DATA3:
 *      https://documentation.espressif.com/esp32-c6_datasheet_en.pdf
 *
 * Where a number is in both [S] and [B] they agree. They also agree with
 * hardware/pinmap.md, which was written separately.
 */
#pragma once

#define PF_BOARD_NAME "Waveshare ESP32-P4-WIFI6 with 10.1-DSI-TOUCH-A"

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
/* The slot has a card detect contact, but it only goes to a resistor, not to
 * the chip [S]. Taking the card out can only be noticed by a read that fails. */
#define PF_SD_CARD_DETECT (-1)
/* GPIO45 is the gate of the transistor that powers the card. Low is on, and a
 * resistor holds it low at start [S]. Not used yet. */
#define PF_SD_POWER_SWITCH 45

/* Screen: JD9365 panel, 2-lane MIPI DSI [S][B] */
#define PF_LCD_DSI_LANES 2
#define PF_LCD_DSI_LANE_MBPS 1500  /* [B] */
#define PF_LCD_DSI_LDO_CHANNEL 3   /* [S][B] */
#define PF_LCD_DSI_LDO_MV 2500     /* [B] */
/* The cable has no wire for a reset or a backlight pin [S]. Both go through a
 * small chip on the screen, see PF_LCD_CONTROL_ADDRESS. */
#define PF_LCD_RESET (-1)
#define PF_LCD_BACKLIGHT_PWM (-1)
/* The panel is 800 wide and 1280 tall [W]. */
#define PF_LCD_NATIVE_WIDTH 800
#define PF_LCD_NATIVE_HEIGHT 1280
/* Clockwise degrees from what the viewer sees to what the panel needs.
 *
 * Landscape is 90 or 270. NOT KNOWN YET, check on the first board. The holder
 * has the screen turned by 180 degrees compared with Waveshare's drawing
 * (docs/interfaces.md section 6), so a test on a desk must lie the same way
 * round as in the holder.
 *
 * Portrait follows from it: the frame is then turned a quarter to the left,
 * which puts the USB-C side down (enclosure/NOTES.md).
 *
 * The owner's setting decides which of the two is used, and it can change at
 * any time. pf_view.h turns the picture and the touch with it. */
#define PF_LCD_ROTATION_LANDSCAPE 90
#define PF_LCD_ROTATION_PORTRAIT ((PF_LCD_ROTATION_LANDSCAPE + 90) % 360)
/* Timing [J], 60 Hz. The start-up commands for this panel are in [J] too. */
#define PF_LCD_DPI_CLOCK_MHZ 80
#define PF_LCD_HSYNC_PULSE 20
#define PF_LCD_HSYNC_BACK_PORCH 20
#define PF_LCD_HSYNC_FRONT_PORCH 40
#define PF_LCD_VSYNC_PULSE 4
#define PF_LCD_VSYNC_BACK_PORCH 10
#define PF_LCD_VSYNC_FRONT_PORCH 30

/* The chip on the screen that switches it on and sets the brightness, I2C at
 * 100 kHz [B][J]. To switch on, [J] writes 0x11 and then 0x17 to register 0x95,
 * 0 to the brightness register, waits 100 ms, writes 255 to it and waits 1 s.
 *
 * The brightness is 0 to 255. Waveshare contradicts itself about the register:
 * its code says 0x96 [B][J], its page about the screen says 0x86 [W]. The code
 * is made for this pair of board and screen, the page talks about another
 * board, so the code is followed here. Try this early. */
#define PF_LCD_CONTROL_ADDRESS 0x45
#define PF_LCD_CONTROL_POWER 0x95
#define PF_LCD_CONTROL_BRIGHTNESS 0x96

/* Touch (GT911, at 0x5D or 0x14 [B]) and the screen's chip on one I2C bus
 * [S][B]. Reset and interrupt of the touch chip are not connected [S]. [B] uses
 * the touch without swapping or mirroring, so it reports the panel's own
 * directions. */
#define PF_I2C_SDA 7
#define PF_I2C_SCL 8
#define PF_TOUCH_RESET (-1)
#define PF_TOUCH_INT (-1)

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

/* The only button a program can read is BOOT. Pressed is low [S]. It faces the
 * mat and cannot be reached once the frame is put together. */
#define PF_BUTTON_BOOT 35
