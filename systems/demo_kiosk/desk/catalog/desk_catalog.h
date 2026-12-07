#ifndef SYSTEMS_DEMO_KIOSK_DESK_CATALOG_DESK_CATALOG_H
#define SYSTEMS_DEMO_KIOSK_DESK_CATALOG_DESK_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    DESK_SCOPE = 1,
    DESK_ASK = DESK_SCOPE * EV_SCOPE_KINDS + 0,
    DESK_WAITING = DESK_SCOPE * EV_SCOPE_KINDS + 1,
    DESK_ANSWER = DESK_SCOPE * EV_SCOPE_KINDS + 2,
    DESK_ROLL_PRESENT = DESK_SCOPE * EV_SCOPE_KINDS + 3
};

enum {
    DESK_REQUEST_MAX = 255,
    DESK_COUNTER_MAX = 1000,
    DESK_AMOUNT_LIMIT = 1000,
    DESK_LABEL_MAX = 32,
    DESK_ASK_BYTES = 16,
    DESK_WAITING_BYTES = 8,
    DESK_ANSWER_BYTES = 24
};

enum {
    DESK_OUTCOME_ADDED = 1,
    DESK_OUTCOME_FULL = 2,
    DESK_OUTCOME_UNKNOWN = 3,
    DESK_OUTCOME_REJECTED = 4,
    DESK_OUTCOME_DUPLICATE = 5,
    DESK_OUTCOME_OTHER = 6
};

typedef struct desk_ask {
    uint32_t request;
    uint32_t counter;
    int32_t amount;
    uint16_t label_bytes;
    uint8_t reserved[2];
} desk_ask;

typedef struct desk_waiting {
    uint32_t request;
    uint32_t reserved;
} desk_waiting;

typedef struct desk_answer {
    int64_t total;
    uint32_t counter;
    uint32_t request;
    uint16_t outcome;
    uint8_t reserved[6];
} desk_answer;

_Static_assert(sizeof(desk_ask) == DESK_ASK_BYTES, "desk.ask has a 16-byte fixed part");
_Static_assert(offsetof(desk_ask, reserved) == 14, "desk_ask has no implicit padding");
_Static_assert(sizeof(desk_waiting) == DESK_WAITING_BYTES, "desk.waiting is 8 bytes");
_Static_assert(sizeof(desk_answer) == DESK_ANSWER_BYTES, "desk.answer is 24 bytes");
_Static_assert(offsetof(desk_answer, reserved) == 18, "desk_answer has no implicit padding");

extern const ev_entry desk_ask_entry;
extern const ev_entry desk_waiting_entry;
extern const ev_entry desk_answer_entry;
extern const ev_catalog desk_catalog;

#endif
