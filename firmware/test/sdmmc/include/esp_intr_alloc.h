#pragma once
#include "esp_err.h"
typedef struct pretend_interrupt *intr_handle_t;
typedef void (*intr_handler_t)(void *);
esp_err_t esp_intr_alloc(int source, int flags, intr_handler_t handler, void *arg, intr_handle_t *out);
esp_err_t esp_intr_free(intr_handle_t h);
#define ETS_SDIO_HOST_INTR_SOURCE 1
