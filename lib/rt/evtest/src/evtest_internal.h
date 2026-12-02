#ifndef LIB_RT_EVTEST_SRC_EVTEST_INTERNAL_H
#define LIB_RT_EVTEST_SRC_EVTEST_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evstep/evstep.h"
#include "lib/rt/evtest/evtest.h"
#include "lib/rt/rawfile/rawfile.h"

enum { EVTEST_SYSTEM = 0 };

bool evtest_ready(const evtest *bench);
const ev_entry *evtest_entry_of(const evtest *bench, uint16_t kind);
evtest_rc evtest_check_event(const evtest *bench, const evtest_event *event);
bool evtest_seq_has_room(const evtest *bench);
ev_head evtest_head_of(const evtest_event *event, uint64_t seq);
bool evtest_record_at(const evtest *bench, uint32_t index, rawfile_record *record);
bool evtest_outputs_hold(const evtest *bench);
evtest_rc evtest_finish(evtest *bench, evstep_rc stepped, const evstep_result *result);

#endif
