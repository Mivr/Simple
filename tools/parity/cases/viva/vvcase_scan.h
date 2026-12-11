#ifndef TOOLS_PARITY_CASES_VIVA_VVCASE_SCAN_H
#define TOOLS_PARITY_CASES_VIVA_VVCASE_SCAN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "tools/parity/outside/parity_outside.h"

enum { VVCASE_SCAN_WINDOW = 1048576, VVCASE_SCAN_OVERLAP = 2 * PARITY_OUTSIDE_CANARY_BYTES };

typedef struct vvcase_scan {
    uint32_t services;
    parity_outside_spelling spelling;
    bool found;
    uint32_t which;
    size_t kept;
    char window[VVCASE_SCAN_WINDOW];
} vvcase_scan;

typedef enum { VVCASE_SCAN_CLEAN = 0, VVCASE_SCAN_FOUND, VVCASE_SCAN_UNREADABLE } vvcase_scan_rc;

vvcase_scan_rc vvcase_scan_raw(vvcase_scan *scan, ports_kfs_t files, core_str_t name, uint32_t services);
vvcase_scan_rc vvcase_scan_lake(vvcase_scan *scan, ports_kfs_t files, core_str_t name, uint32_t services);

#endif
