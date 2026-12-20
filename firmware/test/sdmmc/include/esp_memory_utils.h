#pragma once
#define esp_ptr_external_ram(p) ((void)(p), 0)
#define esp_ptr_dma_capable(p) ((void)(p), 1)
#define esp_ptr_dma_ext_capable(p) ((void)(p), 1)
#define esp_ptr_in_iram(p) ((void)(p), 1)
