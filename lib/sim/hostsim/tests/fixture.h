#ifndef LIB_SIM_HOSTSIM_TESTS_FIXTURE_H
#define LIB_SIM_HOSTSIM_TESTS_FIXTURE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "lib/mod/outcall/outcall.h"
#include "lib/mod/signin/catalog/signin_catalog.h"
#include "lib/sim/hostsim/hostsim.h"

enum {
    FIX_TICK = EV_SCOPE_KINDS + 0,
    FIX_LINE,
    FIX_PART,
    FIX_CLOSE,
    FIX_STORED,
    FIX_RECEIVED,
    FIX_REFUSED,
    FIX_CLOSED,
    FIX_SEND,
    FIX_ISSUER,
    FIX_WANTED,
    FIX_NOW,
    FIX_STATUS,
    FIX_FETCHED,
    FIX_WANT,
    FIX_GO,
    FIX_RESULT,
    FIX_DONE,
    FIX_REQUEST,
    FIX_ANSWERED
};

enum {
    FIX_FRONT = 0,
    FIX_STEP_BYTES = 1048576,
    FIX_INBOX_BYTES = 262144,
    FIX_INBOX_INPUTS = 4,
    FIX_MEMORY_BYTES = 8388608,
    FIX_SCRATCH_BYTES = 16384,
    FIX_BLOCK_BYTES = 512,
    FIX_GROUP_STEPS = 8,
    FIX_TABLE_KINDS = 64,
    FIX_TABLE_REFS = 128,
    FIX_TABLE_INSTANCES = 8,
    FIX_BINDINGS = 5
};

typedef struct fix_book {
    uint64_t received;
    uint64_t signed_in;
    uint64_t refused;
    uint64_t closed;
    uint64_t stored;
    uint64_t ticks;
    uint64_t seconds;
    uint64_t starts;
} fix_book;

typedef struct fix_desk {
    endpoints_state table;
    fix_book book;
} fix_desk;

extern hostsim fix_sim;
extern root_config fix_root;
extern root_binding fix_bindings[FIX_BINDINGS];
extern const ev_application fix_application;

bool fix_init(void);
bool fix_init_with(const hostsim_config *given);
int fix_start(void);
const fix_book *fix_book_of(void);
const signin_store *fix_keys(void);
const signin_pace *fix_pace(void);
const outcall_blobs *fix_blobs(void);
uint32_t fix_call(uint64_t at_ms, const char *token_name);
bool fix_answer_has(uint32_t client, const char *text);
uint32_t fix_kinds_in_file(uint16_t kind);
bool fix_replays_same(void);

#endif
