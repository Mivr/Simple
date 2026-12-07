#ifndef SYSTEMS_VENUE_CALENDAR_CAL_TESTS_CAL_FUZZ_H
#define SYSTEMS_VENUE_CALENDAR_CAL_TESTS_CAL_FUZZ_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/calendar/cal/tests/cal_bench.h"

enum { FUZZ_SEED_BYTES = 16, FUZZ_PAYLOAD_CAP = 256, FUZZ_KINDS = 19 };

typedef struct fuzz_record {
    uint16_t kind;
    uint32_t fixed_bytes;
    uint32_t tail_bytes;
} fuzz_record;

extern _Alignas(8) unsigned char cal_fuzz_payload[FUZZ_PAYLOAD_CAP];

uint16_t fuzz_kind_of(uint8_t selector, bool input);
fuzz_record fuzz_build(uint16_t kind, const uint8_t *seed);
int64_t cal_fuzz_time(uint8_t selector);

#endif
