#pragma once
#include <stdio.h>
extern int show_log;
#define SHOW(tag, ...) do { (void)(tag); if (show_log) { printf("    %s: ", tag); printf(__VA_ARGS__); printf("\n"); } } while (0)
#define ESP_LOGE SHOW
#define ESP_LOGW SHOW
#define ESP_LOGI SHOW
#define ESP_LOGD(tag, ...) ((void)(tag))
#define ESP_LOGV(tag, ...) ((void)(tag))
#define ESP_EARLY_LOGE SHOW
#define ESP_DRAM_LOGE SHOW
#define ESP_LOG_BUFFER_HEXDUMP(...) ((void)0)
