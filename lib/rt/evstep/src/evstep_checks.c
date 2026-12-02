#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evcat/evcat.h"
#include "lib/rt/evstep/src/evstep_internal.h"

static bool aligned(const void *pointer) {
    return (uintptr_t)pointer % EV_ALIGN == 0;
}

static uint32_t largest_scratch(const evplan *plan, uint16_t system) {
    uint16_t count = evplan_instance_count(plan, system);
    uint32_t largest = 0;
    for (uint16_t number = 0; number < count; number++) {
        const evplan_instance *instance = evplan_instance_at(plan, system, number);
        const ev_module *module = instance == NULL ? NULL : instance->module;
        if (module != NULL && module->scratch_bytes > largest) largest = module->scratch_bytes;
    }
    return largest;
}

bool evstep_engine_holds(const evstep_engine *engine, uint16_t system) {
    if (engine->plan == NULL || system >= evplan_system_count(engine->plan)) return false;
    if (engine->scratch == NULL && engine->scratch_bytes > 0) return false;
    if (!aligned(engine->scratch)) return false;
    return largest_scratch(engine->plan, system) <= engine->scratch_bytes;
}

bool evstep_area_holds(const evstep_area *area) {
    if (area->bytes == NULL || !aligned(area->bytes)) return false;
    return area->used % EV_ALIGN == 0 && area->used <= area->cap;
}

bool evstep_outside(const evstep_area *area, const unsigned char *payload, uint32_t len) {
    uint64_t first = (uint64_t)(uintptr_t)payload;
    uint64_t area_first = (uint64_t)(uintptr_t)area->bytes;
    if (payload == NULL) return true;
    return first + len <= area_first || first >= area_first + area->cap;
}

bool evstep_seq_holds(uint64_t seq) {
    return seq <= UINT64_MAX - EVSTEP_SEQ_HEADROOM;
}

bool evstep_valid(const ev_entry *entry, const unsigned char *payload, uint32_t len, bool stored) {
    if (evcat_layout(entry, payload, len) != EVCAT_VALID) return false;
    return stored || evcat_values(entry, payload, len) == EVCAT_VALID;
}
