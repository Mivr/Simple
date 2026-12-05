#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "lib/mod/mcpserve/tests/mcpserve_pair.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { KIT_EVERY = 0xF0 };

static int16_t opened_front = -1;
static int16_t opened_table = -1;

static void require(bool holds) {
    if (!holds) abort();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    pair_state state;
    if (size < PAIR_CHOICES) return 0;
    state = pair_state_of(data);
    if (state.front != opened_front || state.table != opened_table) {
        require(pair_open(state.front, state.table));
        opened_front = state.front;
        opened_table = state.table;
    }
    require(pair_direct_exactly_one(&state));
    if ((data[PAIR_CHOICES - 1] & KIT_EVERY) == 0u) require(pair_exactly_one(&state));
    return 0;
}
