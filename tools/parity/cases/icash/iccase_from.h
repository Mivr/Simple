#ifndef TOOLS_PARITY_CASES_ICASH_ICCASE_FROM_H
#define TOOLS_PARITY_CASES_ICASH_ICCASE_FROM_H

#include <stdbool.h>

#include "lib/base/core/str.h"

core_str_t iccase_listing_from(core_str_t exchanges, bool last);
core_str_t iccase_taken_less_overlap(void);

#endif
