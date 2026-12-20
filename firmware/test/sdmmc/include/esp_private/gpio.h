#pragma once
#include "driver/gpio.h"
#define gpio_iomux_output(pin, func) ((void)(pin))
#define gpio_iomux_input(pin, func, sig) ((void)(pin))
#define gpio_iomux_out(pin, func, inv) ((void)(pin))
#define gpio_iomux_in(pin, sig) ((void)(pin))
#define gpio_func_sel(pin, func) ((void)(pin))
#define gpio_input_enable(pin) ((void)(pin))
#define esp_rom_gpio_pad_select_gpio(pin) ((void)(pin))
#define esp_rom_gpio_connect_in_signal(pin, sig, inv) ((void)(pin))
#define esp_rom_gpio_connect_out_signal(pin, sig, inv, en) ((void)(pin))
#define GPIO_MATRIX_CONST_ONE_INPUT 0x3f
#define GPIO_MATRIX_CONST_ZERO_INPUT 0x3e
