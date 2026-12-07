#ifndef SYSTEMS_VENUE_RESERVATIONS_RESV_CHANGE_TESTS_RESV_CHANGE_DIRECT_H
#define SYSTEMS_VENUE_RESERVATIONS_RESV_CHANGE_TESTS_RESV_CHANGE_DIRECT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/reservations/resv_change/tests/resv_change_bench.h"

enum { DIRECT_RECORDS = 8, DIRECT_RECORD_BYTES = 2048 };

typedef struct direct_sink {
    uint16_t kinds[DIRECT_RECORDS];
    uint32_t lengths[DIRECT_RECORDS];
    unsigned char bytes[DIRECT_RECORDS][DIRECT_RECORD_BYTES];
    uint32_t reserves;
    uint32_t commits;
} direct_sink;

typedef struct direct_call {
    uint16_t kind;
    const void *payload;
    uint32_t payload_bytes;
    const unsigned char *tail;
    uint32_t tail_bytes;
    int64_t time_us;
    bool without_state;
} direct_call;

void resv_change_direct_run(const direct_call *call, direct_sink *sink);

#endif
