/* One program on a computer plays both the card's task and the Wi-Fi task, so
 * these only count and remember. sdmmc_tests.c has them. */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "sdkconfig.h"
#include "esp_heap_caps.h"
typedef uint32_t TickType_t;
typedef int BaseType_t;
typedef unsigned UBaseType_t;
typedef int portMUX_TYPE;
typedef int _lock_t;
#define pdTRUE 1
#define pdFALSE 0
#define pdPASS 1
#define portMAX_DELAY 0xffffffffu
#define portTICK_PERIOD_MS 1
#define pdMS_TO_TICKS(ms) (ms)
#define portMUX_INITIALIZER_UNLOCKED 0
#define portENTER_CRITICAL(mux) ((void)(mux), critical(1))
#define portEXIT_CRITICAL(mux) ((void)(mux), critical(-1))
#define portYIELD_FROM_ISR() ((void)0)
#define _lock_acquire(lock) ((void)(lock))
#define _lock_release(lock) ((void)(lock))
void critical(int change);
typedef struct pretend_queue *QueueHandle_t;
typedef QueueHandle_t SemaphoreHandle_t;
