#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evplan/src/evplan_internal.h"

const evplan_system *evplan_system_row(const evplan *plan, uint16_t system) {
    if (plan == NULL || system >= plan->system_count || system >= EV_MAX_SYSTEMS) return NULL;
    return &plan->systems[system];
}

evplan_kind *evplan_kind_row(const evplan *plan, uint16_t system, uint16_t kind) {
    const evplan_system *layout = evplan_system_row(plan, system);
    uint32_t scope = kind / EV_SCOPE_KINDS;
    uint32_t index = kind % EV_SCOPE_KINDS;
    uint64_t row;
    if (layout == NULL || scope >= EV_SCOPE_COUNT || index >= layout->scope_entries[scope]) return NULL;
    row = (uint64_t)layout->first_kind[scope] + index;
    if (plan->tables.kinds == NULL || row >= plan->tables.kind_cap) return NULL;
    return &plan->tables.kinds[row];
}

evplan_instance *evplan_instance_row(const evplan *plan, uint16_t system, uint16_t number) {
    const evplan_system *layout = evplan_system_row(plan, system);
    uint64_t row;
    if (layout == NULL || number >= layout->instance_count) return NULL;
    row = (uint64_t)layout->first_instance + number;
    if (plan->tables.instances == NULL || row >= plan->tables.instance_cap) return NULL;
    return &plan->tables.instances[row];
}

uint32_t evplan_system_rows(const evplan_system *system) {
    uint32_t rows = 0;
    for (uint16_t scope = 0; scope < EV_SCOPE_COUNT; scope++) rows += system->scope_entries[scope];
    return rows;
}

uint16_t evplan_kind_at_row(const evplan_system *system, uint32_t row) {
    for (uint16_t scope = 0; scope < EV_SCOPE_COUNT; scope++) {
        uint32_t first = system->first_kind[scope];
        if (row >= first && row - first < system->scope_entries[scope]) {
            return (uint16_t)(scope * EV_SCOPE_KINDS + (row - first));
        }
    }
    return EV_NO_KIND;
}

uint32_t evplan_refs_used(const evplan *plan) {
    for (uint16_t system = plan->system_count; system > 0; system--) {
        const evplan_system *layout = evplan_system_row(plan, (uint16_t)(system - 1u));
        uint32_t rows = layout == NULL ? 0 : evplan_system_rows(layout);
        uint64_t last = rows == 0 ? 0 : (uint64_t)layout->first_kind[0] + rows - 1u;
        if (rows == 0 || plan->tables.kinds == NULL || last >= plan->tables.kind_cap) continue;
        return plan->tables.kinds[last].targets + plan->tables.kinds[last].target_count;
    }
    return 0;
}

evplan_call evplan_call_at(const evplan *plan, uint16_t system, uint32_t ref) {
    evplan_call call = {NULL, NULL};
    const evplan_ref *row;
    const ev_module *module;
    if (plan->tables.refs == NULL || ref >= plan->tables.ref_cap) return call;
    row = &plan->tables.refs[ref];
    call.instance = evplan_instance_row(plan, system, row->instance);
    module = call.instance == NULL ? NULL : call.instance->module;
    if (module == NULL || row->row >= evplan_listed(module->handlers, module->handler_count, EV_MAX_HANDLERS)) {
        return call;
    }
    call.handler = &module->handlers[row->row];
    return call;
}

uint64_t evplan_add(uint64_t left, uint64_t right) {
    if (left > UINT64_MAX - right) return UINT64_MAX;
    return left + right;
}

uint64_t evplan_times(uint64_t count, uint64_t bytes) {
    if (bytes != 0 && count > UINT64_MAX / bytes) return UINT64_MAX;
    return count * bytes;
}

uint64_t evplan_record_bytes(const ev_entry *entry) {
    uint64_t payload;
    if (entry == NULL) return UINT64_MAX;
    payload = (uint64_t)entry->fixed_bytes + entry->tail_max_bytes;
    return EV_RECORD_EVENT_OVERHEAD + ((payload + (EV_ALIGN - 1u)) / EV_ALIGN) * EV_ALIGN;
}
