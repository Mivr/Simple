#ifndef SYSTEMS_VENUE_PEOPLE_PEOPLE_TESTS_PEOPLE_DIRECT_H
#define SYSTEMS_VENUE_PEOPLE_PEOPLE_TESTS_PEOPLE_DIRECT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/people/people/people.h"
#include "systems/venue/shared/venue_people/venue_people.h"

enum { DIRECT_RECORDS = 8, DIRECT_RECORD_BYTES = 512 };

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
    const venue_people_people *people;
    const people_seed *seed;
} direct_call;

void people_direct_run(const direct_call *call, direct_sink *sink);

#endif
