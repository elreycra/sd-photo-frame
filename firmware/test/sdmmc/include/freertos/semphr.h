#pragma once
#include "freertos/queue.h"
SemaphoreHandle_t xSemaphoreCreateBinaryWithCaps(unsigned caps);
SemaphoreHandle_t xSemaphoreCreateMutexWithCaps(unsigned caps);
void vSemaphoreDeleteWithCaps(SemaphoreHandle_t s);
int xSemaphoreTake(SemaphoreHandle_t s, TickType_t wait);
int xSemaphoreGive(SemaphoreHandle_t s);
int xSemaphoreGiveFromISR(SemaphoreHandle_t s, int *woken);
