#ifndef TOOLS_PARITY_CASES_D1_D1CASE_SCAN_H
#define TOOLS_PARITY_CASES_D1_D1CASE_SCAN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "tools/parity/outside/parity_outside.h"

enum { D1CASE_SCAN_WINDOW = 1048576, D1CASE_SCAN_OVERLAP = 2 * PARITY_OUTSIDE_CANARY_BYTES };

typedef struct d1case_scan {
    uint32_t services;
    parity_outside_spelling spelling;
    bool found;
    uint32_t which;
    size_t kept;
    char window[D1CASE_SCAN_WINDOW];
} d1case_scan;

typedef enum { D1CASE_SCAN_CLEAN = 0, D1CASE_SCAN_FOUND, D1CASE_SCAN_UNREADABLE } d1case_scan_rc;

d1case_scan_rc d1case_scan_raw(d1case_scan *scan, ports_kfs_t files, core_str_t name, uint32_t services);
d1case_scan_rc d1case_scan_lake(d1case_scan *scan, ports_kfs_t files, core_str_t name, uint32_t services);

#endif
