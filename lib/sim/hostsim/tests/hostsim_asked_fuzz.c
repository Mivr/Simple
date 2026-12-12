#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "lib/sim/hostsim/tests/asked_steps.h"

enum { HEADER_BYTES = 2, STEPS_MOST = 48, OWED_MOST = 8, PERIOD_MOST = 20 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t steps;
    if (size < HEADER_BYTES) return 0;
    if (!asked_fuzz_open(data[0] % OWED_MOST, data[1] % PERIOD_MOST)) abort();
    steps = (size - HEADER_BYTES) / 2u;
    for (size_t index = 0; index < steps && index < STEPS_MOST; index++) {
        const uint8_t *pair = data + HEADER_BYTES + index * 2u;
        if (asked_fuzz_step(pair[0], pair[1])) continue;
        if (asked_counted.gaps > 0) abort();
        return 0;
    }
    return 0;
}
