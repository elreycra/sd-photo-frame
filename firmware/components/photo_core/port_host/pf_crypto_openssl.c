/* pf_crypto.h for a computer, with OpenSSL 3 or newer. */
#include "pf_crypto.h"

#include <limits.h>
#include <stdbool.h>
#include <openssl/crypto.h>
#include <openssl/evp.h>

pf_sha256 *pf_sha256_new(void)
{
    EVP_MD_CTX *c = EVP_MD_CTX_new();
    if (c && EVP_DigestInit_ex(c, EVP_sha256(), NULL) != 1) {
        EVP_MD_CTX_free(c);
        c = NULL;
    }
    return (pf_sha256 *)c;
}

pf_err pf_sha256_update(pf_sha256 *s, const void *data, size_t n)
{
    return EVP_DigestUpdate((EVP_MD_CTX *)s, data, n) == 1 ? PF_OK : PF_ERR_NO_MEMORY;
}

pf_err pf_sha256_finish(pf_sha256 *s, uint8_t out[PF_SHA256_SIZE])
{
    return EVP_DigestFinal_ex((EVP_MD_CTX *)s, out, NULL) == 1 ? PF_OK : PF_ERR_NO_MEMORY;
}

void pf_sha256_free(pf_sha256 *s) { EVP_MD_CTX_free((EVP_MD_CTX *)s); }

void pf_wipe(void *p, size_t n) { OPENSSL_cleanse(p, n); }

pf_err pf_aes256gcm_open(const uint8_t key[PF_KEY_SIZE], const uint8_t iv[PF_IV_SIZE],
                         const uint8_t *aad, size_t aad_len,
                         uint8_t *buf, size_t len, const uint8_t tag[PF_TAG_SIZE])
{
    if (len > INT_MAX || aad_len > INT_MAX) return PF_ERR_TOO_LARGE;
    EVP_CIPHER_CTX *c = EVP_CIPHER_CTX_new();
    if (!c) return PF_ERR_NO_MEMORY;
    int n = 0;
    uint8_t last[16];
    bool ready = EVP_DecryptInit_ex(c, EVP_aes_256_gcm(), NULL, key, iv) == 1 &&
                 EVP_DecryptUpdate(c, NULL, &n, aad, (int)aad_len) == 1 &&
                 (len == 0 || EVP_DecryptUpdate(c, buf, &n, buf, (int)len) == 1) &&
                 EVP_CIPHER_CTX_ctrl(c, EVP_CTRL_GCM_SET_TAG, PF_TAG_SIZE, (void *)tag) == 1;
    pf_err err = !ready ? PF_ERR_NO_MEMORY
                        : EVP_DecryptFinal_ex(c, last, &n) == 1 ? PF_OK : PF_ERR_AUTH;
    EVP_CIPHER_CTX_free(c);
    if (err) pf_wipe(buf, len);
    return err;
}
