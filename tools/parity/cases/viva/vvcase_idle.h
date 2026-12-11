#ifndef TOOLS_PARITY_CASES_VIVA_VVCASE_IDLE_H
#define TOOLS_PARITY_CASES_VIVA_VVCASE_IDLE_H

#include <stdbool.h>
#include <stdint.h>

#include "tools/parity/cases/viva/vvcase_new.h"

enum {
    VVCASE_IDLE_ROOM = 536870912,
    VVCASE_IDLE_STORE_BYTES = PARITY_NEW_KIT_DATA + VVCASE_IDLE_ROOM + 65536,
    VVCASE_IDLE_OUTSIDE = 4
};

typedef struct vvcase_idle_figure {
    uint64_t file_bytes;
    uint64_t records;
    uint64_t outside_records;
    uint64_t exchanges;
    vvcase_scan_rc raw;
    vvcase_scan_rc lake;
} vvcase_idle_figure;

typedef struct vvcase_idle_count {
    uint64_t records;
    uint64_t outside_records;
    uint32_t system;
    bool line_start;
    bool in_system;
} vvcase_idle_count;

typedef struct vvcase_idle_work {
    vvcase_new_work run;
    vvcase_idle_count count;
    _Alignas(16) unsigned char store[VVCASE_IDLE_STORE_BYTES];
} vvcase_idle_work;

vvcase_new_rc vvcase_idle_measure(vvcase_idle_work *work, const vvcase_def *def, vvcase_idle_figure *figure);

#endif
