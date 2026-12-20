/* The part of ESP-IDF's flash access that its settings storage (NVS) uses.
 * nvs_tests.c has it in memory. */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef enum { ESP_PARTITION_TYPE_DATA = 1 } esp_partition_type_t;
typedef enum { ESP_PARTITION_SUBTYPE_DATA_NVS = 2, ESP_PARTITION_SUBTYPE_DATA_NVS_KEYS = 4, ESP_PARTITION_SUBTYPE_ANY = 0xff } esp_partition_subtype_t;
typedef struct {
    uint32_t address, size, erase_size;
    char label[17];
    bool encrypted, readonly;
} esp_partition_t;
typedef struct esp_blockdev *esp_blockdev_handle_t;  /* only named, not used */
const esp_partition_t *esp_partition_find_first(esp_partition_type_t, esp_partition_subtype_t, const char *label);
esp_err_t esp_partition_read(const esp_partition_t *, size_t from, void *to, size_t n);
esp_err_t esp_partition_read_raw(const esp_partition_t *, size_t from, void *to, size_t n);
esp_err_t esp_partition_write(const esp_partition_t *, size_t to, const void *from, size_t n);
esp_err_t esp_partition_write_raw(const esp_partition_t *, size_t to, const void *from, size_t n);
esp_err_t esp_partition_erase_range(const esp_partition_t *, size_t from, size_t n);
#ifdef __cplusplus
}
#endif
