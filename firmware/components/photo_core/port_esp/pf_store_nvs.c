/* Tested on a computer with the storage code of ESP-IDF v6.0.3, see test/nvs.
 * NOT RUN ON A BOARD YET. */
#include "pf_store_nvs.h"

#include "nvs_flash.h"

static pf_err from_esp(esp_err_t e)
{
    switch (e) {
    case ESP_OK: return PF_OK;
    case ESP_ERR_NVS_NOT_FOUND: return PF_ERR_NOT_FOUND;
    case ESP_ERR_NVS_INVALID_LENGTH: return PF_ERR_BAD_FORMAT;  /* longer than any text we save */
    default: return PF_ERR_IO;
    }
}

static pf_err n_get(void *ctx, const char *key, char *out, size_t cap)
{
    return from_esp(nvs_get_str(((pf_nvs *)ctx)->handle, key, out, &cap));
}

static pf_err n_set(void *ctx, const char *key, const char *text)
{
    nvs_handle_t h = ((pf_nvs *)ctx)->handle;
    esp_err_t e = nvs_set_str(h, key, text);
    return from_esp(e ? e : nvs_commit(h));
}

pf_err pf_store_nvs_open(pf_store *store, pf_nvs *state)
{
    *state = (pf_nvs){ 0 };
    *store = (pf_store){ .ctx = state, .get = n_get, .set = n_set };
    esp_err_t e = nvs_flash_init();
    return from_esp(e ? e : nvs_open("frame", NVS_READWRITE, &state->handle));
}
