#include <stddef.h>
#include <stdint.h>

#include "apps/demo/app/demo_group.h"
#include "lib/rt/evhost/tests/group_fuzz.h"

enum { LOOP_RUN_STEPS = 64 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    group_fuzz_one(SERVED_GROUP_STEPS, LOOP_RUN_STEPS, data, size);
    return 0;
}
