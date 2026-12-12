#ifndef LIB_RT_EVTEST_SRC_EVTEST_INTERNAL_H
#define LIB_RT_EVTEST_SRC_EVTEST_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evstep/evstep.h"
#include "lib/rt/evtest/evtest.h"
#include "lib/rt/rawfile/rawfile.h"

enum { EVTEST_SYSTEM = 0, EVTEST_SCAN_WAKES = 4 };

typedef struct evtest_scan {
    uint32_t wakes;
    uint32_t visible;
    evtest_wake_record least;
    evtest_wake_record seen[EVTEST_SCAN_WAKES];
} evtest_scan;

typedef struct evtest_shape {
    const ev_kind_ref *inputs;
    uint16_t input_count;
    uint32_t step_bytes;
} evtest_shape;

bool evtest_ready(const evtest *bench);
const ev_entry *evtest_entry_of(const evtest *bench, uint16_t kind);
evtest_rc evtest_check_event(const evtest *bench, const evtest_event *event);
bool evtest_seq_has_room(const evtest *bench);
ev_head evtest_head_of(const evtest_event *event, uint64_t seq);
bool evtest_next_record(const unsigned char *bytes, uint32_t end, uint32_t *offset, rawfile_record *record);
bool evtest_scan_outputs(const evtest *bench, evtest_scan *scan);
bool evtest_visible_at(const evtest *bench, uint32_t index, rawfile_record *record);
bool evtest_record_at(const evtest *bench, uint32_t index, rawfile_record *record);
bool evtest_outputs_hold(const evtest *bench);
evtest_rc evtest_finish(evtest *bench, evstep_rc stepped, const evstep_result *result);
void evtest_clean_report(evwire_report *report);
evtest_rc evtest_open_shaped(evtest *bench, const evtest_config *config, const evtest_shape *shape,
                             evwire_report *report);
bool evtest_outside_area(const evtest *bench, const evtest_event *event);
void evtest_drop_outputs(evtest *bench);
evtest_rc evtest_deliver_through(evtest *bench, const evtest_event *event, const evtest_kit_config *window,
                                 evstep_result *result);

#endif
