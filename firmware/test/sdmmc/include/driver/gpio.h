/* Pins are only wires to the pretend controller. */
#pragma once
#include <stdint.h>
#include "esp_err.h"
#include "soc/gpio_num.h"
typedef int gpio_mode_t;
#define GPIO_NUM_NC (-1)
#define GPIO_MODE_INPUT 1
#define GPIO_MODE_OUTPUT 2
#define GPIO_MODE_INPUT_OUTPUT 3
#define GPIO_PULLUP_ONLY 0
#define GPIO_PULLUP_ENABLE 1
#define GPIO_PULLUP_DISABLE 0
#define GPIO_PULLDOWN_DISABLE 0
#define GPIO_INTR_DISABLE 0
#define GPIO_IS_VALID_GPIO(pin) ((pin) >= 0 && (pin) < 55)
#define GPIO_IS_VALID_OUTPUT_GPIO GPIO_IS_VALID_GPIO
typedef struct { uint64_t pin_bit_mask; int mode, pull_up_en, pull_down_en, intr_type; } gpio_config_t;
int gpio_get_level(int pin);
#define gpio_config(how) ((void)(how), ESP_OK)
#define gpio_output_disable(pin) ((void)(pin), ESP_OK)
#define gpio_set_direction(pin, mode) ((void)(pin), ESP_OK)
#define gpio_set_level(pin, level) ((void)(pin), ESP_OK)
#define gpio_set_pull_mode(pin, mode) ((void)(pin), ESP_OK)
#define gpio_pulldown_dis(pin) ((void)(pin), ESP_OK)
extern uint64_t pull_ups;  /* a bit for each pin */
#define gpio_pullup_en(pin) (pull_ups |= 1ull << (pin), ESP_OK)
#define gpio_reset_pin(pin) (pull_ups &= ~(1ull << (pin)), ESP_OK)
#define gpio_set_drive_capability(pin, cap) ((void)(pin), ESP_OK)
