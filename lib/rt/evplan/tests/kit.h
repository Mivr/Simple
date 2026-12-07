#ifndef LIB_RT_EVPLAN_TESTS_KIT_H
#define LIB_RT_EVPLAN_TESTS_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evwire/evwire.h"

enum {
    KIT_SYSTEMS = EV_MAX_SYSTEMS + 1,
    KIT_SUBSYSTEMS = EV_MAX_SUBSYSTEMS + 1,
    KIT_INSTANCES = EV_MAX_INSTANCES + 1,
    KIT_SHARED = EV_MAX_SHARED + 1,
    KIT_BINDS = 4,
    KIT_REFS = 4,
    KIT_ROUTES = 8,
    KIT_MODULES = 8,
    KIT_ROWS = 4
};

typedef struct kit_module {
    ev_module module;
    ev_handler handlers[KIT_ROWS];
    ev_emit emits[KIT_ROWS][KIT_ROWS];
    ev_selector selectors[KIT_ROWS];
    ev_fold folds[KIT_ROWS][KIT_ROWS];
    ev_read reads[KIT_ROWS];
    const ev_entry *slots[KIT_ROWS];
    const ev_module *source;
} kit_module;

typedef struct kit_system_copy {
    ev_system system;
    ev_subsystem subsystems[KIT_SUBSYSTEMS];
    ev_instance instances[KIT_SUBSYSTEMS][KIT_INSTANCES];
    ev_bind binds[KIT_SUBSYSTEMS][KIT_INSTANCES][KIT_BINDS];
    ev_instance shared[KIT_SHARED];
    ev_bind shared_binds[KIT_SHARED][KIT_BINDS];
    ev_kind_ref inputs[KIT_REFS];
    ev_kind_ref outlets[KIT_REFS];
} kit_system_copy;

typedef struct kit_app {
    ev_application application;
    const ev_system *systems[KIT_SYSTEMS];
    kit_system_copy copies[KIT_SYSTEMS];
    ev_route routes[KIT_ROUTES];
    kit_module modules[KIT_MODULES];
    uint16_t module_count;
} kit_app;

kit_app *evplan_kit_copy(const ev_application *source);
kit_app *evplan_kit_demo(void);
kit_app *evplan_kit_fleet(void);
kit_app *evplan_kit_ledger(void);
kit_module *evplan_kit_module_named(kit_app *kit, const char *name);
ev_system *evplan_kit_system(kit_app *kit, uint16_t system);
ev_subsystem *evplan_kit_subsystem(kit_app *kit, uint16_t system, uint16_t subsystem);
ev_instance *evplan_kit_instance(kit_app *kit, const evwire_place *place);
ev_bind *evplan_kit_binds(kit_app *kit, const evwire_place *place);

#endif
