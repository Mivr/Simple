#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evwire/src/evwire_internal.h"

void evwire_report_clear(evwire_report *report) {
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

void evwire_walk_start(evwire_walk *walk, const evwire_args *args) {
    walk->application = args == NULL ? NULL : args->application;
    walk->mode = args == NULL ? EVWIRE_STRICT : args->mode;
    walk->row_rule = NULL;
    walk->system_decl = NULL;
    walk->subsystem_decl = NULL;
    walk->instance_decl = NULL;
    walk->module = NULL;
    walk->system = EVWIRE_NONE;
    walk->subsystem = EVWIRE_NONE;
    walk->instance = EVWIRE_NONE;
    walk->number = EVWIRE_NONE;
    walk->scope = EVWIRE_NONE;
    evwire_report_clear(&walk->report);
}

evwire_finding evwire_fail_detail(evwire_walk *walk, evwire_finding finding, const evwire_detail *detail) {
    walk->report.finding = finding;
    walk->report.system = walk->system;
    walk->report.subsystem = walk->subsystem;
    walk->report.instance = walk->instance;
    walk->report.kind = detail->kind;
    walk->report.other = detail->other;
    walk->report.bytes = detail->bytes;
    walk->report.limit = detail->limit;
    return finding;
}

evwire_finding evwire_fail(evwire_walk *walk, evwire_finding finding, uint16_t kind, uint16_t other) {
    evwire_detail detail = {.kind = kind, .other = other, .bytes = 0, .limit = 0};
    return evwire_fail_detail(walk, finding, &detail);
}

void evwire_enter_system(evwire_walk *walk, uint16_t system) {
    walk->system = system;
    walk->system_decl = walk->application->systems[system];
    walk->subsystem = EVWIRE_NONE;
    walk->subsystem_decl = NULL;
    walk->instance = EVWIRE_NONE;
    walk->instance_decl = NULL;
    walk->module = NULL;
    walk->scope = EVWIRE_NONE;
}

void evwire_enter_subsystem(evwire_walk *walk, uint16_t subsystem) {
    walk->subsystem = subsystem;
    walk->subsystem_decl = subsystem == EVWIRE_NONE ? NULL : &walk->system_decl->subsystems[subsystem];
    walk->instance = EVWIRE_NONE;
    walk->instance_decl = NULL;
    walk->module = NULL;
    walk->scope = EVWIRE_NONE;
    if (walk->subsystem_decl != NULL && walk->subsystem_decl->catalog != NULL) {
        walk->scope = walk->subsystem_decl->catalog->scope;
    }
}

void evwire_leave_system(evwire_walk *walk) {
    walk->system = EVWIRE_NONE;
    walk->system_decl = NULL;
    evwire_enter_subsystem(walk, EVWIRE_NONE);
}

static void enter_instance(evwire_walk *walk, const ev_instance *instances, uint16_t instance) {
    walk->instance = instance;
    walk->instance_decl = &instances[instance];
    walk->module = instances[instance].module;
    walk->number = walk->number == EVWIRE_NONE ? 0 : (uint16_t)(walk->number + 1u);
}

evwire_finding evwire_each_system(evwire_walk *walk, evwire_visitor visitor) {
    const evwire_visit visit = {.walk = walk};
    for (uint16_t system = 0; system < walk->application->system_count; system++) {
        evwire_finding finding;
        evwire_enter_system(walk, system);
        finding = visitor(&visit);
        if (finding != EVWIRE_OK) return finding;
    }
    evwire_leave_system(walk);
    return EVWIRE_OK;
}

static evwire_finding system_subsystems(evwire_walk *walk, evwire_visitor visitor) {
    const evwire_visit visit = {.walk = walk};
    for (uint16_t subsystem = 0; subsystem < walk->system_decl->subsystem_count; subsystem++) {
        evwire_finding finding;
        evwire_enter_subsystem(walk, subsystem);
        finding = visitor(&visit);
        if (finding != EVWIRE_OK) return finding;
    }
    return EVWIRE_OK;
}

evwire_finding evwire_each_subsystem(evwire_walk *walk, evwire_visitor visitor) {
    for (uint16_t system = 0; system < walk->application->system_count; system++) {
        evwire_finding finding;
        evwire_enter_system(walk, system);
        finding = system_subsystems(walk, visitor);
        if (finding != EVWIRE_OK) return finding;
    }
    evwire_leave_system(walk);
    return EVWIRE_OK;
}

static evwire_finding instances_of(evwire_walk *walk, const ev_instance *instances, uint16_t count, evwire_visitor visitor) {
    const evwire_visit visit = {.walk = walk};
    for (uint16_t instance = 0; instance < count; instance++) {
        evwire_finding finding;
        enter_instance(walk, instances, instance);
        finding = visitor(&visit);
        if (finding != EVWIRE_OK) return finding;
    }
    return EVWIRE_OK;
}

static evwire_finding system_instances(evwire_walk *walk, evwire_visitor visitor) {
    const ev_system *system = walk->system_decl;
    walk->number = EVWIRE_NONE;
    for (uint16_t subsystem = 0; subsystem < system->subsystem_count; subsystem++) {
        const ev_subsystem *declared = &system->subsystems[subsystem];
        evwire_finding finding;
        evwire_enter_subsystem(walk, subsystem);
        finding = instances_of(walk, declared->instances, declared->instance_count, visitor);
        if (finding != EVWIRE_OK) return finding;
    }
    evwire_enter_subsystem(walk, EVWIRE_NONE);
    return instances_of(walk, system->shared, system->shared_count, visitor);
}

evwire_finding evwire_each_instance(evwire_walk *walk, evwire_visitor visitor) {
    for (uint16_t system = 0; system < walk->application->system_count; system++) {
        evwire_finding finding;
        evwire_enter_system(walk, system);
        finding = system_instances(walk, visitor);
        if (finding != EVWIRE_OK) return finding;
    }
    evwire_leave_system(walk);
    walk->number = EVWIRE_NONE;
    return EVWIRE_OK;
}

static evwire_finding handler_rows(evwire_walk *walk) {
    const ev_module *module = walk->module;
    for (uint16_t handler = 0; handler < module->handler_count; handler++) {
        evwire_row row;
        evwire_finding finding;
        evwire_handler_row(module, handler, &row);
        finding = walk->row_rule(walk, &row);
        for (uint16_t emit = 0; finding == EVWIRE_OK && emit < module->handlers[handler].emit_count; emit++) {
            evwire_emit_row(module, handler, emit, &row);
            finding = walk->row_rule(walk, &row);
        }
        if (finding != EVWIRE_OK) return finding;
    }
    return EVWIRE_OK;
}

static evwire_finding selector_rows(evwire_walk *walk) {
    const ev_module *module = walk->module;
    for (uint16_t selector = 0; selector < module->selector_count; selector++) {
        for (uint16_t fold = 0; fold < module->selectors[selector].fold_count; fold++) {
            evwire_row row;
            evwire_finding finding;
            evwire_fold_row(module, selector, fold, &row);
            finding = walk->row_rule(walk, &row);
            if (finding != EVWIRE_OK) return finding;
        }
    }
    return EVWIRE_OK;
}

evwire_finding evwire_instance_rows(const evwire_visit *visit) {
    evwire_walk *walk = visit->walk;
    evwire_finding finding;
    if (walk->module == NULL || walk->row_rule == NULL) return EVWIRE_OK;
    finding = handler_rows(walk);
    if (finding != EVWIRE_OK) return finding;
    return selector_rows(walk);
}

evwire_finding evwire_each_row(evwire_walk *walk, evwire_row_rule rule) {
    walk->row_rule = rule;
    return evwire_each_instance(walk, evwire_instance_rows);
}

static evwire_finding refs_of(evwire_walk *walk, const ev_kind_ref *refs, uint16_t count, evwire_ref_rule rule) {
    for (uint16_t index = 0; index < count; index++) {
        evwire_finding finding = rule(walk, &refs[index], index);
        if (finding != EVWIRE_OK) return finding;
    }
    return EVWIRE_OK;
}

evwire_finding evwire_each_ref(evwire_walk *walk, evwire_ref_rule rule) {
    for (uint16_t system = 0; system < walk->application->system_count; system++) {
        evwire_finding finding;
        evwire_enter_system(walk, system);
        finding = refs_of(walk, walk->system_decl->inputs, walk->system_decl->input_count, rule);
        if (finding == EVWIRE_OK) finding = refs_of(walk, walk->system_decl->outlets, walk->system_decl->outlet_count, rule);
        if (finding != EVWIRE_OK) return finding;
    }
    evwire_leave_system(walk);
    return EVWIRE_OK;
}

evwire_finding evwire_each_route(evwire_walk *walk, evwire_route_rule rule) {
    evwire_leave_system(walk);
    for (uint16_t index = 0; index < walk->application->route_count; index++) {
        evwire_finding finding;
        walk->number = index;
        finding = rule(walk, &walk->application->routes[index], index);
        if (finding != EVWIRE_OK) return finding;
    }
    walk->number = EVWIRE_NONE;
    return EVWIRE_OK;
}

evwire_finding evwire_route_fail(evwire_walk *walk, evwire_finding finding, uint16_t system, uint16_t kind) {
    uint16_t route = walk->number;
    walk->system = system;
    walk->subsystem = EVWIRE_NONE;
    walk->instance = EVWIRE_NONE;
    return evwire_fail(walk, finding, kind, route);
}
