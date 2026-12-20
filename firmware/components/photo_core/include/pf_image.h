/* Looks at the start of a file and decides whether the frame can show it.
 * Reads a few kilobytes at most and allocates nothing. Every length in the
 * file is treated as a possible lie. */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "pf_err.h"
#include "pf_fs.h"

/* Why a file is not shown. The names are what the web API reports. */
typedef enum {
    PF_SKIP_NONE = 0,
    PF_SKIP_HEIC,
    PF_SKIP_PNG,
    PF_SKIP_OTHER_TYPE,        /* GIF, WebP, raw, video, documents */
    PF_SKIP_DAMAGED,
    PF_SKIP_UNSUPPORTED_JPEG,  /* CMYK, 12 bit, lossless, arithmetic coding */
    PF_SKIP_TOO_LARGE,         /* would not fit in memory, or absurdly many pixels */
    PF_SKIP_NAME_TOO_LONG,
    PF_SKIP_UNREADABLE,        /* the card gave an error for this file */
    PF_SKIP_COUNT
} pf_skip;

const char *pf_skip_name(pf_skip why);
/* PF_SKIP_COUNT if the name is unknown. */
pf_skip pf_skip_from_name(const char *name);

/* Phones go up to 200 megapixels. More than this is a mistake or an attack. */
#define PF_MAX_PIXELS 210000000u

typedef struct {
    uint16_t width, height;  /* as stored, before turning */
    uint8_t orientation;     /* EXIF value 1 to 8, 1 if absent */
    uint8_t components;      /* 1 grey, 3 colour */
    uint8_t h_samp[4], v_samp[4];
    bool progressive;
    /* The picture comes in several passes, so the whole of it has to be held
     * in memory. Always true for progressive, and possible for baseline too. */
    bool multi_pass;
    uint32_t data_at;        /* where the picture itself begins, behind all headers */
    char taken[20];          /* "2026-12-20T15:30:12" from EXIF, local time, or "" */
} pf_image_info;

/* PF_OK fills *info and *why. *why is PF_SKIP_NONE if the frame can show the
 * file. decode_memory is what the decoder may use, in bytes.
 * PF_ERR_IO means the card failed, which says nothing about the file. */
pf_err pf_image_probe(const pf_source *src, size_t decode_memory,
                      pf_image_info *info, pf_skip *why);

/* Judges by the name alone, for files that need no opening. PF_SKIP_NONE means
 * the name looks like a JPEG and the content has to be checked. */
pf_skip pf_image_skip_by_name(const char *name);

/* Bytes the decoder needs to hold a multi-pass picture, 0 if single pass. */
uint64_t pf_image_coefficient_bytes(const pf_image_info *info);
