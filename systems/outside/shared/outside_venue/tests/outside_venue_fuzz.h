#ifndef SYSTEMS_OUTSIDE_SHARED_OUTSIDE_VENUE_TESTS_OUTSIDE_VENUE_FUZZ_H
#define SYSTEMS_OUTSIDE_SHARED_OUTSIDE_VENUE_TESTS_OUTSIDE_VENUE_FUZZ_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/outside/shared/outside_venue/tests/outside_venue_bench.h"
#include "systems/outside/shared/outside_venue/tests/outside_venue_model.h"

typedef struct fuzz_record {
    uint16_t kind;
    uint32_t length;
} fuzz_record;

typedef struct fuzz_model {
    outside_venue_calendar calendar;
    model_book book;
} fuzz_model;

int64_t fuzz_extreme(uint8_t selector);
fuzz_record outside_venue_fuzz_build(const uint8_t *record, bool direct, unsigned char *payload);
void outside_venue_fuzz_require(bool holds);
void outside_venue_fuzz_check_reads(const fuzz_model *model, const uint8_t *bytes);
void fuzz_check_state(const fuzz_model *model);

#endif
