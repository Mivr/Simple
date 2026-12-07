#ifndef LIB_RT_EVHOST_TESTS_PAIR_H
#define LIB_RT_EVHOST_TESTS_PAIR_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"

enum { FRONT = 0, BACK = 1, AUDIT = 2 };

enum {
    PAIR_SUBSYSTEM_BASE = EV_SCOPE_KINDS,
    PAIR_FOREIGN_BASE = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS,
    DESK_ASK = PAIR_SUBSYSTEM_BASE + 0,
    DESK_REPLY = PAIR_SUBSYSTEM_BASE + 1,
    DESK_EFFECT = PAIR_SUBSYSTEM_BASE + 2,
    DESK_ORDER = PAIR_SUBSYSTEM_BASE + 3,
    FRONT_DONE = PAIR_FOREIGN_BASE + 0,
    WORK_JOB = PAIR_SUBSYSTEM_BASE + 0,
    WORK_DONE = PAIR_SUBSYSTEM_BASE + 1,
    BACK_ORDER = PAIR_FOREIGN_BASE + 0,
    LOG_MARK = PAIR_SUBSYSTEM_BASE + 0,
    AUDIT_ORDER = PAIR_FOREIGN_BASE + 0
};

enum {
    ACT_REPLY = 0,
    ACT_ORDER = 1,
    ACT_EFFECT = 2,
    ACT_REFUSE = 3,
    ACT_STRAY = 4,
    ACT_BLOB = 5,
    ACT_QUIET = 6,
    ACT_HIGH = 15,
    ASK_TAIL_MAX = 64,
    REFUSED_VALUE = 999,
    PAIR_STEP_BYTES = 1024,
    ROOMY_STEP_BYTES = 65500,
    HUGE_STEP_BYTES = 70000,
    TINY_STEP_BYTES = 64,
    FRONT_INBOX_BYTES = 1024,
    FRONT_INBOX_INPUTS = 8,
    BACK_INBOX_BYTES = 512,
    BACK_INBOX_INPUTS = 4,
    DEMO_INBOX_INPUTS = 64,
    DEMO_INBOX_BYTES = 4096,
    CLERK_SCRATCH_BYTES = 16,
    CHEAT_NONE = 0,
    CHEAT_WRITE = 1,
    CHEAT_RESEAL = 2,
    CHEAT_STATE = 3,
    STATE_FLIP = 0x01
};

typedef struct desk_ask {
    uint64_t value;
    uint16_t act;
    uint16_t tail_bytes;
    uint32_t reserved;
} desk_ask;

typedef struct pair_note {
    uint64_t value;
} pair_note;

typedef struct desk_tally {
    uint64_t asks;
    uint64_t ask_sum;
    uint64_t dones;
    uint64_t done_sum;
    uint64_t starts;
    uint64_t refusals;
} desk_tally;

typedef struct work_sum {
    uint64_t orders;
    uint64_t order_sum;
    uint64_t jobs;
    uint64_t job_sum;
    uint64_t starts;
    uint64_t refusals;
} work_sum;

typedef struct audit_seen {
    uint64_t orders;
    uint64_t order_sum;
} audit_seen;

typedef struct pair_knobs {
    bool started_reply;
    bool started_refuse;
    uint16_t started_cheat;
    uint16_t stray_cheat;
    unsigned char *state_target;
    const unsigned char *last_record;
    uint32_t last_size;
} pair_knobs;

extern pair_knobs pair_knob;

extern const ev_entry evhost_desk_ask_entry;
extern const ev_entry desk_reply_entry;
extern const ev_entry desk_effect_entry;
extern const ev_entry desk_order_entry;
extern const ev_entry work_job_entry;
extern const ev_entry work_done_entry;
extern const ev_entry log_mark_entry;

extern const ev_catalog front_desk_catalog;
extern const ev_catalog front_forked_catalog;
extern const ev_catalog front_foreign_catalog;
extern const ev_catalog back_work_catalog;
extern const ev_catalog back_foreign_catalog;
extern const ev_catalog audit_log_catalog;
extern const ev_catalog audit_foreign_catalog;

extern const ev_module desk_clerk_module;
extern const ev_module work_doer_module;
extern const ev_module log_keeper_module;

extern const ev_application pair_application;
extern const ev_application pair_narrow_application;
extern const ev_application pair_roomy_application;
extern const ev_application pair_huge_application;
extern const ev_application pair_tiny_application;
extern const ev_application pair_renamed_application;
extern const ev_application pair_forked_application;
extern const ev_application pair_demo_application;
extern const ev_application trio_backfill_application;
extern const ev_application trio_late_application;

desk_tally *pair_front_state(void);
work_sum *pair_back_state(void);
audit_seen *pair_audit_state(void);
void pair_reset(void);

#endif
