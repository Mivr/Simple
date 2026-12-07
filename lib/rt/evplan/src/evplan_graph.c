#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evplan/src/evplan_internal.h"

typedef struct evplan_tally {
    uint64_t sum;
    uint32_t unresolved;
    uint32_t next;
} evplan_tally;

typedef struct evplan_range {
    uint32_t first;
    uint32_t rows;
} evplan_range;

static evplan_range range_of(const evplan *plan, uint16_t system) {
    const evplan_system *layout = &plan->systems[system];
    evplan_range range = {layout->first_kind[0], evplan_system_rows(layout)};
    if (range.first > plan->tables.kind_cap) range.first = plan->tables.kind_cap;
    if (range.rows > plan->tables.kind_cap - range.first) range.rows = plan->tables.kind_cap - range.first;
    return range;
}

static void tally_emit(const evplan *plan, const evplan_call *call, const ev_emit *emit, evplan_tally *tally) {
    uint16_t kind = evplan_emit_kind(call->instance->slots, emit->kind);
    const evplan_kind *target;
    if (kind == EV_NO_KIND) return;
    target = evplan_kind_row(plan, call->instance->system, kind);
    if (target == NULL) {
        tally->sum = UINT64_MAX;
        return;
    }
    if (target->pending != 0) {
        tally->unresolved++;
        tally->next = (uint32_t)(target - plan->tables.kinds);
        return;
    }
    tally->sum = evplan_add(tally->sum, evplan_times(emit->most, target->bound));
}

static evplan_tally tally_row(const evplan *plan, uint16_t system, const evplan_kind *row) {
    evplan_tally tally = {.sum = evplan_record_bytes(row->entry), .unresolved = 0, .next = 0};
    for (uint32_t index = 0; index < row->handler_count; index++) {
        evplan_call call = evplan_call_at(plan, system, row->handlers + index);
        uint16_t emits;
        if (call.handler == NULL) {
            tally.sum = UINT64_MAX;
            continue;
        }
        emits = evplan_listed(call.handler->emits, call.handler->emit_count, EV_MAX_EMITS);
        for (uint16_t emit = 0; emit < emits; emit++) tally_emit(plan, &call, &call.handler->emits[emit], &tally);
    }
    return tally;
}

static bool resolve_pass(const evplan *plan, uint16_t system, evplan_range range) {
    bool progress = false;
    for (uint32_t row = range.first; row - range.first < range.rows; row++) {
        evplan_kind *kind = &plan->tables.kinds[row];
        evplan_tally tally;
        if (kind->pending == 0) continue;
        tally = tally_row(plan, system, kind);
        kind->pending = tally.unresolved;
        if (tally.unresolved != 0) continue;
        kind->bound = tally.sum;
        progress = true;
    }
    return progress;
}

static uint32_t first_pending(const evplan *plan, evplan_range range) {
    for (uint32_t row = range.first; row - range.first < range.rows; row++) {
        if (plan->tables.kinds[row].pending != 0) return row;
    }
    return UINT32_MAX;
}

static void report_cycle(const evplan *plan, uint16_t system, uint32_t row, evwire_report *report) {
    evplan_range range = range_of(plan, system);
    evplan_fault fault;
    for (uint32_t step = 0; step < range.rows && row - range.first < range.rows; step++) {
        row = tally_row(plan, system, &plan->tables.kinds[row]).next;
    }
    evplan_fault_clear(&fault);
    fault.system = system;
    fault.kind = evplan_kind_at_row(&plan->systems[system], row);
    evplan_report(report, EVWIRE_CYCLE, &fault);
}

static bool resolve_system(const evplan *plan, uint16_t system, evwire_report *report) {
    evplan_range range = range_of(plan, system);
    uint32_t pending;
    uint32_t pass = 0;
    for (uint32_t row = range.first; row - range.first < range.rows; row++) {
        plan->tables.kinds[row].bound = 0;
        plan->tables.kinds[row].pending = 1;
    }
    while (pass <= range.rows && resolve_pass(plan, system, range)) pass++;
    pending = first_pending(plan, range);
    if (pending == UINT32_MAX) return true;
    report_cycle(plan, system, pending, report);
    return false;
}

bool evplan_resolve_bounds(const evplan *plan, evwire_report *report) {
    for (uint16_t system = 0; system < plan->system_count; system++) {
        if (!resolve_system(plan, system, report)) return false;
    }
    return true;
}
