/* Included before every file of ESP-IDF: what the chip's own C library has. */
#pragma once
#include <assert.h>
#include <inttypes.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#define _SYS_TYPES_FD_SET 1  /* what the chip's select.h says when it is there */
#include "freertos/task.h"
#define esp_rom_delay_us(us) ((void)(us))
#ifndef __containerof
#define __containerof(p, type, field) ((type *)((char *)(p) - offsetof(type, field)))
#endif
