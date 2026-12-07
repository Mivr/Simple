#ifndef LIB_RT_EVTEST_TESTS_CHAIN_H
#define LIB_RT_EVTEST_TESTS_CHAIN_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evstep/evstep.h"
#include "lib/rt/evtest/evtest.h"

enum {
    CHAIN_AREA_BYTES = 4096,
    CHAIN_SCRATCH_BYTES = 64,
    CHAIN_STEP_BYTES = 1024,
    CHAIN_JOURNAL_BYTES = 8192,
    CHAIN_LOG_LINES = 12,
    CHAIN_BLOB_BYTES = 16,
    CHAIN_COPIES = 2,
    CHAIN_HIGH_FROM = 3,
    CHAIN_TRAP_FROM = 3,
    CHAIN_STRAY_REACH = 64,
    CHAIN_TIME = 5000
};

enum { CHAIN_GO = EV_SCOPE_KINDS, CHAIN_PING, CHAIN_HOP1, CHAIN_HOP2, CHAIN_HOP3, CHAIN_LOOK, CHAIN_MORE, CHAIN_SEEN };

enum {
    CHAIN_ACT_HOP = 0,
    CHAIN_ACT_QUIET,
    CHAIN_ACT_UNDECLARED,
    CHAIN_ACT_TOO_MANY,
    CHAIN_ACT_STRAY,
    CHAIN_ACT_WRITE_STATE,
    CHAIN_ACT_HIGH = CHAIN_ACT_WRITE_STATE
};

enum { CHAIN_LEFT = 1, CHAIN_RIGHT = 2, CHAIN_RELAY = 4, CHAIN_BOOK = 8, CHAIN_EYE = 16, CHAIN_ALL = 31, CHAIN_WAKE = 32 };

enum { CHAIN_WAKE_TRAP = 5 };

enum { CHAIN_INSTANCE_LEFT = 0, CHAIN_INSTANCE_RIGHT, CHAIN_INSTANCE_RELAY, CHAIN_INSTANCE_BOOK, CHAIN_INSTANCE_EYE };

typedef struct chain_go {
    uint16_t act;
    uint16_t arg;
    uint32_t reserved;
} chain_go;

typedef struct chain_hop {
    uint32_t from;
    uint32_t depth;
} chain_hop;

enum { CHAIN_UNSET_BYTES = 99, CHAIN_LOOK_HASHES = 3, CHAIN_LOOK_TAIL_MAX = CHAIN_LOOK_HASHES * EV_BLOB_HASH_BYTES };

typedef struct chain_look {
    uint8_t hash[EV_BLOB_HASH_BYTES];
    uint32_t tail_bytes;
    uint32_t chain;
} chain_look;

typedef struct chain_seen {
    uint32_t named_bytes;
    uint32_t other_bytes;
    uint32_t found;
    uint32_t last;
} chain_seen;

typedef struct chain_line {
    uint16_t kind;
    uint16_t from;
    uint32_t reserved;
    uint64_t seq;
    uint64_t cause;
} chain_line;

typedef struct chain_log {
    uint32_t count;
    uint32_t dropped;
    chain_line lines[CHAIN_LOG_LINES];
} chain_log;

typedef struct chain_tally {
    uint64_t folds;
    uint64_t weight;
    uint64_t refusals;
    uint64_t last_cause;
} chain_tally;

typedef struct chain_book_state {
    chain_log log;
    chain_tally tally;
} chain_book_state;

typedef struct chain_window {
    const unsigned char *blob;
    uint32_t blob_bytes;
} chain_window;

typedef struct chain_reads {
    const unsigned char *window[CHAIN_LOOK_HASHES];
    uint32_t bytes[CHAIN_LOOK_HASHES];
    const ev_view *view;
} chain_reads;

extern chain_reads chain_read;

extern const ev_entry chain_go_entry;
extern const ev_entry chain_ping_entry;
extern const ev_entry chain_hop1_entry;
extern const ev_entry chain_hop2_entry;
extern const ev_entry chain_hop3_entry;
extern const ev_entry chain_look_entry;
extern const ev_entry chain_more_entry;
extern const ev_entry chain_seen_entry;
extern const ev_catalog chain_catalog;
extern const ev_module chain_left_module;
extern const ev_module chain_right_module;
extern const ev_module chain_relay_module;
extern const ev_module chain_book_module;
extern const ev_module chain_eye_module;
extern const ev_module chain_wake_module;
extern const ev_kind_ref chain_inputs[];
extern const uint16_t chain_input_count;
extern const unsigned char chain_named_hash[EV_BLOB_HASH_BYTES];
extern const unsigned char chain_other_hash[EV_BLOB_HASH_BYTES];
extern chain_book_state chain_books[CHAIN_COPIES];

const ev_subsystem *chain_subsystem(uint32_t parts, uint32_t copy);
evtest_config chain_config(const char *module, uint32_t parts);
evtest_kit_config chain_extra(void);
bool chain_open(evtest_kit *kit, const char *module, uint32_t parts);
uint32_t chain_sum(const unsigned char *window, uint32_t bytes);
const unsigned char *chain_blob(void *context, const unsigned char *hash, uint32_t *bytes);
evtest_event chain_event(uint16_t kind, const void *payload, uint32_t len);
evtest_rc chain_step_go(evtest_kit *kit, uint16_t act, uint16_t arg);
evtest_rc chain_deliver_go(evtest_kit *kit, uint16_t act, uint16_t arg);
evtest_rc chain_fold_hop(evtest_kit *kit, uint16_t kind, uint32_t from, uint32_t depth);
const chain_log *chain_log_of(const evtest *bench);
const chain_tally *chain_tally_of(const evtest *bench);

bool chain_twin_open(uint32_t parts);
const evplan *chain_twin_plan(void);
bool chain_twin_fold_journal(const unsigned char *journal, uint32_t used);
bool chain_twin_same(const evtest *bench);
evstep_rc chain_twin_step(const evtest_event *event, uint64_t seq, evstep_result *result);

#endif
