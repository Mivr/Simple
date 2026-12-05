#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evstep/src/evstep_internal.h"

typedef struct {
    const unsigned char *owned;
    uint32_t owned_bytes;
    uint64_t digest;
} states_walk;

uint32_t evstep_mix(uint32_t digest, uint32_t value) {
    uint32_t pair[2] = {digest, value};
    return rawfile_crc32c(pair, sizeof pair);
}

static uint64_t state_digest(const unsigned char *state, uint32_t bytes, const states_walk *walk) {
    uintptr_t first = (uintptr_t)state;
    uintptr_t owned = (uintptr_t)walk->owned;
    uint32_t before;
    uint32_t after;
    if (walk->owned == NULL || owned < first || owned - first >= bytes) return evstep_word_digest(state, bytes);
    before = (uint32_t)(owned - first);
    after = bytes - before < walk->owned_bytes ? bytes : before + walk->owned_bytes;
    return evstep_word_chain(evstep_word_digest(state, before), evstep_word_digest(state + after, bytes - after));
}

static void system_digest(const evplan *plan, uint16_t system, states_walk *walk) {
    uint16_t count = evplan_instance_count(plan, system);
    for (uint16_t number = 0; number < count; number++) {
        const evplan_instance *instance = evplan_instance_at(plan, system, number);
        const ev_module *module = instance == NULL ? NULL : instance->module;
        if (module == NULL || instance->state == NULL || module->state_bytes == 0) continue;
        walk->digest = evstep_word_chain(walk->digest, state_digest(instance->state, module->state_bytes, walk));
    }
}

uint64_t evstep_states_digest(const evplan *plan, const unsigned char *owned, uint32_t owned_bytes) {
    uint16_t systems = evplan_system_count(plan);
    states_walk walk = {.owned = owned, .owned_bytes = owned_bytes, .digest = 0};
    for (uint16_t system = 0; system < systems; system++) system_digest(plan, system, &walk);
    return walk.digest;
}
