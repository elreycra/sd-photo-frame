#pragma once

#include "esp_err.h"
#include "sd_protocol_types.h"

#define PF_CARD_MOUNT "/card"

/* Never erases a card, whatever is wrong with it.
 * ESP_FAIL: the card answers, but has no FAT32 on it (exFAT or blank).
 * Anything else: no card, or it does not answer.
 *
 * Can be called again and again until there is a card. Each call takes the
 * card's power away first, which costs 0.2 seconds.
 *
 * Start Wi-Fi first: both use the same controller, and without Wi-Fi a failed
 * mount switches it off. */
esp_err_t pf_card_mount(sdmmc_card_t **card);

/* Erases everything on the card and makes it FAT32. Only after the owner said
 * yes on the screen. The card must not be mounted, and is not afterwards. */
esp_err_t pf_card_erase(void);

/* Also for a card that was already pulled out. Close all files first. */
void pf_card_unmount(sdmmc_card_t *card);
