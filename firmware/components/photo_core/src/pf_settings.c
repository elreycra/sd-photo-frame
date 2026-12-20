#include "pf_settings.h"

#define KEY_HANGS "hangs"

pf_err pf_settings_load_hangs(const pf_store *store, pf_hangs *hangs)
{
    char text[16];
    *hangs = PF_LANDSCAPE;
    pf_err err = store->get(store->ctx, KEY_HANGS, text, sizeof text);
    if (err) return err;
    return pf_hangs_parse(text, hangs) ? PF_OK : PF_ERR_BAD_FORMAT;
}

pf_err pf_settings_save_hangs(const pf_store *store, pf_hangs hangs)
{
    return store->set(store->ctx, KEY_HANGS, pf_hangs_name(hangs));
}
