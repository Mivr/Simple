#ifndef TOOLS_PARITY_CASES_ICASH_ICCASE_IDLE_H
#define TOOLS_PARITY_CASES_ICASH_ICCASE_IDLE_H

#include <stdbool.h>
#include <stdint.h>

#include "tools/parity/cases/icash/iccase_new.h"
#include "tools/parity/cases/icash/iccase_windows.h"

enum {
    ICCASE_IDLE_ROOM = 536870912,
    ICCASE_IDLE_STORE_BYTES = PARITY_NEW_KIT_DATA + ICCASE_IDLE_ROOM + 65536,
    ICCASE_IDLE_OUTSIDE = 4
};

typedef struct iccase_idle_figure {
    uint64_t file_bytes;
    uint64_t records;
    uint64_t outside_records;
    uint64_t exchanges;
    iccase_scan_rc raw;
    iccase_scan_rc lake;
} iccase_idle_figure;

typedef struct iccase_idle_count {
    uint64_t records;
    uint64_t outside_records;
    uint32_t system;
    bool line_start;
    bool in_system;
} iccase_idle_count;

typedef struct iccase_idle_work {
    iccase_new_work run;
    iccase_idle_count count;
    _Alignas(16) unsigned char store[ICCASE_IDLE_STORE_BYTES];
} iccase_idle_work;

iccase_new_rc iccase_idle_measure(iccase_idle_work *work, const iccase_def *def, iccase_idle_figure *figure);

#endif
