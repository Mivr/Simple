#ifndef SYSTEMS_DEMO_TALLY_COUNTS_CATALOG_COUNTS_CATALOG_H
#define SYSTEMS_DEMO_TALLY_COUNTS_CATALOG_COUNTS_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    COUNTS_SCOPE = 1,
    COUNTS_ADD = COUNTS_SCOPE * EV_SCOPE_KINDS + 0,
    COUNTS_ADDED = COUNTS_SCOPE * EV_SCOPE_KINDS + 1,
    COUNTS_REFUSED = COUNTS_SCOPE * EV_SCOPE_KINDS + 2,
    COUNTS_ROLL_PRESENT = COUNTS_SCOPE * EV_SCOPE_KINDS + 3,
    COUNTS_ASK_ADD = COUNTS_SCOPE * EV_SCOPE_KINDS + 4,
    COUNTS_ASK_SHOW = COUNTS_SCOPE * EV_SCOPE_KINDS + 5,
    COUNTS_ANSWERED = COUNTS_SCOPE * EV_SCOPE_KINDS + 6,
    COUNTS_CLOCK_TICK = COUNTS_SCOPE * EV_SCOPE_KINDS + 7,
    COUNTS_CALL_ASKED = COUNTS_SCOPE * EV_SCOPE_KINDS + 8,
    COUNTS_CALL_REPLY = COUNTS_SCOPE * EV_SCOPE_KINDS + 9,
    COUNTS_DECLARE_ROW = COUNTS_SCOPE * EV_SCOPE_KINDS + 10,
    COUNTS_CALLER_ASK = COUNTS_SCOPE * EV_SCOPE_KINDS + 11,
    COUNTS_CALLER_KNOWN = COUNTS_SCOPE * EV_SCOPE_KINDS + 12,
    COUNTS_CALLER_REFUSED = COUNTS_SCOPE * EV_SCOPE_KINDS + 13,
    COUNTS_CLOCK_WAKE = COUNTS_SCOPE * EV_SCOPE_KINDS + 14
};

enum {
    COUNTS_COUNTERS = 64,
    COUNTS_COUNTER_MAX = 1000,
    COUNTS_LABEL_MAX = 32,
    COUNTS_AMOUNT_LIMIT = 1000,
    COUNTS_TOTAL_LIMIT = 5000,
    COUNTS_ADD_BYTES = 24,
    COUNTS_ADDED_BYTES = 24,
    COUNTS_REFUSED_BYTES = 16
};

enum {
    COUNTS_ASK_ADD_BYTES = 40,
    COUNTS_ASK_SHOW_BYTES = 40,
    COUNTS_ANSWERED_BYTES = 56,
    COUNTS_ANSWERED_TEXT_MAX = 4096,
    COUNTS_ANSWERED_RESERVED_BYTES = 5
};

enum {
    COUNTS_OUTCOME_ADDED = 1,
    COUNTS_OUTCOME_SHOWN = 2,
    COUNTS_OUTCOME_FULL = 3,
    COUNTS_OUTCOME_BAD_ARGUMENTS = 4,
    COUNTS_OUTCOME_BROKEN = 5
};

enum { COUNTS_REFUSED_FULL = 1, COUNTS_REFUSED_UNKNOWN = 2 };

typedef struct counts_add {
    uint64_t ticket;
    uint32_t counter;
    int32_t amount;
    uint16_t label_bytes;
    uint8_t reserved[6];
} counts_add;

typedef struct counts_added {
    uint64_t ticket;
    int64_t total;
    uint32_t counter;
    uint32_t reserved;
} counts_added;

typedef struct counts_refused {
    uint64_t ticket;
    uint32_t counter;
    uint16_t reason;
    uint16_t reserved;
} counts_refused;

typedef struct counts_ask_add {
    call_request call;
    uint32_t counter;
    int32_t amount;
} counts_ask_add;

typedef struct counts_ask_show {
    call_request call;
    uint32_t counter;
    uint32_t reserved;
} counts_ask_show;

typedef struct counts_answered {
    call_request call;
    int64_t total;
    uint32_t counter;
    int32_t amount;
    uint16_t text_bytes;
    uint8_t outcome;
    uint8_t reserved[COUNTS_ANSWERED_RESERVED_BYTES];
} counts_answered;

_Static_assert(sizeof(counts_add) == COUNTS_ADD_BYTES, "counts.add has a 24-byte fixed part");
_Static_assert(offsetof(counts_add, reserved) == 18, "counts_add has no implicit padding");
_Static_assert(sizeof(counts_added) == COUNTS_ADDED_BYTES, "counts.added is 24 bytes");
_Static_assert(sizeof(counts_refused) == COUNTS_REFUSED_BYTES, "counts.refused is 16 bytes");
_Static_assert(sizeof(counts_ask_add) == COUNTS_ASK_ADD_BYTES, "counts.ask_add is 40 bytes");
_Static_assert(offsetof(counts_ask_add, counter) == 32, "counts_ask_add.counter is at 32");
_Static_assert(offsetof(counts_ask_add, amount) == 36, "counts_ask_add.amount is at 36");
_Static_assert(sizeof(counts_ask_show) == COUNTS_ASK_SHOW_BYTES, "counts.ask_show is 40 bytes");
_Static_assert(offsetof(counts_ask_show, counter) == 32, "counts_ask_show.counter is at 32");
_Static_assert(offsetof(counts_ask_show, reserved) == 36, "counts_ask_show.reserved is at 36");
_Static_assert(sizeof(counts_answered) == COUNTS_ANSWERED_BYTES, "counts.answered is 56 bytes");
_Static_assert(offsetof(counts_answered, total) == 32, "counts_answered.total is at 32");
_Static_assert(offsetof(counts_answered, counter) == 40, "counts_answered.counter is at 40");
_Static_assert(offsetof(counts_answered, amount) == 44, "counts_answered.amount is at 44");
_Static_assert(offsetof(counts_answered, text_bytes) == 48, "counts_answered.text_bytes is at 48");
_Static_assert(offsetof(counts_answered, outcome) == 50, "counts_answered.outcome is at 50");
_Static_assert(offsetof(counts_answered, reserved) == 51, "counts_answered.reserved is at 51");

extern const ev_entry counts_add_entry;
extern const ev_entry counts_added_entry;
extern const ev_entry counts_refused_entry;
extern const ev_entry counts_ask_add_entry;
extern const ev_entry counts_ask_show_entry;
extern const ev_entry counts_answered_entry;
extern const ev_catalog counts_catalog;

#endif
