#ifndef SYSTEMS_MONEY_SHARED_MONEY_VENUE_TESTS_MONEY_VENUE_FUZZ_H
#define SYSTEMS_MONEY_SHARED_MONEY_VENUE_TESTS_MONEY_VENUE_FUZZ_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/shared/money_venue/tests/money_venue_bench.h"
#include "systems/money/shared/money_venue/tests/money_venue_model.h"

typedef struct fuzz_record {
    uint16_t kind;
    uint32_t length;
} fuzz_record;

int64_t money_venue_fuzz_extreme(uint8_t selector);
fuzz_record money_venue_fuzz_build(const uint8_t *record, bool direct, unsigned char *payload);
void money_venue_fuzz_require(bool holds);
void money_venue_fuzz_check_reads(const money_venue_venue *model, const uint8_t *bytes);

#endif
