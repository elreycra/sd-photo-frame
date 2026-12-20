/* Opens an encrypted item from the mailbox. The format is section 5 of
 * docs/interfaces.md, and docs/test-vectors/ holds the shared examples.
 *
 * The whole item is decrypted in memory, in place. Nothing that has not been
 * checked by the tag ever reaches the card, and an item is at most 5 MB. */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "pf_crypto.h"
#include "pf_err.h"

/* interfaces.md says "5 MB at most" for one item. This is the larger way to
 * read that, so the frame never refuses what the mailbox accepted. */
#define PF_ENVELOPE_MAX (5u * 1024u * 1024u)
#define PF_ENVELOPE_OVERHEAD (1u + PF_IV_SIZE + PF_TAG_SIZE)

/* Longer text is cut at a whole character. */
#define PF_CAPTION_MAX 500
#define PF_SENDER_MAX 100

typedef struct {
    char taken[21];  /* "2026-12-20T15:30:12Z" in UTC, the same without Z in local time, or "" */
    char caption[PF_CAPTION_MAX + 1];
    char sender[PF_SENDER_MAX + 1];
} pf_photo_meta;

typedef struct {
    pf_photo_meta meta;
    const uint8_t *jpeg;  /* points into the buffer given to pf_envelope_open() */
    size_t jpeg_len;
} pf_envelope;

/* On any error *out is empty and the buffer holds nothing that was decrypted. */
pf_err pf_envelope_open(const uint8_t key[PF_KEY_SIZE], uint8_t *buf, size_t len, pf_envelope *out);

/* Reads {"takenAt":...,"caption":...,"sender":...}. Also the content of the
 * X-Photo-Meta header. Every field may be missing. Unknown fields, and fields
 * of the wrong kind, are ignored. A fraction of a second in takenAt is dropped,
 * any other form of date is ignored. PF_ERR_BAD_FORMAT if it is not one JSON object. */
pf_err pf_meta_parse(const void *json, size_t len, pf_photo_meta *out);

/* true for a real date and time in exactly the form "2026-12-20T15:30:12Z",
 * where the Z may be missing. */
bool pf_taken_valid(const char *text);

/* base64url without padding, as used in the invite link and in X-Photo-Meta. */
#define PF_KEY_TEXT_SIZE 44  /* 43 characters and the final zero */
size_t pf_base64url_encode(const uint8_t *in, size_t n, char *out, size_t cap);  /* 0 if cap is too small */
pf_err pf_base64url_decode(const char *in, size_t n, uint8_t *out, size_t cap, size_t *out_len);
