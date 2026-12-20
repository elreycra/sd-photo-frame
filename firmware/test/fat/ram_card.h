/* A FAT32 card in memory, under the FAT code of ESP-IDF. Every sector of 512
 * bytes written is one step, and the power can go at any of them. */
#pragma once

#include "power_cuts.h"

/* What happens to the sector that is being written when the power goes. */
typedef enum { SECTOR_KEEPS_OLD, SECTOR_HALF_NEW } ram_cut;

typedef struct {
    int sectors_per_cluster;  /* up to 8 */
    /* Names that come first in the folder with the photos and in /.frame/tmp.
     * A sector holds 16 entries and a long name takes 2 to 4, so this decides
     * which names lie in two sectors. */
    int photos_shift, tmp_shift;
    int room;  /* clusters left on an almost full card, 0 for an empty card */
    ram_cut cut;
} ram_options;

/* Formats the card. Once per process. */
test_card ram_card_new(const ram_options *options, int cuts);
/* The most clusters that were marked as used without belonging to a file. */
long ram_card_most_lost(void);
