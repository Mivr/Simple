#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evtest/src/evtest_kit_internal.h"

static const uint64_t hash_seed = 0xcbf29ce484222325ull;
static const uint64_t hash_prime = 0x100000001b3ull;

typedef struct need_place {
    const unsigned char *state;
    uint32_t bytes;
    uint32_t wake_at;
} need_place;

static bool within(const unsigned char *state, uint32_t bytes, const unsigned char *place, uint32_t size) {
    if (place < state || (uintptr_t)(place - state) > bytes) return false;
    return size <= bytes - (uint32_t)(place - state);
}

static const evplan_instance *instance_of(const evtest *bench) {
    const evplan_instance *instance;
    if (bench->need.need == NULL || bench->need.wake_selector == NULL || bench->instance == EVPLAN_NONE) return NULL;
    instance = evplan_instance_at(&bench->plan, EVTEST_SYSTEM, bench->instance);
    if (instance == NULL || instance->state == NULL || instance->module == NULL) return NULL;
    return instance;
}

static const unsigned char *wake_place(const evtest *bench) {
    const unsigned char *place;
    uint32_t size = 0;
    uint16_t selector = evplan_selector_named(&bench->plan, EVTEST_SYSTEM, bench->need.wake_selector);
    if (selector == EVPLAN_NONE) return NULL;
    place = evtest_selector_place(bench, selector, &size);
    if (place == NULL || size < sizeof(uint32_t) || bench->need.wake_offset > size - sizeof(uint32_t)) return NULL;
    return place + bench->need.wake_offset;
}

static bool locate(const evtest *bench, need_place *where) {
    const evplan_instance *instance = instance_of(bench);
    const unsigned char *place = instance == NULL ? NULL : wake_place(bench);
    if (place == NULL || !within(instance->state, instance->module->state_bytes, place, sizeof(uint32_t))) return false;
    *where = (need_place){.state = instance->state, .bytes = instance->module->state_bytes,
                          .wake_at = (uint32_t)(place - (const unsigned char *)instance->state)};
    return true;
}

static uint64_t hash_bytes(uint64_t hash, const unsigned char *bytes, uint32_t len) {
    for (uint32_t index = 0; index < len; index++) hash = (hash ^ bytes[index]) * hash_prime;
    return hash;
}

bool evtest_need_located(const evtest *bench) {
    need_place where;
    return locate(bench, &where);
}

uint64_t evtest_need_hash(const evtest *bench) {
    need_place where;
    uint64_t hash = hash_seed;
    uint32_t after;
    if (!locate(bench, &where)) return 0;
    after = where.wake_at + (uint32_t)sizeof(uint32_t);
    hash = hash_bytes(hash, where.state, where.wake_at);
    return hash_bytes(hash, where.state + after, where.bytes - after);
}

uint32_t evtest_need_pending(const evtest *bench) {
    need_place where;
    uint32_t pending = 0;
    if (!locate(bench, &where)) return 0;
    memcpy(&pending, where.state + where.wake_at, sizeof pending);
    return pending;
}
