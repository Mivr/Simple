#ifndef SYSTEMS_VENUE_FEEDBACK_REQUESTS_TESTS_REQUESTS_DIRECT_H
#define SYSTEMS_VENUE_FEEDBACK_REQUESTS_TESTS_REQUESTS_DIRECT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/feedback/requests/requests.h"

enum { DIRECT_RECORDS = 8, DIRECT_RECORD_BYTES = 4400 };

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
    const requests_book *book;
    int64_t time_us;
} direct_call;

void requests_direct_run(const direct_call *call, direct_sink *sink);
void requests_direct_fold(requests_book *book, const direct_call *call);

#endif
