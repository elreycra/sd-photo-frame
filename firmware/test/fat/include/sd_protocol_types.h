/* The one field of ESP-IDF's card type that port_esp/pf_fs_fatfs.c uses. */
#pragma once
typedef struct { struct { int sector_size; } csd; } sdmmc_card_t;
