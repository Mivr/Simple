#ifndef LIB_RT_EVHOST_TESTS_WIDE_H
#define LIB_RT_EVHOST_TESTS_WIDE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"

enum { VENUE = 0, LOBBY = 1 };

enum {
    HALL_TICK = EV_SCOPE_KINDS + 0,
    HALL_BULK = EV_SCOPE_KINDS + 1,
    HALL_NOTE = EV_SCOPE_KINDS + 2,
    HALL_CALL = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 0,
    DOOR_TICK = EV_SCOPE_KINDS + 0,
    DOOR_CALL = EV_SCOPE_KINDS + 1
};

enum {
    WIDE_STEP_BYTES = 65536,
    BULK_TAIL_MAX = 40000,
    HALL_INBOX_BYTES = 81920,
    HALL_INBOX_INPUTS = 8,
    DOOR_INBOX_BYTES = 1024,
    DOOR_INBOX_INPUTS = 8,
    TICK_RESERVATION = 192,
    BULK_RESERVATION = 40200,
    CALL_RESERVATION = 208,
    STARTED_RESERVATION = 136,
    NOTE_RECORD_BYTES = 56,
    TICK_STEP_BYTES = 112,
    CALL_STEP_BYTES = 128
};

typedef struct wide_bulk {
    uint64_t value;
    uint16_t act;
    uint16_t tail_bytes;
    uint32_t reserved;
} wide_bulk;

typedef struct wide_note {
    uint64_t value;
} wide_note;

typedef struct hall_count {
    uint64_t ticks;
    uint64_t bulks;
    uint64_t calls;
    uint64_t notes;
    uint64_t starts;
} hall_count;

typedef struct door_count {
    uint64_t ticks;
    uint64_t calls;
    uint64_t starts;
} door_count;

extern const ev_application wide_application;

hall_count *wide_hall_state(void);
door_count *wide_door_state(void);
void wide_reset(void);

#endif
