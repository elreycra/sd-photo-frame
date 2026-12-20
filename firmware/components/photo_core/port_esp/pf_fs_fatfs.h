/* pf_fs.h on the frame. Talks to FatFs directly instead of through the usual
 * file functions, because only FatFs gives the size and time of every file
 * while reading a folder. */
#pragma once

#include "pf_fs.h"
#include "sd_protocol_types.h"

typedef struct {
    sdmmc_card_t *card;
    char drive[4];  /* "0:" */
} pf_fat_card;

/* The card has to be mounted with esp_vfs_fat_sdmmc_mount(). */
void pf_fs_fatfs_init(pf_fs *fs, pf_fat_card *state, sdmmc_card_t *card);
