#ifndef LIB_RT_EVTEST_TESTS_NEED_H
#define LIB_RT_EVTEST_TESTS_NEED_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evtest/evtest.h"

enum {
    NEED_AREA_BYTES = 4096,
    NEED_SCRATCH_BYTES = 64,
    NEED_STEP_BYTES = 1024,
    NEED_JOURNAL_BYTES = 8192,
    NEED_TIME = 5000,
    NEED_DATA_CAP = 3600,
    NEED_DATA_UNKNOWN = 60
};

enum { NEED_SET = EV_SCOPE_KINDS, NEED_WORK, NEED_TICK, NEED_WAKE, NEED_SEEN };

enum {
    NEED_MODE_RIGHT = 0,
    NEED_MODE_SET_AFTER_TWO,
    NEED_MODE_SET_TWICE,
    NEED_MODE_SET_ALWAYS,
    NEED_MODE_SET_SILENT,
    NEED_MODE_SET_FROM_ONE,
    NEED_MODE_TICK_PLUS_ONE,
    NEED_MODE_TICK_SILENT,
    NEED_MODE_TICK_FROZEN,
    NEED_MODE_TICK_FROM_ZERO,
    NEED_MODE_TICK_IDLE,
    NEED_MODE_TICK_ALWAYS,
    NEED_MODE_TICK_TWICE,
    NEED_MODE_TICK_WAKE_FIRST,
    NEED_MODE_START_SILENT,
    NEED_MODE_START_FROM_ONE,
    NEED_MODE_FOLD_MAX,
    NEED_MODE_FOLD_DROPS,
    NEED_MODE_TICK_HOLDS,
    NEED_MODE_SEEN_TWO,
    NEED_MODE_SEEN_SILENT
};

typedef struct need_state {
    uint32_t due_s;
    uint32_t wake_s;
    uint32_t owed;
    uint32_t data_time;
    uint32_t expired;
    uint32_t worked;
    uint32_t started;
    uint32_t spare;
} need_state;

typedef struct need_set {
    uint32_t due_s;
    uint32_t owed;
    uint32_t data_time;
    uint32_t refuse;
} need_set;

typedef struct need_work {
    uint32_t count;
    uint32_t reserved;
} need_work;

extern uint32_t need_mode;
extern need_state need_states[1];
extern const ev_entry need_set_entry;
extern const ev_entry need_work_entry;
extern const ev_entry need_seen_entry;
extern const ev_catalog need_catalog;
extern const ev_module need_module;
extern const ev_kind_ref need_inputs[];
extern const uint16_t need_input_count;
extern const evtest_need_config need_config;
extern const evtest_need_config need_cross_config;
extern const evtest_need_config need_two_config;

evtest_need need_of(const need_state *state, bool time_known);
void need_apply_set(need_state *state, const need_set *order);
void need_apply_tick(need_state *state, uint32_t missed);
bool need_open_with(evtest_kit *kit, const evtest_need_config *config);
bool need_open(evtest_kit *kit);
bool need_open_plain(evtest_kit *kit);
evtest_rc need_step_set(evtest_kit *kit, const need_set *order, int64_t time_us);
evtest_rc need_step_tick(evtest_kit *kit, uint32_t missed, uint32_t at_s);
evtest_rc need_step_start(evtest_kit *kit, uint64_t starts, int64_t time_us);
evtest_rc need_step_due(evtest_kit *kit, uint32_t due_s, uint32_t owed);
evtest_rc need_step_refused(evtest_kit *kit, uint32_t due_s);
evtest_rc need_step_seen(evtest_kit *kit);
const need_state *need_state_of(const evtest_kit *kit);
void need_preset(evtest_kit *kit, const need_state *state);

#endif
