/* The settings of the frame's build that the card driver looks at. */
#pragma once
#include "../../fat/include/sdkconfig.h"
#define CONFIG_IDF_TARGET_ESP32P4 1
#define CONFIG_ESP32P4_REV_MIN_FULL 300
#define CONFIG_SD_ENABLE_SDIO_SUPPORT 1
#define CONFIG_FREERTOS_HZ 1000
#define CONFIG_LOG_MAXIMUM_LEVEL 3
#ifdef BACKUP_BOARD
#define CONFIG_PF_BOARD_WAVESHARE_P4_WIFI6_DSI_TOUCH_A_10_1 1
#else
#define CONFIG_PF_BOARD_GUITION_JC8012P4A1 1
#endif
