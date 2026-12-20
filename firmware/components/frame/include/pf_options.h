/* Everything the frame remembers on its chip: the owner's settings, the phones
 * that may talk to it, the Wi-Fi and the mailbox. Nothing of this is ever
 * written to the card. */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "pf_crypto.h"
#include "pf_err.h"
#include "pf_json.h"
#include "pf_settings.h"

/* ---- settings, the fields of /api/v1/settings ---- */

typedef struct {
    char name[65];
    pf_hangs hangs;
    uint32_t seconds;     /* for each photo */
    bool in_order;        /* not shuffled */
    bool schedule;        /* switch the screen off at night */
    int on, off;          /* minutes after midnight */
    char zone[48];        /* a name that pf_zone_rule() knows */
    int brightness;       /* 1 to 100 */
} pf_options;

void pf_options_default(pf_options *o);
/* *o is always usable afterwards. What cannot be read has its default. */
void pf_options_load(const pf_store *store, pf_options *o);
pf_err pf_options_save(const pf_store *store, const pf_options *o);
/* Takes over the fields that are in this JSON. PF_ERR_BAD_FORMAT if one of them
 * has a wrong value or it is not an object, and then *o is as it was. */
pf_err pf_options_change(pf_options *o, const void *json, size_t n);
void pf_options_write(pf_json_writer *w, const pf_options *o);

/* ---- phones that joined ---- */

/* Only the hash of a phone's token is kept. One more phone pushes out the one
 * that joined first. */
#define PF_PHONES_MAX 24
typedef struct {
    uint8_t hash[PF_PHONES_MAX][PF_SHA256_SIZE];  /* oldest first */
    int count;
} pf_phones;

void pf_phones_load(const pf_store *store, pf_phones *p);
pf_err pf_phones_save(const pf_store *store, const pf_phones *p);
pf_err pf_phones_add(pf_phones *p, const char *token);
/* Compares secrets. Takes the same time wherever they differ, so that nobody can
 * find one out letter by letter with a watch. */
bool pf_same(const void *a, const void *b, size_t n);
bool pf_phones_know(const pf_phones *p, const char *token);

/* 32 random bytes as base64url */
#define PF_TOKEN_TEXT 44
void pf_token_text(const uint8_t random[32], char out[PF_TOKEN_TEXT]);
/* 64 hex digits of the SHA-256 of a text */
#define PF_HASH_TEXT 65
pf_err pf_hash_text(const char *text, char out[PF_HASH_TEXT]);

/* ---- Wi-Fi ---- */

typedef struct {
    char name[33];
    char password[65];
} pf_wifi_login;

/* PF_ERR_NOT_FOUND if none was saved. */
pf_err pf_wifi_load(const pf_store *store, pf_wifi_login *w);
pf_err pf_wifi_save(const pf_store *store, const pf_wifi_login *w);

/* ---- mailbox ---- */

#define PF_URL_MAX 160
typedef struct {
    char url[PF_URL_MAX + 1];  /* "https://host", "" if there is no mailbox */
    char password[201];
    char box[PF_TOKEN_TEXT], sender[PF_TOKEN_TEXT], frame[PF_TOKEN_TEXT], key[PF_TOKEN_TEXT];
    char old_key[PF_TOKEN_TEXT];  /* from before the last reset, for photos that were waiting then */
} pf_mailbox_login;

/* which is "mailbox" for the one in use, and "mailbox_old" for the one before it
 * that still has to be emptied. */
pf_err pf_mailbox_load(const pf_store *store, const char *which, pf_mailbox_login *m);
/* With url "" everything about the mailbox is forgotten. */
pf_err pf_mailbox_save(const pf_store *store, const char *which, const pf_mailbox_login *m);
