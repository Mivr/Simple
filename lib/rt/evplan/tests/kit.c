#include "lib/rt/evplan/tests/kit.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evplan/tests/fixtures/fixtures.h"

static kit_app the_kit;
static bool kit_fits;

static void copy_list(void *target, const void *source, uint16_t count, size_t size) {
    if (source != NULL && count > 0) memcpy(target, source, (size_t)count * size);
}

static bool rows_fit(const ev_module *source) {
    if (source->handler_count > KIT_ROWS || source->selector_count > KIT_ROWS) return false;
    if (source->read_count > KIT_ROWS || source->slot_count > KIT_ROWS) return false;
    for (uint16_t handler = 0; handler < source->handler_count; handler++) {
        if (source->handlers[handler].emit_count > KIT_ROWS) return false;
    }
    for (uint16_t selector = 0; selector < source->selector_count; selector++) {
        if (source->selectors[selector].fold_count > KIT_ROWS) return false;
    }
    return true;
}

static void fill_rows(kit_module *copy, const ev_module *source) {
    copy_list(copy->handlers, source->handlers, source->handler_count, sizeof copy->handlers[0]);
    copy_list(copy->selectors, source->selectors, source->selector_count, sizeof copy->selectors[0]);
    for (uint16_t handler = 0; handler < source->handler_count; handler++) {
        const ev_handler *row = &source->handlers[handler];
        copy_list(copy->emits[handler], row->emits, row->emit_count, sizeof copy->emits[0][0]);
        copy->handlers[handler].emits = copy->emits[handler];
    }
    for (uint16_t selector = 0; selector < source->selector_count; selector++) {
        const ev_selector *row = &source->selectors[selector];
        copy_list(copy->folds[selector], row->folds, row->fold_count, sizeof copy->folds[0][0]);
        copy->selectors[selector].folds = copy->folds[selector];
    }
}

static void fill_module(kit_module *copy, const ev_module *source) {
    copy->source = source;
    copy->module = *source;
    fill_rows(copy, source);
    copy_list(copy->reads, source->reads, source->read_count, sizeof copy->reads[0]);
    copy_list(copy->slots, source->slots, source->slot_count, sizeof copy->slots[0]);
    copy->module.handlers = copy->handlers;
    copy->module.selectors = copy->selectors;
    copy->module.reads = copy->reads;
    copy->module.slots = copy->slots;
}

static const ev_module *copy_module(const ev_module *source) {
    kit_module *copy;
    if (source == NULL) return NULL;
    for (uint16_t index = 0; index < the_kit.module_count; index++) {
        if (the_kit.modules[index].source == source) return &the_kit.modules[index].module;
    }
    if (the_kit.module_count == KIT_MODULES || !rows_fit(source)) {
        kit_fits = false;
        return source;
    }
    copy = &the_kit.modules[the_kit.module_count];
    the_kit.module_count++;
    fill_module(copy, source);
    return &copy->module;
}

static void copy_instances(ev_instance *target, ev_bind (*binds)[KIT_BINDS], const ev_instance *source,
                           uint16_t count) {
    for (uint16_t index = 0; index < count; index++) {
        target[index] = source[index];
        target[index].module = copy_module(source[index].module);
        if (source[index].bind_count > KIT_BINDS) kit_fits = false;
        if (source[index].bind_count <= KIT_BINDS) {
            copy_list(binds[index], source[index].binds, source[index].bind_count, sizeof binds[0][0]);
        }
        target[index].binds = binds[index];
    }
}

static void copy_subsystems(kit_system_copy *copy, const ev_system *source) {
    copy_list(copy->subsystems, source->subsystems, source->subsystem_count, sizeof copy->subsystems[0]);
    for (uint16_t subsystem = 0; subsystem < source->subsystem_count; subsystem++) {
        const ev_subsystem *declared = &source->subsystems[subsystem];
        if (declared->instance_count > KIT_INSTANCES) {
            kit_fits = false;
            continue;
        }
        copy_instances(copy->instances[subsystem], copy->binds[subsystem], declared->instances,
                       declared->instance_count);
        copy->subsystems[subsystem].instances = copy->instances[subsystem];
    }
}

static void copy_system(kit_system_copy *copy, const ev_system *source) {
    bool fits = source->subsystem_count <= KIT_SUBSYSTEMS && source->shared_count <= KIT_SHARED;
    if (!fits || source->input_count > KIT_REFS || source->outlet_count > KIT_REFS) {
        kit_fits = false;
        return;
    }
    copy->system = *source;
    copy_subsystems(copy, source);
    copy_instances(copy->shared, copy->shared_binds, source->shared, source->shared_count);
    copy_list(copy->inputs, source->inputs, source->input_count, sizeof copy->inputs[0]);
    copy_list(copy->outlets, source->outlets, source->outlet_count, sizeof copy->outlets[0]);
    copy->system.subsystems = copy->subsystems;
    copy->system.shared = copy->shared;
    copy->system.inputs = copy->inputs;
    copy->system.outlets = copy->outlets;
}

kit_app *evplan_kit_copy(const ev_application *source) {
    memset(&the_kit, 0, sizeof the_kit);
    kit_fits = source->system_count <= KIT_SYSTEMS && source->route_count <= KIT_ROUTES;
    if (!kit_fits) return NULL;
    the_kit.application = *source;
    for (uint16_t system = 0; system < source->system_count; system++) {
        copy_system(&the_kit.copies[system], source->systems[system]);
        the_kit.systems[system] = &the_kit.copies[system].system;
    }
    copy_list(the_kit.routes, source->routes, source->route_count, sizeof the_kit.routes[0]);
    the_kit.application.systems = the_kit.systems;
    the_kit.application.routes = the_kit.routes;
    return kit_fits ? &the_kit : NULL;
}

kit_app *evplan_kit_demo(void) {
    return evplan_kit_copy(&evplan_demo_application);
}

kit_app *evplan_kit_fleet(void) {
    return evplan_kit_copy(&evplan_fleet_application);
}

kit_app *evplan_kit_ledger(void) {
    return evplan_kit_copy(&evplan_ledger_application);
}

kit_module *evplan_kit_module_named(kit_app *kit, const char *name) {
    for (uint16_t index = 0; index < kit->module_count; index++) {
        if (strcmp(kit->modules[index].module.name, name) == 0) return &kit->modules[index];
    }
    return NULL;
}

ev_system *evplan_kit_system(kit_app *kit, uint16_t system) {
    return &kit->copies[system].system;
}

ev_subsystem *evplan_kit_subsystem(kit_app *kit, uint16_t system, uint16_t subsystem) {
    return &kit->copies[system].subsystems[subsystem];
}

ev_instance *evplan_kit_instance(kit_app *kit, const evwire_place *place) {
    if (place->subsystem == EVWIRE_NONE) return &kit->copies[place->system].shared[place->instance];
    return &kit->copies[place->system].instances[place->subsystem][place->instance];
}

ev_bind *evplan_kit_binds(kit_app *kit, const evwire_place *place) {
    if (place->subsystem == EVWIRE_NONE) return kit->copies[place->system].shared_binds[place->instance];
    return kit->copies[place->system].binds[place->subsystem][place->instance];
}
