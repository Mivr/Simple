#ifndef LIB_RT_EVWIRE_TESTS_FIXTURES_CLOCKWORK_H
#define LIB_RT_EVWIRE_TESTS_FIXTURES_CLOCKWORK_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    CALENDAR_EVENT = 1 * EV_SCOPE_KINDS + 0,
    CALENDAR_CLOCK_TICK = 1 * EV_SCOPE_KINDS + 1,
    CALENDAR_CLOCK_WAKE = 1 * EV_SCOPE_KINDS + 2,
    STAFF_ROSTER = 2 * EV_SCOPE_KINDS + 0,
    STAFF_CLOCK_TICK = 2 * EV_SCOPE_KINDS + 1,
    STAFF_CLOCK_WAKE = 2 * EV_SCOPE_KINDS + 2,
    POST_LETTER = 3 * EV_SCOPE_KINDS + 0,
    LOOKALIKE_CLOCK_WAKE = 2 * EV_SCOPE_KINDS + 0,
    WORK_SLOT_EVENT = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    WORK_SLOT_WAKE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1
};

enum { WORK_VENUE = 0, WORK_OUTPOST = 1, WORK_CALENDAR = 0, WORK_STAFF = 1, WORK_SHIFTS_BYTES = 16 };

typedef struct work_wake {
    uint32_t after_s;
    uint32_t from_s;
} work_wake;

typedef struct work_mark {
    uint64_t value;
} work_mark;

extern const ev_entry work_tick_entry;
extern const ev_entry work_wake_entry;
extern const ev_entry calendar_event_entry;
extern const ev_entry staff_roster_entry;
extern const ev_entry post_letter_entry;
extern const ev_entry lookalike_wake_entry;

extern const ev_catalog work_clock_library;
extern const ev_catalog evwire_calendar_catalog;
extern const ev_catalog calendar_plain_catalog;
extern const ev_catalog evwire_staff_catalog;
extern const ev_catalog lookalike_catalog;
extern const ev_catalog post_catalog;

extern const ev_module evwire_shifts_module;
extern const ev_application clockwork_application;

#endif
