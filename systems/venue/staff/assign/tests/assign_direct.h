#ifndef SYSTEMS_VENUE_STAFF_ASSIGN_TESTS_ASSIGN_DIRECT_H
#define SYSTEMS_VENUE_STAFF_ASSIGN_TESTS_ASSIGN_DIRECT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/shared/venue_calendar/venue_calendar.h"
#include "systems/venue/shared/venue_people/venue_people.h"
#include "systems/venue/staff/shifts/shifts.h"

enum { DIRECT_RECORDS = 8, DIRECT_RECORD_BYTES = 256 };

typedef struct direct_sink {
    uint16_t kinds[DIRECT_RECORDS];
    uint32_t lengths[DIRECT_RECORDS];
    unsigned char bytes[DIRECT_RECORDS][DIRECT_RECORD_BYTES];
    uint32_t reserves;
    uint32_t commits;
} direct_sink;

typedef struct direct_world {
    const shifts_roster *roster;
    const venue_calendar_calendar *calendar;
    const venue_people_people *people;
} direct_world;

typedef struct direct_call {
    uint16_t kind;
    const void *payload;
    uint32_t payload_bytes;
    const unsigned char *tail;
    uint32_t tail_bytes;
    direct_world world;
} direct_call;

void direct_run(const direct_call *call, direct_sink *sink);

#endif
