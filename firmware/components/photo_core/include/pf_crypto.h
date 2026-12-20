/* The cryptography the photo core needs. The maths comes from a known library:
 * the chip's own support on the frame (port_esp), OpenSSL on a computer
 * (port_host). */
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "pf_err.h"

#define PF_SHA256_SIZE 32
#define PF_KEY_SIZE 32
#define PF_IV_SIZE 12
#define PF_TAG_SIZE 16

typedef struct pf_sha256 pf_sha256;
pf_sha256 *pf_sha256_new(void);                           /* NULL if out of memory */
pf_err pf_sha256_update(pf_sha256 *s, const void *data, size_t n);
pf_err pf_sha256_finish(pf_sha256 *s, uint8_t out[PF_SHA256_SIZE]);
void pf_sha256_free(pf_sha256 *s);                        /* NULL is fine */

/* Decrypts buf in place. Returns PF_ERR_AUTH, with buf wiped, if the tag does
 * not match. */
pf_err pf_aes256gcm_open(const uint8_t key[PF_KEY_SIZE], const uint8_t iv[PF_IV_SIZE],
                         const uint8_t *aad, size_t aad_len,
                         uint8_t *buf, size_t len, const uint8_t tag[PF_TAG_SIZE]);

/* Wipes memory in a way the compiler will not remove. */
void pf_wipe(void *p, size_t n);
