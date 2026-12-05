#ifndef SYSTEMS_OUTSIDE_ICASH_ICASH_REQUEST_TESTS_ICASH_REQUEST_FUZZ_INPUT_H
#define SYSTEMS_OUTSIDE_ICASH_ICASH_REQUEST_TESTS_ICASH_REQUEST_FUZZ_INPUT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/outside/icash/icash_request/tests/icash_request_bench.h"

enum { FUZZ_FACT_BYTES = 256 };

typedef struct {
    const uint8_t *data;
    size_t size;
    size_t place;
} fuzz_input;

typedef struct {
    uint16_t kind;
    uint32_t length;
    _Alignas(8) unsigned char payload[FUZZ_FACT_BYTES];
} fuzz_record;

uint8_t fuzz_byte(fuzz_input *input);
uint32_t fuzz_u32(fuzz_input *input);
int64_t fuzz_time(fuzz_input *input);
void fuzz_money_fact(fuzz_input *input, fuzz_record *record);
void fuzz_session_record(fuzz_input *input, fuzz_record *record);
outcall_go fuzz_go(fuzz_input *input, bool kit);
void fuzz_raw_session(fuzz_input *input, icash_request_session *session);

#endif
