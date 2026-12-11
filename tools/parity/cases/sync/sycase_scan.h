#ifndef TOOLS_PARITY_CASES_SYNC_SYCASE_SCAN_H
#define TOOLS_PARITY_CASES_SYNC_SYCASE_SCAN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "tools/parity/outside/parity_outside.h"

enum { SYCASE_SCAN_WINDOW = 1048576, SYCASE_SCAN_OVERLAP = 2 * PARITY_OUTSIDE_CANARY_BYTES };

typedef struct sycase_scan {
    uint32_t services;
    parity_outside_spelling spelling;
    bool found;
    uint32_t which;
    size_t kept;
    char window[SYCASE_SCAN_WINDOW];
} sycase_scan;

typedef enum { SYCASE_SCAN_CLEAN = 0, SYCASE_SCAN_FOUND, SYCASE_SCAN_UNREADABLE } sycase_scan_rc;

sycase_scan_rc sycase_scan_raw(sycase_scan *scan, ports_kfs_t files, core_str_t name, uint32_t services);
sycase_scan_rc sycase_scan_lake(sycase_scan *scan, ports_kfs_t files, core_str_t name, uint32_t services);

#endif
