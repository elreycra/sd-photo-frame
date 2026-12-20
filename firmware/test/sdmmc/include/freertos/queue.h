#pragma once
#include "freertos/FreeRTOS.h"
QueueHandle_t xQueueCreateWithCaps(unsigned items, unsigned size, unsigned caps);
void vQueueDeleteWithCaps(QueueHandle_t q);
int xQueueReceive(QueueHandle_t q, void *to, TickType_t wait);
int xQueueSendFromISR(QueueHandle_t q, const void *from, int *woken);
