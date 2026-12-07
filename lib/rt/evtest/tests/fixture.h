#ifndef LIB_RT_EVTEST_TESTS_FIXTURE_H
#define LIB_RT_EVTEST_TESTS_FIXTURE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evtest/evtest.h"

enum {
    FIXTURE_AREA_BYTES = 4096,
    FIXTURE_SCRATCH_BYTES = 64,
    FIXTURE_COUNTERS = 64,
    FIXTURE_LIMIT = 1000,
    FIXTURE_NOTE_MAX = 16,
    FIXTURE_ROGUE_SCRATCH = 32,
    FIXTURE_CLOCK_START = 7,
    FIXTURE_WIDE_ROWS = 64,
    FIXTURE_STRAY_REACH = 256
};

enum {
    COUNTS_ADD = EV_SCOPE_KINDS,
    COUNTS_ADDED,
    COUNTS_REFUSED,
    COUNTS_NOTE,
    COUNTS_POKE,
    FIXTURE_SIGNAL = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS
};

enum { REFUSED_UNKNOWN = 1, REFUSED_FULL = 2 };

enum {
    POKE_NONE = 0,
    POKE_THREE,
    POKE_UNDECLARED,
    POKE_BAD_VALUE,
    POKE_TOUCH_STATE,
    POKE_OPEN,
    POKE_STRAY,
    POKE_SCRATCH,
    POKE_HIGH = POKE_SCRATCH
};

typedef struct counts_add {
    uint32_t ticket;
    uint32_t counter;
    int32_t amount;
    uint32_t reserved;
} counts_add;

typedef struct counts_added {
    uint32_t ticket;
    uint32_t counter;
    int64_t total;
} counts_added;

typedef struct counts_refused {
    uint32_t ticket;
    uint32_t counter;
    uint32_t reason;
    uint32_t reserved;
} counts_refused;

typedef struct counts_note {
    uint32_t serial;
    uint16_t text_bytes;
    uint16_t reserved;
} counts_note;

typedef struct counts_poke {
    uint16_t act;
    uint16_t arg;
    uint32_t reserved;
} counts_poke;

typedef struct fixture_signal {
    uint64_t value;
} fixture_signal;

typedef struct counts_totals {
    int64_t total[FIXTURE_COUNTERS];
    uint64_t last_seq;
    int64_t last_time;
    uint32_t changes;
    uint32_t reserved;
} counts_totals;

typedef struct fixture_clock_state {
    uint64_t starts;
} fixture_clock_state;

extern const ev_entry evtest_counts_add_entry;
extern const ev_entry evtest_counts_added_entry;
extern const ev_entry evtest_counts_refused_entry;
extern const ev_entry counts_note_entry;
extern const ev_entry counts_poke_entry;
extern const ev_entry fixture_signal_entry;
extern const ev_catalog fixture_counts_catalog;
extern const ev_catalog fixture_foreign_catalog;
extern const ev_module counts_counter_module;
extern const ev_module counts_rogue_module;
extern const ev_module fixture_clock_module;
extern const ev_module counts_loop_module;

extern counts_totals fixture_totals;
extern fixture_clock_state fixture_clock;
extern const ev_instance fixture_instances[];
extern const ev_instance fixture_shared[];
extern const ev_subsystem fixture_subsystem;
extern const ev_subsystem fixture_loop_subsystem;
extern const ev_instance fixture_overlap_shared[];

bool fixture_emit(ev_out *out, uint16_t kind, const void *fixed, uint32_t bytes);
evtest_config fixture_config(const char *module);

evtest_rc fixture_deliver_add(evtest *bench, uint32_t counter, int32_t amount);
evtest_rc fixture_fold_added(evtest *bench, uint32_t counter, int64_t total);
evtest_rc fixture_deliver_poke(evtest *bench, uint16_t act, uint16_t arg);
bool evtest_fixture_open(evtest *bench, const char *module);
const counts_totals *fixture_state(const evtest *bench);
bool fixture_area_zero_from(const evtest *bench, uint32_t offset);

typedef struct fixture_wide_shape {
    uint16_t entries;
    bool extra_fold;
} fixture_wide_shape;

const ev_subsystem *fixture_wide(const fixture_wide_shape *shape);
const ev_catalog *fixture_wide_catalog(void);
const ev_subsystem *fixture_crowd(uint16_t instances);
const ev_instance *fixture_crowd_shared(void);

#endif
