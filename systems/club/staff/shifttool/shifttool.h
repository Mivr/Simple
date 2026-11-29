#ifndef SHIFTTOOL_H
#define SHIFTTOOL_H

#include "systems/club/base/kit/kit.h"
#include "systems/club/staff/shifts/shifts.h"

enum { SHIFTTOOL_FACTS_CAP = 8, SHIFTTOOL_EVENTS_CAP = 2 * SHIFTS_RANGE_CAP };

typedef struct {
    club_env_t env;
    ev_t facts[SHIFTTOOL_FACTS_CAP];
    shifts_event_t events[SHIFTTOOL_EVENTS_CAP];
    shifts_shift_t view[SHIFTS_PER_EVENT];
    shifts_person_shift_t mine[SHIFTS_EVENTS_CAP];
    const cal_entry_t *found[SHIFTS_RANGE_CAP];
    const shifts_series_t *series[SHIFTS_SERIES_CAP];
} shifttool_ctx_t;

extern const club_toolset_t shifttool_toolset;
#endif
