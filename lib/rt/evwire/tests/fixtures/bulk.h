#ifndef LIB_RT_EVWIRE_TESTS_FIXTURES_BULK_H
#define LIB_RT_EVWIRE_TESTS_FIXTURES_BULK_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    BULK_ENTRIES = 80,
    BULK_NAME_BYTES = 12,
    BULK_SYSTEMS = EV_MAX_SYSTEMS + 1,
    BULK_ROUTES = EV_MAX_ROUTES + 1,
    BULK_REFS = EV_MAX_INPUTS + 1,
    BULK_PLAIN = EV_MAX_INSTANCES - 1,
    BULK_WIDE_INSTANCES = BULK_PLAIN + 2,
    BULK_SUBSYSTEMS = EV_MAX_SUBSYSTEMS + 1,
    BULK_SHARED = EV_MAX_SHARED + 1,
    BULK_STATE_BYTES = (EV_MAX_SELECTORS + 1) * 8
};

typedef struct bulk_parts {
    ev_entry entries[BULK_ENTRIES];
    const ev_entry *listed[BULK_ENTRIES];
    ev_catalog catalog;
    ev_handler handlers[EV_MAX_HANDLERS + 1];
    ev_emit emits[EV_MAX_EMITS + 1];
    ev_selector selectors[EV_MAX_SELECTORS + 1];
    ev_fold folds[EV_MAX_FOLDS + 1];
    ev_read reads[EV_MAX_READS + 1];
    const ev_entry *slots[EV_MAX_SLOTS + 1];
    ev_bind binds[EV_MAX_BINDS + 1];
    ev_module module;
    ev_instance instance;
    ev_subsystem subsystem;
    ev_kind_ref refs[BULK_REFS];
    ev_system systems[BULK_SYSTEMS];
    const ev_system *system_list[BULK_SYSTEMS];
    ev_route routes[BULK_ROUTES];
    ev_application application;
} bulk_parts;

typedef struct wide_parts {
    ev_entry marks[BULK_SUBSYSTEMS];
    const ev_entry *listed[BULK_SUBSYSTEMS][2];
    ev_catalog catalogs[BULK_SUBSYSTEMS];
    ev_module plain[BULK_PLAIN];
    ev_instance instances[BULK_WIDE_INSTANCES];
    ev_subsystem subsystems[BULK_SUBSYSTEMS];
    ev_module shared_modules[BULK_SHARED];
    ev_instance shared[BULK_SHARED];
    ev_system system;
    const ev_system *system_list[1];
    ev_application application;
} wide_parts;

bulk_parts *bulk_build(void);
wide_parts *wide_build(void);

#endif
