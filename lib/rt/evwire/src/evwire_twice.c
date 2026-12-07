#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evwire/src/evwire_internal.h"

static evwire_finding twice(evwire_walk *walk, uint16_t other) {
    return evwire_fail(walk, EVWIRE_NAME_TWICE, EVWIRE_NONE, other);
}

static evwire_finding system_twice(const evwire_visit *visit) {
    evwire_walk *walk = visit->walk;
    for (uint16_t earlier = 0; earlier < walk->system; earlier++) {
        if (evwire_same_name(walk->application->systems[earlier]->name, walk->system_decl->name)) {
            return twice(walk, earlier);
        }
    }
    return EVWIRE_OK;
}

static evwire_finding subsystem_twice(const evwire_visit *visit) {
    evwire_walk *walk = visit->walk;
    for (uint16_t earlier = 0; earlier < walk->subsystem; earlier++) {
        if (evwire_same_name(walk->system_decl->subsystems[earlier].name, walk->subsystem_decl->name)) {
            return twice(walk, earlier);
        }
    }
    return EVWIRE_OK;
}

static const ev_instance *scope_instances(const evwire_walk *walk) {
    if (walk->subsystem_decl == NULL) return walk->system_decl->shared;
    return walk->subsystem_decl->instances;
}

static evwire_finding module_twice(evwire_walk *walk) {
    const ev_instance *instances = scope_instances(walk);
    for (uint16_t earlier = 0; earlier < walk->instance; earlier++) {
        if (evwire_same_name(instances[earlier].module->name, walk->module->name)) return twice(walk, earlier);
    }
    return EVWIRE_OK;
}

static bool has_selector(const ev_module *module, uint16_t limit, const char *name) {
    for (uint16_t selector = 0; selector < limit && selector < module->selector_count; selector++) {
        if (evwire_same_name(module->selectors[selector].name, name)) return true;
    }
    return false;
}

static bool seen_in_scope(const evwire_walk *walk, uint16_t selector) {
    const ev_instance *instances = scope_instances(walk);
    const char *name = walk->module->selectors[selector].name;
    for (uint16_t earlier = 0; earlier < walk->instance; earlier++) {
        if (has_selector(instances[earlier].module, EVWIRE_NONE, name)) return true;
    }
    return has_selector(walk->module, selector, name);
}

static bool seen_in_subsystems(const ev_system *system, const char *name) {
    for (uint16_t subsystem = 0; subsystem < system->subsystem_count; subsystem++) {
        const ev_subsystem *declared = &system->subsystems[subsystem];
        for (uint16_t instance = 0; instance < declared->instance_count; instance++) {
            if (has_selector(declared->instances[instance].module, EVWIRE_NONE, name)) return true;
        }
    }
    return false;
}

static evwire_finding selectors_twice(evwire_walk *walk) {
    for (uint16_t selector = 0; selector < walk->module->selector_count; selector++) {
        const char *name = walk->module->selectors[selector].name;
        if (seen_in_scope(walk, selector)) return twice(walk, selector);
        if (walk->subsystem_decl == NULL && seen_in_subsystems(walk->system_decl, name)) return twice(walk, selector);
    }
    return EVWIRE_OK;
}

static evwire_finding instance_twice(const evwire_visit *visit) {
    evwire_walk *walk = visit->walk;
    evwire_finding finding = module_twice(walk);
    if (finding != EVWIRE_OK) return finding;
    return selectors_twice(walk);
}

evwire_finding evwire_find_name_twice(evwire_walk *walk) {
    evwire_finding finding = evwire_each_system(walk, system_twice);
    if (finding == EVWIRE_OK) finding = evwire_each_subsystem(walk, subsystem_twice);
    if (finding == EVWIRE_OK) finding = evwire_each_instance(walk, instance_twice);
    return finding;
}

static evwire_finding module_clash(const evwire_visit *visit) {
    evwire_walk *walk = visit->walk;
    for (uint16_t earlier = 0; earlier < walk->number; earlier++) {
        const ev_module *module = evwire_numbered(walk->system_decl, earlier)->module;
        if (module != walk->module && evwire_same_name(module->name, walk->module->name)) {
            return evwire_fail(walk, EVWIRE_MODULE_CLASH, EVWIRE_NONE, earlier);
        }
    }
    return EVWIRE_OK;
}

evwire_finding evwire_find_module_clash(evwire_walk *walk) {
    return evwire_each_instance(walk, module_clash);
}
