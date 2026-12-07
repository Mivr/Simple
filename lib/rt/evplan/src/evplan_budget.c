#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evplan/src/evplan_internal.h"

static uint64_t routed_extra(const evplan_kind *row) {
    if (evplan_record_bytes(row->entry) > EV_RECORD_EVENT_OVERHEAD) return EVPLAN_RECEIVED_EXTRA;
    return EVPLAN_REFERENCE_BYTES - EV_RECORD_EVENT_OVERHEAD;
}

static uint64_t routed_bound(const evplan_kind *row) {
    if ((row->flags & EVPLAN_ROUTED_IN) == 0) return 0;
    return evplan_add(row->bound, routed_extra(row));
}

static uint64_t input_bound(const evplan_kind *row) {
    if ((row->flags & EVPLAN_INPUT) == 0) return 0;
    return row->bound;
}

static uint64_t refusal_bound(const evplan *plan, uint16_t system) {
    const evplan_kind *row = evplan_kind_row(plan, system, EV_KIND_STEP_REFUSED);
    uint64_t handled;
    if (row == NULL || row->handler_count == 0) return EVPLAN_ROUTED_REFUSAL;
    handled = evplan_add(row->bound, EVPLAN_RECEIVED_EXTRA);
    return handled > EVPLAN_ROUTED_REFUSAL ? handled : EVPLAN_ROUTED_REFUSAL;
}

static bool over(uint64_t bound, uint32_t step_bytes) {
    return evplan_add(bound, EV_STEP_REFUSAL_BYTES) > step_bytes;
}

static bool start_over(const evplan_kind *row, uint32_t step_bytes, uint64_t *bound) {
    *bound = input_bound(row);
    if ((row->flags & EVPLAN_INPUT) != 0 && over(*bound, step_bytes)) return true;
    *bound = routed_bound(row);
    return (row->flags & EVPLAN_ROUTED_IN) != 0 && over(*bound, step_bytes);
}

static bool refuse(evwire_report *report, evwire_finding finding, const evplan_fault *fault) {
    evplan_report(report, finding, fault);
    return false;
}

static bool system_budget(const evplan *plan, uint16_t system, evwire_report *report) {
    const evplan_system *layout = &plan->systems[system];
    uint32_t rows = evplan_system_rows(layout);
    evplan_fault fault;
    evplan_fault_clear(&fault);
    fault.system = system;
    fault.limit = layout->step_bytes;
    fault.kind = EV_KIND_STEP_REFUSED;
    fault.bytes = refusal_bound(plan, system);
    for (uint32_t row = layout->first_kind[0]; row - layout->first_kind[0] < rows && row < plan->tables.kind_cap; row++) {
        uint64_t bound;
        if (!start_over(&plan->tables.kinds[row], layout->step_bytes, &bound)) continue;
        fault.kind = evplan_kind_at_row(layout, row);
        fault.bytes = bound;
        return refuse(report, EVWIRE_STEP_BUDGET, &fault);
    }
    if (over(fault.bytes, layout->step_bytes)) return refuse(report, EVWIRE_STEP_BUDGET, &fault);
    return true;
}

bool evplan_check_budgets(const evplan *plan, evwire_report *report) {
    for (uint16_t system = 0; system < plan->system_count; system++) {
        if (!system_budget(plan, system, report)) return false;
    }
    return true;
}

static bool outside(uint64_t value, uint64_t low, uint64_t high, evplan_fault *fault) {
    if (value >= low && value <= high) return false;
    fault->bytes = value;
    fault->limit = value < low ? low : high;
    return true;
}

static bool inbox_wrong(const ev_system *decl, const evplan_system *layout, evplan_fault *fault) {
    uint64_t inputs = evplan_listed(decl->inputs, decl->input_count, EV_MAX_INPUTS);
    if (outside(decl->step_bytes, 1, EV_MAX_STEP_BYTES, fault)) return true;
    if (inputs == 0) {
        return outside(decl->inbox_bytes, 0, 0, fault) || outside(decl->inbox_inputs, 0, 0, fault);
    }
    if (outside(decl->inbox_bytes, layout->largest_input, EV_MAX_INBOX_BYTES, fault)) return true;
    return outside(decl->inbox_inputs, 1, EV_MAX_INBOX_INPUTS, fault);
}

bool evplan_check_inboxes(const evplan *plan, evwire_report *report) {
    evplan_fault fault;
    for (uint16_t system = 0; system < plan->system_count; system++) {
        const ev_system *decl = evplan_system_decl(plan->application, system);
        evplan_fault_clear(&fault);
        fault.system = system;
        if (decl != NULL && !inbox_wrong(decl, &plan->systems[system], &fault)) continue;
        return refuse(report, EVWIRE_INBOX, &fault);
    }
    return true;
}

uint64_t evplan_step_bound(const evplan *plan, uint16_t system, uint16_t kind, bool routed) {
    const evplan_kind *row;
    if (plan == NULL || !plan->built || evplan_system_row(plan, system) == NULL) return 0;
    if (routed && kind == EV_KIND_STEP_REFUSED) return refusal_bound(plan, system);
    row = evplan_kind_row(plan, system, kind);
    if (row == NULL) return 0;
    return routed ? routed_bound(row) : input_bound(row);
}
