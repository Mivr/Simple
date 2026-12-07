#ifndef SYSTEMS_VENUE_STAFF_VIEW_REPORT_TESTS_VIEW_REPORT_FUZZ_H
#define SYSTEMS_VENUE_STAFF_VIEW_REPORT_TESTS_VIEW_REPORT_FUZZ_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/venue/staff/view_report/tests/view_report_bench.h"

enum { VF_TAIL_CAP = 160 };

typedef struct vf_source {
    uint64_t state;
} vf_source;

typedef struct vf_case {
    staff_answered_report answered;
    unsigned char tail[VF_TAIL_CAP];
    uint32_t tail_bytes;
    int64_t now;
    bool agree;
} vf_case;

uint32_t vf_draw(vf_source *source, uint32_t bound);
void vf_build_state(vf_source *source, uint8_t extremes);
void vf_build_extremes(vf_source *source);
bool vf_text_holds(const vf_case *current, core_str_t shown, bool is_error);

#endif
