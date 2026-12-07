#ifndef SYSTEMS_OUTSIDE_VIVA_VIVA_REQUEST_TESTS_VIVA_REQUEST_FUZZ_INPUT_H
#define SYSTEMS_OUTSIDE_VIVA_VIVA_REQUEST_TESTS_VIVA_REQUEST_FUZZ_INPUT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/outside/viva/viva_request/tests/viva_request_bench.h"

typedef struct fuzz_input {
    const uint8_t *data;
    size_t size;
    size_t place;
} fuzz_input;

uint8_t viva_request_fuzz_byte(fuzz_input *input);
uint16_t viva_request_fuzz_u16(fuzz_input *input);
uint64_t viva_request_fuzz_u64(fuzz_input *input);
int64_t fuzz_moment(fuzz_input *input, int64_t near);
viva_parse_config fuzz_config(fuzz_input *input);
viva_arg fuzz_arg(fuzz_input *input);
outcall_go fuzz_go(fuzz_input *input);
outcall_go fuzz_stored_go(fuzz_input *input);

#endif
