/* ESP-IDF's own. Only its check of a size does not hold on a computer, where
 * addresses are longer. */
#pragma once
#include <assert.h>
#pragma push_macro("_Static_assert")
#define _Static_assert(...) struct not_checked_here
#include_next "soc/sdmmc_struct.h"
#pragma pop_macro("_Static_assert")
