#ifndef LIB_RT_EVSTEP_TESTS_FILL_H
#define LIB_RT_EVSTEP_TESTS_FILL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    PUMP_GO = EV_SCOPE_KINDS + 0,
    PUMP_OUT = EV_SCOPE_KINDS + 1,
    PUMP_QUIET = EV_SCOPE_KINDS + 2,
    PUMP_SPOIL = EV_SCOPE_KINDS + 3,
    FILL_NOTE = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 0,
    FILL_POST_NOTE = EV_SCOPE_KINDS + 0
};

enum {
    FILL_STEP_BYTES = 4096,
    FILL_POST_STEP_BYTES = 1024,
    GO_TAIL_MAX = 40,
    OUT_TAIL_MAX = 24,
    GO_OUT_MOST = 3,
    NOTE_OUT_MOST = 2,
    GO_BOUND = 368,
    NOTE_BOUND = 248,
    STARTED_BOUND = 144,
    REFUSAL_BOUND = 184,
    QUIET_BOUND = 56,
    SPOIL_BOUND = 56
};

typedef struct pump_order {
    uint64_t value;
    uint16_t act;
    uint16_t tail_bytes;
    uint32_t reserved;
} pump_order;

typedef struct pump_note {
    uint64_t value;
} pump_note;

typedef struct pump_tally {
    uint64_t gos;
    uint64_t outs;
    uint64_t notes;
    uint64_t quiet;
    uint64_t spoiled;
    uint64_t starts;
    uint64_t refusals;
} pump_tally;

typedef struct pump_count {
    uint64_t spare;
    pump_tally tally;
} pump_count;

extern const ev_application fill_application;

pump_count *fill_pump_state(void);

#endif
