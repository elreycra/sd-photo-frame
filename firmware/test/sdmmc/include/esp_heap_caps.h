#pragma once
#include <stdlib.h>
#include <string.h>
#define MALLOC_CAP_8BIT 1
#define MALLOC_CAP_DMA 2
#define MALLOC_CAP_INTERNAL 4
#define MALLOC_CAP_SPIRAM 8
#define MALLOC_CAP_DEFAULT 16
#define MALLOC_CAP_CACHE_ALIGNED 32
/* On the chip, memory for the card driver starts at a multiple of 64. */
static inline void *heap_caps_malloc(size_t size, unsigned caps)
{
    (void)caps;
    return aligned_alloc(64, (size + 63) / 64 * 64);
}
static inline void *heap_caps_calloc(size_t n, size_t size, unsigned caps)
{
    void *p = heap_caps_malloc(n * size, caps);
    return p ? memset(p, 0, n * size) : p;
}
#define heap_caps_free free
#define heap_caps_get_allocated_size(p) ((void)(p), (size_t)4096)
