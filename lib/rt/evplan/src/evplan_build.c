#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evplan/src/evplan_internal.h"
#include "lib/rt/evreach/evreach.h"

static const char *const NAMES[] = {
    "ok",
    "argument",
    "memory",
    "wiring",
    "state-shared",
    "routed-without-reader",
    "route-without-source",
    "foreign-input-without-route",
};

static const char UNKNOWN_NAME[] = "unknown-result";

_Static_assert(sizeof NAMES / sizeof NAMES[0] == EVPLAN_FOREIGN_INPUT + 1, "one name per result");

const char *evplan_result_name(evplan_rc result) {
    if ((uint32_t)result > (uint32_t)EVPLAN_FOREIGN_INPUT) return UNKNOWN_NAME;
    return NAMES[result];
}

void evplan_fault_clear(evplan_fault *fault) {
    *fault = (evplan_fault){EVWIRE_NONE, EVWIRE_NONE, EVWIRE_NONE, EVWIRE_NONE, EVWIRE_NONE, 0, 0};
}

void evplan_report(evwire_report *report, evwire_finding finding, const evplan_fault *fault) {
    if (report == NULL) return;
    report->finding = finding;
    report->system = fault->system;
    report->subsystem = fault->subsystem;
    report->instance = fault->instance;
    report->kind = fault->kind;
    report->other = fault->other;
    report->bytes = fault->bytes;
    report->limit = fault->limit;
    report->catalog = (evcat_report){EVCAT_OK, EVCAT_NO_INDEX, EVCAT_NO_INDEX, false};
}

static bool aligned(const void *table) {
    return (uintptr_t)table % EV_ALIGN == 0;
}

static bool table_holds(const void *table, uint32_t cap) {
    if (table == NULL) return cap == 0;
    return aligned(table);
}

static bool args_hold(const evplan *plan, const evplan_args *args) {
    if (plan == NULL || args == NULL || args->application == NULL) return false;
    if (!table_holds(args->tables.kinds, args->tables.kind_cap)) return false;
    if (!table_holds(args->tables.refs, args->tables.ref_cap)) return false;
    return table_holds(args->tables.instances, args->tables.instance_cap);
}

static bool fits(const evplan_tables *tables, const evplan_counts *need) {
    return tables->kind_cap >= need->kinds && tables->ref_cap >= need->refs && tables->instance_cap >= need->instances;
}

static evplan_rc memory_and_wiring(const evplan_args *args, evwire_report *report) {
    evplan_counts need;
    evwire_args wiring = {.application = args->application, .mode = args->mode};
    bool counted = evplan_need(args->application, &need);
    if (counted && !fits(&args->tables, &need)) return EVPLAN_MEMORY;
    if (evreach_check(&wiring, report) != EVWIRE_OK) return EVPLAN_WIRING;
    return counted ? EVPLAN_OK : EVPLAN_ARG;
}

static void start_plan(evplan *plan, const evplan_args *args) {
    plan->application = args->application;
    plan->mode = args->mode;
    plan->tables = args->tables;
    plan->system_count = args->application->system_count;
    memset(plan->systems, 0, sizeof plan->systems);
}

static evplan_rc fill(evplan *plan) {
    evplan_work work = {.plan = plan, .placing = false, .broken = false};
    evplan_fill_kinds(&work);
    if (!work.broken) evplan_fill_instances(&work);
    if (!work.broken) evplan_fill_flags(&work);
    if (!work.broken) evplan_fill_refs(&work);
    return work.broken ? EVPLAN_MEMORY : EVPLAN_OK;
}

static evplan_rc checked(const evplan *plan, evwire_report *report) {
    evplan_rc result = EVPLAN_OK;
    if (plan->mode == EVWIRE_STRICT) result = evplan_link_rules(plan, report);
    if (result != EVPLAN_OK) return result;
    if (!evplan_resolve_bounds(plan, report)) return EVPLAN_WIRING;
    if (plan->mode != EVWIRE_STRICT) return EVPLAN_OK;
    if (!evplan_check_budgets(plan, report) || !evplan_check_inboxes(plan, report)) return EVPLAN_WIRING;
    return EVPLAN_OK;
}

static evplan_rc start(evplan *plan, const evplan_args *args, evwire_report *report) {
    evplan_fault clean;
    evplan_fault_clear(&clean);
    evplan_report(report, EVWIRE_OK, &clean);
    if (plan != NULL) plan->built = false;
    if (!args_hold(plan, args)) return EVPLAN_ARG;
    return memory_and_wiring(args, report);
}

evplan_rc evplan_build(evplan *plan, const evplan_args *args, evwire_report *report) {
    evplan_rc result = start(plan, args, report);
    if (result == EVPLAN_OK) result = evplan_state_shared(args->application, report);
    if (result != EVPLAN_OK) return result;
    start_plan(plan, args);
    result = fill(plan);
    if (result == EVPLAN_OK) result = checked(plan, report);
    if (result != EVPLAN_OK) return result;
    evplan_clear_all(plan);
    plan->built = true;
    return EVPLAN_OK;
}
