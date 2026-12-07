#ifndef SYSTEMS_VENUE_STAFF_ASK_SHIFTS_TESTS_ASK_SHIFTS_FUZZ_H
#define SYSTEMS_VENUE_STAFF_ASK_SHIFTS_TESTS_ASK_SHIFTS_FUZZ_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/staff/ask_shifts/tests/ask_shifts_bench.h"
#include "systems/venue/staff/ask_shifts/tests/ask_shifts_model.h"

typedef struct fuzz_sending {
    const unsigned char *tail;
    uint32_t tail_bytes;
    uint8_t flags;
    uint8_t reserved[3];
} fuzz_sending;

typedef struct fuzz_delivered {
    uint32_t count;
    uint16_t kind;
    uint16_t reserved;
    const unsigned char *payload;
    uint32_t bytes;
    uint32_t spare;
} fuzz_delivered;

void ask_shifts_fuzz_require(bool holds);
void fuzz_prepare(const uint8_t *data);
shifts_reader fuzz_reader(void);
bool fuzz_deliver(const call_request *call, const fuzz_sending *send, fuzz_delivered *seen);

#endif
