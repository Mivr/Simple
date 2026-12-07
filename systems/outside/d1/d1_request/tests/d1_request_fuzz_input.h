#ifndef SYSTEMS_OUTSIDE_D1_D1_REQUEST_TESTS_D1_REQUEST_FUZZ_INPUT_H
#define SYSTEMS_OUTSIDE_D1_D1_REQUEST_TESTS_D1_REQUEST_FUZZ_INPUT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/outside/d1/d1_request/tests/d1_request_bench.h"

typedef struct fuzz_input {
    const uint8_t *data;
    size_t size;
    size_t place;
} fuzz_input;

typedef struct fuzz_fold {
    uint16_t kind;
    bool raw_texts;
    int64_t time_us;
    reservations_requested request;
    reservations_core core;
    reservations_outcome outcome;
    core_str_t texts[BENCH_TEXT_FIELDS];
} fuzz_fold;

void fuzz_input_init(void);
uint8_t d1_request_fuzz_byte(fuzz_input *input);
uint16_t fuzz_u16(fuzz_input *input);
const uint8_t *d1_request_fuzz_id(uint8_t pick);
int64_t d1_request_fuzz_time(uint8_t pick);
void fuzz_read_fold(fuzz_input *input, fuzz_fold *fold);
uint32_t fuzz_fold_payload(const fuzz_fold *fold, unsigned char *room, uint32_t cap);

#endif
