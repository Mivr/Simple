#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evstep/src/evstep_internal.h"

static uint32_t mixed(uint32_t digest, uint32_t value) {
    uint32_t pair[2] = {digest, value};
    return rawfile_crc32c(pair, sizeof pair);
}

uint32_t evstep_states_digest(const evplan *plan, uint16_t system) {
    uint16_t count = evplan_instance_count(plan, system);
    uint32_t digest = 0;
    for (uint16_t number = 0; number < count; number++) {
        const evplan_instance *instance = evplan_instance_at(plan, system, number);
        const ev_module *module = instance == NULL ? NULL : instance->module;
        if (module == NULL || instance->state == NULL || module->state_bytes == 0) continue;
        digest = mixed(digest, rawfile_crc32c(instance->state, module->state_bytes));
    }
    return digest;
}
