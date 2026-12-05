#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/money/invoices/invoices/tests/invoices_check.h"

enum { INPUTS = 3000, INPUT_BYTES = 512 };

static uint8_t input[INPUT_BYTES];

static uint32_t next_random(uint32_t *state) {
    *state = *state * 1103515245u + 12345u;
    return *state >> 8;
}

static void t_random_requests_match_the_model(ctest_t *test) {
    uint32_t state = 20790;
    for (uint32_t round = 0; round < INPUTS; round++) {
        size_t size = 16u + next_random(&state) % (INPUT_BYTES - 16u);
        for (size_t place = 0; place < size; place++) input[place] = (uint8_t)next_random(&state);
        CHECK_EQ_U64(test, invoices_check_input(input, size), 0);
    }
}

CTEST_SUITE("invoices_property",
    {"random_requests_match_the_model", t_random_requests_match_the_model})
