#ifndef SYSTEMS_OUTSIDE_SYSTEM_TESTS_MONEY_BENCH_H
#define SYSTEMS_OUTSIDE_SYSTEM_TESTS_MONEY_BENCH_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evwire/evwire.h"

enum {
    MONEY_BENCH_KINDS = 4096,
    MONEY_BENCH_REFS = 16384,
    MONEY_BENCH_INSTANCES = 256,
    MONEY_BENCH_VENUE = 0,
    MONEY_BENCH_MONEY = 1,
    MONEY_BENCH_OUTSIDE = 2,
    MONEY_BENCH_FRONT = 3,
    MONEY_BENCH_ROUTES = 71,
    MONEY_BENCH_STANDINS = 8,
    MONEY_BENCH_SYSTEMS = 4
};

typedef struct money_bench_standin {
    ev_module module;
    ev_handler handlers[EV_MAX_HANDLERS];
    ev_emit emits[EV_MAX_EMITS];
    ev_instance instance;
    uint16_t handler_count;
    uint16_t emit_count;
} money_bench_standin;

typedef struct money_bench {
    money_bench_standin standins[MONEY_BENCH_STANDINS];
    ev_subsystem subsystems[MONEY_BENCH_STANDINS];
    ev_system venue;
    ev_system outside;
    ev_system front;
    const ev_system *systems[MONEY_BENCH_SYSTEMS];
    ev_application application;
    evplan plan;
    evwire_report report;
    _Alignas(8) evplan_kind kinds[MONEY_BENCH_KINDS];
    _Alignas(8) evplan_ref refs[MONEY_BENCH_REFS];
    _Alignas(8) evplan_instance instances[MONEY_BENCH_INSTANCES];
} money_bench;

extern const ev_route money_bench_routes[MONEY_BENCH_ROUTES];

void money_bench_describe(money_bench *bench);
evplan_rc money_bench_build(money_bench *bench, evwire_mode mode);
const evplan_instance *money_bench_find(const money_bench *bench, uint16_t subsystem, const char *module);

#endif
