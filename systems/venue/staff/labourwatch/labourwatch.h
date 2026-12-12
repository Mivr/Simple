#ifndef SYSTEMS_VENUE_STAFF_LABOURWATCH_LABOURWATCH_H
#define SYSTEMS_VENUE_STAFF_LABOURWATCH_LABOURWATCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/front/notify/catalog/notify_catalog.h"
#include "systems/venue/staff/catalog/staff_catalog.h"
#include "systems/venue/staff/contracts/contracts.h"

enum {
    LABOURWATCH_RAISED_CAP = 2048,
    LABOURWATCH_PENDING_CAP = 32,
    LABOURWATCH_NIGHTS = 14,
    LABOURWATCH_SCHEDULE_WARN_DAY = 25,
    LABOURWATCH_UTC_OFFSET_S = CONTRACTS_UTC_OFFSET_S,
    LABOURWATCH_WEEK_AT = 4,
    LABOURWATCH_RULE_AT = 8,
    LABOURWATCH_FINDING_BYTES = 9,
    LABOURWATCH_DAY_BYTES = 4,
    LABOURWATCH_PAIR_BYTES = 20,
    LABOURWATCH_PENDING_BYTES = 32,
    LABOURWATCH_RAISES_BYTES = 42008
};

typedef struct labourwatch_pair {
    uint8_t subject[NOTIFY_SUBJECT_BYTES];
    uint16_t kind;
    uint16_t reserved;
} labourwatch_pair;

typedef struct labourwatch_pending {
    uint64_t seq;
    labourwatch_pair pair;
    uint32_t used;
} labourwatch_pending;

typedef struct labourwatch_raises {
    labourwatch_pair raised[LABOURWATCH_RAISED_CAP];
    labourwatch_pending pending[LABOURWATCH_PENDING_CAP];
    uint32_t n_raised;
    uint32_t n_raised_full;
    uint32_t n_pending_full;
    uint32_t n_ignored;
    uint32_t wake_s;
    uint32_t reserved;
} labourwatch_raises;

typedef struct labourwatch_state {
    labourwatch_raises raises;
} labourwatch_state;

_Static_assert(sizeof(labourwatch_pair) == LABOURWATCH_PAIR_BYTES, "a raised pair is 20 bytes");
_Static_assert(offsetof(labourwatch_pair, kind) == NOTIFY_SUBJECT_BYTES, "labourwatch_pair has no implicit padding");
_Static_assert(sizeof(labourwatch_pending) == LABOURWATCH_PENDING_BYTES, "a pending raise is 32 bytes");
_Static_assert(offsetof(labourwatch_pending, used) == 28, "labourwatch_pending has no implicit padding");
_Static_assert(offsetof(labourwatch_raises, pending) == 40960, "labourwatch_raises has no implicit padding");
_Static_assert(offsetof(labourwatch_raises, n_raised) == 41984, "labourwatch_raises has no implicit padding");
_Static_assert(sizeof(labourwatch_raises) == LABOURWATCH_RAISES_BYTES, "the raise book is 42,008 bytes");
_Static_assert(sizeof(labourwatch_state) == sizeof(labourwatch_raises), "one selector, one state");
_Static_assert(NOTIFY_SUBJECT_BYTES == STAFF_ID_BYTES, "a refusal carries the whole subject");
_Static_assert(LABOURWATCH_RAISED_CAP == NOTIFY_CAP, "Front holds no more notifications than the book");

typedef struct labourwatch_world {
    const labourwatch_raises *raises;
    const contracts_book *contracts;
    const shifts_roster *roster;
    const venue_calendar_calendar *calendar;
    const venue_money_money *money;
} labourwatch_world;

enum {
    LABOURWATCH_BIND_EVENT_SET = 3,
    LABOURWATCH_BIND_EVENT_REMOVED = 4,
    LABOURWATCH_BIND_EVENT_SERIES_SET = 5
};

extern const ev_module labourwatch_module;
extern const clockwake_probe labourwatch_clock_probe;
clockwake_need labourwatch_need(const labourwatch_world *world, int64_t time_us);
clockwake_need labourwatch_need_view(const ev_view *view, int64_t time_us);

bool labourwatch_labour_kind(uint16_t kind);
bool labourwatch_subject_fits(uint16_t kind, const uint8_t subject[NOTIFY_SUBJECT_BYTES]);
uint32_t labourwatch_raised_count(const labourwatch_raises *raises);
bool labourwatch_raised(const labourwatch_raises *raises, uint16_t kind, const uint8_t subject[NOTIFY_SUBJECT_BYTES]);
bool labourwatch_waiting(const labourwatch_raises *raises, uint16_t kind, const uint8_t subject[NOTIFY_SUBJECT_BYTES]);
void labourwatch_finding_subject(const contracts_finding *finding, uint8_t subject[NOTIFY_SUBJECT_BYTES]);
void labourwatch_day_subject(int32_t day, uint8_t subject[NOTIFY_SUBJECT_BYTES]);

#endif
