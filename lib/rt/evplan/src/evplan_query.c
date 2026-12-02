#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evplan/src/evplan_internal.h"

static bool usable(const evplan *plan) {
    return plan != NULL && plan->built;
}

uint16_t evplan_system_count(const evplan *plan) {
    return usable(plan) ? plan->system_count : 0;
}

const evplan_kind *evplan_kind_of(const evplan *plan, uint16_t system, uint16_t kind) {
    return usable(plan) ? evplan_kind_row(plan, system, kind) : NULL;
}

const evplan_ref *evplan_ref_at(const evplan *plan, uint32_t index) {
    if (!usable(plan) || index >= evplan_refs_used(plan) || index >= plan->tables.ref_cap) return NULL;
    return &plan->tables.refs[index];
}

uint16_t evplan_instance_count(const evplan *plan, uint16_t system) {
    const evplan_system *layout = usable(plan) ? evplan_system_row(plan, system) : NULL;
    return layout == NULL ? 0 : layout->instance_count;
}

evplan_instance *evplan_instance_at(const evplan *plan, uint16_t system, uint16_t number) {
    return usable(plan) ? evplan_instance_row(plan, system, number) : NULL;
}

uint32_t evplan_step_bytes(const evplan *plan, uint16_t system) {
    const evplan_system *layout = usable(plan) ? evplan_system_row(plan, system) : NULL;
    return layout == NULL ? 0 : layout->step_bytes;
}

uint32_t evplan_largest_input(const evplan *plan, uint16_t system) {
    const evplan_system *layout = usable(plan) ? evplan_system_row(plan, system) : NULL;
    return layout == NULL ? 0 : layout->largest_input;
}
