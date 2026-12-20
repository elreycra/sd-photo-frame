/* pf_store of pf_settings.h on the frame, in the chip's own flash. */
#pragma once

#include "nvs.h"
#include "pf_settings.h"

typedef struct { nvs_handle_t handle; } pf_nvs;

/* If this fails, reading and saving answer PF_ERR_IO and the frame goes on with
 * its defaults. Do not erase the storage to repair it, as many examples do: the
 * Wi-Fi password and the mailbox key will be in it too. */
pf_err pf_store_nvs_open(pf_store *store, pf_nvs *state);
