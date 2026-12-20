/* pf_crypto.h for the frame, with the PSA functions that ESP-IDF 5.5 and 6.x
 * both have. ESP-IDF sends AES and SHA to the chip's own hardware.
 *
 * NOT COMPILED YET: ESP-IDF was not installed when this was written. */
#include "pf_crypto.h"

#include <stdlib.h>
#include <string.h>

#include "psa/crypto.h"

static pf_err start(void)
{
    /* Safe to call again: it does nothing after the first time. */
    return psa_crypto_init() == PSA_SUCCESS ? PF_OK : PF_ERR_NO_MEMORY;
}

struct pf_sha256 {
    psa_hash_operation_t op;
};

pf_sha256 *pf_sha256_new(void)
{
    if (start()) return NULL;
    pf_sha256 *s = calloc(1, sizeof *s);
    if (!s) return NULL;
    s->op = psa_hash_operation_init();
    if (psa_hash_setup(&s->op, PSA_ALG_SHA_256) != PSA_SUCCESS) {
        free(s);
        return NULL;
    }
    return s;
}

pf_err pf_sha256_update(pf_sha256 *s, const void *data, size_t n)
{
    return psa_hash_update(&s->op, data, n) == PSA_SUCCESS ? PF_OK : PF_ERR_NO_MEMORY;
}

pf_err pf_sha256_finish(pf_sha256 *s, uint8_t out[PF_SHA256_SIZE])
{
    size_t n = 0;
    psa_status_t st = psa_hash_finish(&s->op, out, PF_SHA256_SIZE, &n);
    return st == PSA_SUCCESS && n == PF_SHA256_SIZE ? PF_OK : PF_ERR_NO_MEMORY;
}

void pf_sha256_free(pf_sha256 *s)
{
    if (!s) return;
    psa_hash_abort(&s->op);
    free(s);
}

void pf_wipe(void *p, size_t n)
{
    volatile uint8_t *b = p;
    while (n--) *b++ = 0;
}

pf_err pf_aes256gcm_open(const uint8_t key[PF_KEY_SIZE], const uint8_t iv[PF_IV_SIZE],
                         const uint8_t *aad, size_t aad_len,
                         uint8_t *buf, size_t len, const uint8_t tag[PF_TAG_SIZE])
{
    if (start()) return PF_ERR_NO_MEMORY;

    psa_key_attributes_t attr = PSA_KEY_ATTRIBUTES_INIT;
    psa_set_key_usage_flags(&attr, PSA_KEY_USAGE_DECRYPT);
    psa_set_key_algorithm(&attr, PSA_ALG_GCM);
    psa_set_key_type(&attr, PSA_KEY_TYPE_AES);
    psa_set_key_bits(&attr, 256);
    psa_key_id_t id = PSA_KEY_ID_NULL;
    if (psa_import_key(&attr, key, PF_KEY_SIZE, &id) != PSA_SUCCESS) return PF_ERR_NO_MEMORY;

    /* In pieces: one call for the whole photo may make PSA copy all of it,
     * which would need another 5 MB. */
    enum { PIECE = 4096 };
    uint8_t *piece = malloc(PIECE + 16);
    psa_aead_operation_t op = psa_aead_operation_init();
    psa_status_t st = piece ? psa_aead_decrypt_setup(&op, id, PSA_ALG_GCM)
                            : PSA_ERROR_INSUFFICIENT_MEMORY;
    if (st == PSA_SUCCESS) st = psa_aead_set_lengths(&op, aad_len, len);
    if (st == PSA_SUCCESS) st = psa_aead_set_nonce(&op, iv, PF_IV_SIZE);
    if (st == PSA_SUCCESS) st = psa_aead_update_ad(&op, aad, aad_len);

    /* PSA may hold back up to 15 bytes, so what comes out never overtakes what
     * has been read. */
    size_t in = 0, out = 0, n = 0;
    while (st == PSA_SUCCESS && in < len) {
        size_t part = len - in < PIECE ? len - in : PIECE;
        st = psa_aead_update(&op, buf + in, part, piece, PIECE + 16, &n);
        in += part;
        if (st == PSA_SUCCESS) {
            if (n > in - out) st = PSA_ERROR_CORRUPTION_DETECTED;
            else { memcpy(buf + out, piece, n); out += n; }
        }
    }
    if (st == PSA_SUCCESS) {
        st = psa_aead_verify(&op, piece, PIECE + 16, &n, tag, PF_TAG_SIZE);
        if (st == PSA_SUCCESS) {
            if (n != len - out) st = PSA_ERROR_CORRUPTION_DETECTED;
            else memcpy(buf + out, piece, n);
        }
    }
    psa_aead_abort(&op);
    psa_destroy_key(id);
    if (piece) pf_wipe(piece, PIECE + 16);
    free(piece);

    if (st == PSA_SUCCESS) return PF_OK;
    pf_wipe(buf, len);
    return st == PSA_ERROR_INVALID_SIGNATURE ? PF_ERR_AUTH : PF_ERR_NO_MEMORY;
}
