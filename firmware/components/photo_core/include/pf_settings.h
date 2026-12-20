/* Settings the owner changes in the app. They are kept on the chip, not on the
 * card, so they stay when the card is changed. */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "pf_err.h"
#include "pf_view.h"

/* A few short texts on the chip. On the frame this is port_esp/pf_store_nvs.c. */
typedef struct {
    void *ctx;
    /* PF_ERR_NOT_FOUND if it was never saved. */
    pf_err (*get)(void *ctx, const char *key, char *out, size_t cap);
    /* Returns once the text is safe. If the power goes before that, the old or
     * the new text is there afterwards. */
    pf_err (*set)(void *ctx, const char *key, const char *text);
} pf_store;

/* *hangs is always usable: landscape if nothing was saved or it cannot be read.
 * PF_ERR_NOT_FOUND is normal on a new frame. */
pf_err pf_settings_load_hangs(const pf_store *store, pf_hangs *hangs);
pf_err pf_settings_save_hangs(const pf_store *store, pf_hangs hangs);
