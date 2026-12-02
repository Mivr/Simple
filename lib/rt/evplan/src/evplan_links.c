#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evplan/src/evplan_internal.h"

static bool unread(const evplan_kind *row) {
    if ((row->flags & EVPLAN_ROUTED_IN) == 0 || (row->flags & EVPLAN_OUTLET) != 0) return false;
    if (row->entry != NULL && row->entry->use == EV_RECORDED_ONLY) return false;
    return row->handler_count == 0 && row->fold_count == 0;
}

static uint16_t first_route_into(const ev_application *application, uint16_t system, uint16_t kind) {
    uint16_t routes = evplan_listed(application->routes, application->route_count, EV_MAX_ROUTES);
    for (uint16_t route = 0; route < routes; route++) {
        if (application->routes[route].into == system && application->routes[route].into_kind == kind) return route;
    }
    return EVPLAN_NONE;
}

static evplan_rc refuse(evwire_report *report, evplan_rc result, const evplan_fault *fault) {
    evplan_report(report, EVWIRE_OK, fault);
    return result;
}

static evplan_rc routed_unread(const evplan *plan, uint16_t system, evwire_report *report) {
    const evplan_system *layout = &plan->systems[system];
    uint32_t rows = evplan_system_rows(layout);
    evplan_fault fault;
    evplan_fault_clear(&fault);
    for (uint32_t row = layout->first_kind[0]; row - layout->first_kind[0] < rows && row < plan->tables.kind_cap; row++) {
        if (!unread(&plan->tables.kinds[row])) continue;
        fault.system = system;
        fault.kind = evplan_kind_at_row(layout, row);
        fault.other = first_route_into(plan->application, system, fault.kind);
        return refuse(report, EVPLAN_ROUTED_UNREAD, &fault);
    }
    return EVPLAN_OK;
}

static evplan_rc route_unfed(const evplan *plan, evwire_report *report) {
    const ev_application *application = plan->application;
    uint16_t routes = evplan_listed(application->routes, application->route_count, EV_MAX_ROUTES);
    evplan_fault fault;
    evplan_fault_clear(&fault);
    for (uint16_t route = 0; route < routes; route++) {
        const ev_route *declared = &application->routes[route];
        const evplan_kind *row = evplan_kind_row(plan, declared->from, declared->from_kind);
        if (row != NULL && (row->flags & (EVPLAN_INPUT | EVPLAN_EMITTED)) != 0) continue;
        fault.system = declared->from;
        fault.kind = declared->from_kind;
        fault.other = route;
        return refuse(report, EVPLAN_ROUTE_UNFED, &fault);
    }
    return EVPLAN_OK;
}

static evplan_rc foreign_input(const evplan *plan, uint16_t system, evwire_report *report) {
    const ev_system *decl = evplan_system_decl(plan->application, system);
    uint16_t inputs = decl == NULL ? 0 : evplan_listed(decl->inputs, decl->input_count, EV_MAX_INPUTS);
    evplan_fault fault;
    evplan_fault_clear(&fault);
    for (uint16_t input = 0; input < inputs; input++) {
        uint16_t kind = decl->inputs[input].kind;
        const evplan_kind *row = evplan_kind_row(plan, system, kind);
        if (kind / EV_SCOPE_KINDS != EV_SCOPE_FOREIGN || (row != NULL && row->target_count > 0)) continue;
        fault.system = system;
        fault.kind = kind;
        fault.other = input;
        return refuse(report, EVPLAN_FOREIGN_INPUT, &fault);
    }
    return EVPLAN_OK;
}

evplan_rc evplan_link_rules(const evplan *plan, evwire_report *report) {
    evplan_rc result = EVPLAN_OK;
    for (uint16_t system = 0; result == EVPLAN_OK && system < plan->system_count; system++) {
        result = routed_unread(plan, system, report);
    }
    if (result == EVPLAN_OK) result = route_unfed(plan, report);
    for (uint16_t system = 0; result == EVPLAN_OK && system < plan->system_count; system++) {
        result = foreign_input(plan, system, report);
    }
    return result;
}
