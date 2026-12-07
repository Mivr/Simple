#ifndef SYSTEMS_OUTSIDE_SHARED_OUTSIDE_MONEY_TESTS_OUTSIDE_MONEY_FUZZ_H
#define SYSTEMS_OUTSIDE_SHARED_OUTSIDE_MONEY_TESTS_OUTSIDE_MONEY_FUZZ_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/outside/shared/outside_money/tests/outside_money_bench.h"
#include "systems/outside/shared/outside_money/tests/outside_money_model.h"

enum { FUZZ_RECORD_BYTES = 8, FUZZ_PAYLOAD_BYTES = 128 };

typedef struct fuzz_record {
    uint16_t kind;
    uint32_t length;
} fuzz_record;

int64_t outside_money_fuzz_extreme(uint8_t selector);
fuzz_record outside_money_fuzz_build(const uint8_t *record, unsigned char *payload);
fuzz_record fuzz_build_money(uint16_t kind, const uint8_t *record, unsigned char *payload);
void fuzz_seat(outside_money_money *model, const uint8_t *header);
void outside_money_fuzz_require(bool holds);
void outside_money_fuzz_check_reads(const outside_money_money *state, const outside_money_money *model, const uint8_t *bytes);

#endif
