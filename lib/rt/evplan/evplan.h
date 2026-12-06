#ifndef LIB_RT_EVPLAN_EVPLAN_H
#define LIB_RT_EVPLAN_EVPLAN_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evreach/evreach.h"
#include "lib/rt/evwire/evwire.h"

enum { EVPLAN_NONE = 0xFFFF };

enum { EVPLAN_INPUT = 1, EVPLAN_ROUTED_IN = 2, EVPLAN_OUTLET = 4, EVPLAN_EMITTED = 8 };

typedef enum evplan_rc {
    EVPLAN_OK = 0,
    EVPLAN_ARG,
    EVPLAN_MEMORY,
    EVPLAN_WIRING,
    EVPLAN_STATE_SHARED,
    EVPLAN_ROUTED_UNREAD,
    EVPLAN_ROUTE_UNFED,
    EVPLAN_FOREIGN_INPUT
} evplan_rc;

typedef struct evplan_kind {
    const ev_entry *entry;
    uint32_t handlers;
    uint32_t folds;
    uint32_t targets;
    uint16_t handler_count;
    uint16_t fold_count;
    uint16_t target_count;
    uint16_t flags;
    uint64_t bound;
    uint32_t pending;
    uint32_t reserved;
} evplan_kind;

typedef struct evplan_ref {
    uint16_t instance;
    uint16_t row;
    uint16_t selector;
    uint16_t route;
} evplan_ref;

typedef struct evplan_instance {
    const ev_module *module;
    void *state;
    const void *initial;
    uint16_t system;
    uint16_t subsystem;
    uint16_t scope;
    uint16_t number;
    uint16_t first_selector;
    uint16_t reserved;
    uint16_t slots[EV_MAX_SLOTS];
    ev_view_read reads[EV_MAX_READS];
    ev_view view;
} evplan_instance;

typedef struct evplan_tables {
    evplan_kind *kinds;
    uint32_t kind_cap;
    evplan_ref *refs;
    uint32_t ref_cap;
    evplan_instance *instances;
    uint32_t instance_cap;
} evplan_tables;

typedef struct evplan_counts {
    uint32_t kinds;
    uint32_t refs;
    uint32_t instances;
} evplan_counts;

typedef struct evplan_system {
    uint32_t first_kind[EV_SCOPE_COUNT];
    uint16_t scope_entries[EV_SCOPE_COUNT];
    uint32_t first_instance;
    uint16_t instance_count;
    uint16_t selector_count;
    uint32_t step_bytes;
    uint32_t largest_input;
} evplan_system;

typedef struct evplan {
    const ev_application *application;
    evwire_mode mode;
    evplan_tables tables;
    uint16_t system_count;
    bool built;
    evplan_system systems[EV_MAX_SYSTEMS];
} evplan;

typedef struct evplan_args {
    const ev_application *application;
    evwire_mode mode;
    evplan_tables tables;
} evplan_args;

bool evplan_need(const ev_application *application, evplan_counts *counts);
evplan_rc evplan_build(evplan *plan, const evplan_args *args, evwire_report *report);
const char *evplan_result_name(evplan_rc result);
uint16_t evplan_system_count(const evplan *plan);
const evplan_kind *evplan_kind_of(const evplan *plan, uint16_t system, uint16_t kind);
const evplan_ref *evplan_ref_at(const evplan *plan, uint32_t index);
uint16_t evplan_instance_count(const evplan *plan, uint16_t system);
evplan_instance *evplan_instance_at(const evplan *plan, uint16_t system, uint16_t number);
uint16_t evplan_selector_named(const evplan *plan, uint16_t system, const char *name);
const void *evplan_state(const evplan *plan, uint16_t system, uint16_t selector, uint32_t *bytes);
void evplan_clear_states(const evplan *plan, uint16_t system);
uint32_t evplan_step_bytes(const evplan *plan, uint16_t system);
uint32_t evplan_largest_input(const evplan *plan, uint16_t system);
uint64_t evplan_step_bound(const evplan *plan, uint16_t system, uint16_t kind, bool routed);

#endif
