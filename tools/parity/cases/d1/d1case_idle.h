#ifndef TOOLS_PARITY_CASES_D1_D1CASE_IDLE_H
#define TOOLS_PARITY_CASES_D1_D1CASE_IDLE_H

#include <stdbool.h>
#include <stdint.h>

#include "tools/parity/cases/d1/d1case_new.h"

enum {
    D1CASE_IDLE_ROOM = 536870912,
    D1CASE_IDLE_STORE_BYTES = PARITY_NEW_KIT_DATA + D1CASE_IDLE_ROOM + 65536,
    D1CASE_IDLE_OUTSIDE = 4
};

typedef struct d1case_idle_figure {
    uint64_t file_bytes;
    uint64_t records;
    uint64_t outside_records;
    uint64_t exchanges;
    d1case_scan_rc raw;
    d1case_scan_rc lake;
} d1case_idle_figure;

typedef struct d1case_idle_count {
    uint64_t records;
    uint64_t outside_records;
    uint32_t system;
    bool line_start;
    bool in_system;
} d1case_idle_count;

typedef struct d1case_idle_work {
    d1case_new_work run;
    d1case_idle_count count;
    _Alignas(16) unsigned char store[D1CASE_IDLE_STORE_BYTES];
} d1case_idle_work;

d1case_new_rc d1case_idle_measure(d1case_idle_work *work, const d1case_def *def, d1case_idle_figure *figure);

#endif
