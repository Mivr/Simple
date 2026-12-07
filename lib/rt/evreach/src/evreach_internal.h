#ifndef LIB_RT_EVREACH_SRC_EVREACH_INTERNAL_H
#define LIB_RT_EVREACH_SRC_EVREACH_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evwire/evwire.h"

typedef enum { EVREACH_HANDLER = 0, EVREACH_EMIT, EVREACH_FOLD } evreach_form;

typedef struct evreach_row {
    evreach_form form;
    uint16_t kind;
    uint16_t number;
} evreach_row;

typedef struct evreach_walk evreach_walk;

typedef struct evreach_visit {
    evreach_walk *walk;
} evreach_visit;

typedef bool (*evreach_rule)(evreach_walk *walk);
typedef bool (*evreach_visitor)(const evreach_visit *visit);
typedef bool (*evreach_row_rule)(evreach_walk *walk, const evreach_row *row);
typedef bool (*evreach_read_rule)(evreach_walk *walk, const ev_read *read, uint16_t index);
typedef bool (*evreach_ref_rule)(evreach_walk *walk, const ev_kind_ref *ref, uint16_t index);
typedef bool (*evreach_route_rule)(evreach_walk *walk, const ev_route *route, uint16_t index);
typedef bool (*evreach_kind_test)(const evreach_walk *walk, const evreach_row *row, uint16_t kind);

struct evreach_walk {
    const ev_application *application;
    evwire_report report;
    evreach_row_rule row_rule;
    evreach_read_rule read_rule;
    const ev_instance *instance_decl;
    const ev_module *module;
    evwire_place place;
    uint16_t sought;
    bool found;
};

typedef struct evreach_detail {
    uint16_t kind;
    uint16_t other;
    uint64_t bytes;
    uint64_t limit;
} evreach_detail;

void evreach_report_clear(evwire_report *report);
void evreach_walk_start(evreach_walk *walk, const ev_application *application);
bool evreach_fail(evreach_walk *walk, evwire_finding finding, uint16_t kind, uint16_t other);
bool evreach_fail_detail(evreach_walk *walk, evwire_finding finding, const evreach_detail *detail);
bool evreach_route_fail(evreach_walk *walk, uint16_t system, uint16_t kind, uint16_t route);

bool evreach_each_instance(evreach_walk *walk, evreach_visitor visitor);
bool evreach_system_instances(evreach_walk *walk, uint16_t system, evreach_visitor visitor);
bool evreach_instance_rows(const evreach_visit *visit);
bool evreach_each_row(evreach_walk *walk, evreach_row_rule rule);
bool evreach_each_read(evreach_walk *walk, evreach_read_rule rule);
bool evreach_each_input(evreach_walk *walk, evreach_ref_rule rule);
bool evreach_each_route(evreach_walk *walk, evreach_route_rule rule);

const ev_system *evreach_system(const ev_application *application, uint16_t system);
uint16_t evreach_system_count(const ev_application *application);
uint16_t evreach_subsystem_count(const ev_system *system);
uint16_t evreach_route_count(const ev_application *application);
uint16_t evreach_input_count(const ev_system *system);
uint16_t evreach_outlet_count(const ev_system *system);
uint16_t evreach_handler_count(const ev_module *module);
uint16_t evreach_emit_count(const ev_handler *handler);
uint16_t evreach_selector_count(const ev_module *module);
uint16_t evreach_fold_count(const ev_selector *selector);
uint16_t evreach_read_count(const ev_module *module);
uint16_t evreach_bind_count(const ev_instance *instance);
bool evreach_same_name(const char *left, const char *right);

uint16_t evreach_scope_of(uint16_t kind);
uint16_t evreach_row_kind(const evreach_walk *walk, const evreach_row *row, uint16_t nth);
uint16_t evreach_row_first(const evreach_walk *walk, const evreach_row *row, evreach_kind_test test);

bool evreach_routed_from(const ev_application *application, uint16_t system, uint16_t kind);
bool evreach_routed_into(const ev_application *application, uint16_t system, uint16_t kind);
bool evreach_outlet_of(const ev_application *application, uint16_t system, uint16_t kind);
bool evreach_consumed_in(const ev_application *application, uint16_t system, uint16_t kind);

bool evreach_find_unknown_selector(evreach_walk *walk);
bool evreach_find_read_outside(evreach_walk *walk);
bool evreach_find_read_size(evreach_walk *walk);
bool evreach_find_route(evreach_walk *walk);
bool evreach_find_cross_without_link(evreach_walk *walk);
bool evreach_find_no_subscriber(evreach_walk *walk);

#endif
