#ifndef TOOLS_PARITY_CASES_ICASH_ICCASE_WINDOWS_H
#define TOOLS_PARITY_CASES_ICASH_ICCASE_WINDOWS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"

typedef struct iccase_windows {
    uint32_t listings;
    uint32_t pairs;
    uint32_t gaps;
    uint32_t unread;
} iccase_windows;

void iccase_windows_check(core_str_t exchanges, iccase_windows *windows);

#endif
