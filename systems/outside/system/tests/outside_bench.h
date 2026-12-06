#ifndef SYSTEMS_OUTSIDE_SYSTEM_TESTS_OUTSIDE_BENCH_H
#define SYSTEMS_OUTSIDE_SYSTEM_TESTS_OUTSIDE_BENCH_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evwire/evwire.h"

enum {
    OUTSIDE_BENCH_KINDS = 2048,
    OUTSIDE_BENCH_REFS = 4096,
    OUTSIDE_BENCH_INSTANCES = 128,
    OUTSIDE_BENCH_VENUE = 0,
    OUTSIDE_BENCH_MONEY = 1,
    OUTSIDE_BENCH_OUTSIDE = 2,
    OUTSIDE_BENCH_FRONT = 3,
    OUTSIDE_BENCH_ROUTES = 75,
    OUTSIDE_BENCH_STANDINS = 7,
    OUTSIDE_BENCH_SYSTEMS = 4
};

typedef struct outside_bench_standin {
    ev_module module;
    ev_handler handlers[EV_MAX_HANDLERS];
    ev_emit emits[EV_MAX_EMITS];
    ev_instance instance;
    uint16_t handler_count;
    uint16_t emit_count;
} outside_bench_standin;

typedef struct outside_bench {
    outside_bench_standin standins[OUTSIDE_BENCH_STANDINS];
    ev_subsystem subsystems[OUTSIDE_BENCH_STANDINS];
    ev_system venue;
    ev_system money;
    ev_system front;
    const ev_system *systems[OUTSIDE_BENCH_SYSTEMS];
    ev_application application;
    evplan plan;
    evwire_report report;
    _Alignas(8) evplan_kind kinds[OUTSIDE_BENCH_KINDS];
    _Alignas(8) evplan_ref refs[OUTSIDE_BENCH_REFS];
    _Alignas(8) evplan_instance instances[OUTSIDE_BENCH_INSTANCES];
} outside_bench;

extern const ev_route outside_bench_routes[OUTSIDE_BENCH_ROUTES];

void outside_bench_describe(outside_bench *bench);
evplan_rc outside_bench_build(outside_bench *bench, evwire_mode mode);
const evplan_instance *outside_bench_find(const outside_bench *bench, uint16_t subsystem, const char *module);

#endif
