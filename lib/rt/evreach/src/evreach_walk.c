#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evreach/src/evreach_internal.h"

void evreach_report_clear(evwire_report *report) {
    report->finding = EVWIRE_OK;
    report->system = EVWIRE_NONE;
    report->subsystem = EVWIRE_NONE;
    report->instance = EVWIRE_NONE;
    report->kind = EVWIRE_NONE;
    report->other = EVWIRE_NONE;
    report->bytes = 0;
    report->limit = 0;
    report->catalog = (evcat_report){EVCAT_OK, EVCAT_NO_INDEX, EVCAT_NO_INDEX, false};
}

void evreach_walk_start(evreach_walk *walk, const ev_application *application) {
    walk->application = application;
    walk->row_rule = NULL;
    walk->read_rule = NULL;
    walk->instance_decl = NULL;
    walk->module = NULL;
    walk->place = (evwire_place){EVWIRE_NONE, EVWIRE_NONE, EVWIRE_NONE};
    walk->sought = EV_NO_KIND;
    walk->found = false;
    evreach_report_clear(&walk->report);
}

bool evreach_fail_detail(evreach_walk *walk, evwire_finding finding, const evreach_detail *detail) {
    walk->report.finding = finding;
    walk->report.system = walk->place.system;
    walk->report.subsystem = walk->place.subsystem;
    walk->report.instance = walk->place.instance;
    walk->report.kind = detail->kind;
    walk->report.other = detail->other;
    walk->report.bytes = detail->bytes;
    walk->report.limit = detail->limit;
    return true;
}

bool evreach_fail(evreach_walk *walk, evwire_finding finding, uint16_t kind, uint16_t other) {
    evreach_detail detail = {.kind = kind, .other = other, .bytes = 0, .limit = 0};
    return evreach_fail_detail(walk, finding, &detail);
}

bool evreach_route_fail(evreach_walk *walk, uint16_t system, uint16_t kind, uint16_t route) {
    walk->place = (evwire_place){system, EVWIRE_NONE, EVWIRE_NONE};
    return evreach_fail(walk, EVWIRE_ROUTE, kind, route);
}

static bool instances_of(evreach_walk *walk, uint16_t system, uint16_t subsystem, evreach_visitor visitor) {
    const evreach_visit visit = {.walk = walk};
    for (uint16_t instance = 0; instance < EV_MAX_INSTANCES; instance++) {
        walk->place = (evwire_place){system, subsystem, instance};
        walk->instance_decl = evwire_instance(walk->application, &walk->place);
        if (walk->instance_decl == NULL) return false;
        walk->module = walk->instance_decl->module;
        if (visitor(&visit)) return true;
    }
    return false;
}

bool evreach_system_instances(evreach_walk *walk, uint16_t system, evreach_visitor visitor) {
    uint16_t subsystems = evreach_subsystem_count(evreach_system(walk->application, system));
    for (uint16_t subsystem = 0; subsystem < subsystems; subsystem++) {
        if (instances_of(walk, system, subsystem, visitor)) return true;
    }
    return instances_of(walk, system, EVWIRE_NONE, visitor);
}

bool evreach_each_instance(evreach_walk *walk, evreach_visitor visitor) {
    uint16_t systems = evreach_system_count(walk->application);
    for (uint16_t system = 0; system < systems; system++) {
        if (evreach_system_instances(walk, system, visitor)) return true;
    }
    return false;
}

static bool emit_rows(evreach_walk *walk, const ev_handler *handler, uint16_t number) {
    uint16_t emits = evreach_emit_count(handler);
    for (uint16_t emit = 0; emit < emits; emit++) {
        evreach_row row = {.form = EVREACH_EMIT, .kind = handler->emits[emit].kind, .number = number};
        if (walk->row_rule(walk, &row)) return true;
    }
    return false;
}

static bool handler_rows(evreach_walk *walk) {
    uint16_t handlers = evreach_handler_count(walk->module);
    for (uint16_t handler = 0; handler < handlers; handler++) {
        const ev_handler *declared = &walk->module->handlers[handler];
        evreach_row row = {.form = EVREACH_HANDLER, .kind = declared->kind, .number = handler};
        if (walk->row_rule(walk, &row) || emit_rows(walk, declared, handler)) return true;
    }
    return false;
}

static bool fold_rows(evreach_walk *walk, const ev_selector *selector, uint16_t *number) {
    uint16_t folds = evreach_fold_count(selector);
    for (uint16_t fold = 0; fold < folds; fold++) {
        evreach_row row = {.form = EVREACH_FOLD, .kind = selector->folds[fold].kind, .number = *number};
        *number = (uint16_t)(*number + 1u);
        if (walk->row_rule(walk, &row)) return true;
    }
    return false;
}

bool evreach_instance_rows(const evreach_visit *visit) {
    evreach_walk *walk = visit->walk;
    uint16_t number;
    uint16_t selectors;
    if (walk->module == NULL || walk->row_rule == NULL) return false;
    if (handler_rows(walk)) return true;
    number = evreach_handler_count(walk->module);
    selectors = evreach_selector_count(walk->module);
    for (uint16_t selector = 0; selector < selectors; selector++) {
        if (fold_rows(walk, &walk->module->selectors[selector], &number)) return true;
    }
    return false;
}

bool evreach_each_row(evreach_walk *walk, evreach_row_rule rule) {
    walk->row_rule = rule;
    return evreach_each_instance(walk, evreach_instance_rows);
}

static bool instance_reads(const evreach_visit *visit) {
    evreach_walk *walk = visit->walk;
    uint16_t reads = evreach_read_count(walk->module);
    if (walk->read_rule == NULL) return false;
    for (uint16_t read = 0; read < reads; read++) {
        if (walk->read_rule(walk, &walk->module->reads[read], read)) return true;
    }
    return false;
}

bool evreach_each_read(evreach_walk *walk, evreach_read_rule rule) {
    walk->read_rule = rule;
    return evreach_each_instance(walk, instance_reads);
}

bool evreach_each_input(evreach_walk *walk, evreach_ref_rule rule) {
    uint16_t systems = evreach_system_count(walk->application);
    for (uint16_t system = 0; system < systems; system++) {
        const ev_system *declared = evreach_system(walk->application, system);
        uint16_t inputs = evreach_input_count(declared);
        walk->place = (evwire_place){system, EVWIRE_NONE, EVWIRE_NONE};
        for (uint16_t input = 0; input < inputs; input++) {
            if (rule(walk, &declared->inputs[input], input)) return true;
        }
    }
    return false;
}

bool evreach_each_route(evreach_walk *walk, evreach_route_rule rule) {
    uint16_t routes = evreach_route_count(walk->application);
    for (uint16_t route = 0; route < routes; route++) {
        if (rule(walk, &walk->application->routes[route], route)) return true;
    }
    return false;
}
