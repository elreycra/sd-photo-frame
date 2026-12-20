#pragma once

#include <stddef.h>
#include <stdint.h>

typedef struct { uint8_t reg, value, wait_ms; } pf_panel_command;
extern const pf_panel_command pf_panel_start[];
extern const size_t pf_panel_start_count;
