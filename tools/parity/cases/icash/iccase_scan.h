#ifndef TOOLS_PARITY_CASES_ICASH_ICCASE_SCAN_H
#define TOOLS_PARITY_CASES_ICASH_ICCASE_SCAN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "tools/parity/outside/parity_outside.h"

enum { ICCASE_SCAN_WINDOW = 1048576, ICCASE_SCAN_OVERLAP = 2 * PARITY_OUTSIDE_CANARY_BYTES };

typedef struct iccase_scan {
    uint32_t services;
    parity_outside_spelling spelling;
    bool found;
    uint32_t which;
    size_t kept;
    char window[ICCASE_SCAN_WINDOW];
} iccase_scan;

typedef enum { ICCASE_SCAN_CLEAN = 0, ICCASE_SCAN_FOUND, ICCASE_SCAN_UNREADABLE } iccase_scan_rc;

iccase_scan_rc iccase_scan_raw(iccase_scan *scan, ports_kfs_t files, core_str_t name, uint32_t services);
iccase_scan_rc iccase_scan_lake(iccase_scan *scan, ports_kfs_t files, core_str_t name, uint32_t services);

#endif
