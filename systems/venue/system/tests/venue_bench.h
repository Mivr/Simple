#ifndef SYSTEMS_VENUE_SYSTEM_TESTS_VENUE_BENCH_H
#define SYSTEMS_VENUE_SYSTEM_TESTS_VENUE_BENCH_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evwire/evwire.h"

enum {
    VENUE_BENCH_KINDS = 512,
    VENUE_BENCH_REFS = 1024,
    VENUE_BENCH_INSTANCES = 64,
    VENUE_BENCH_VENUE = 0,
    VENUE_BENCH_FRONT = 1,
    VENUE_BENCH_MONEY = 2,
    VENUE_BENCH_ROUTES = 7
};

typedef struct venue_bench {
    ev_system front;
    ev_subsystem front_subsystems[2];
    ev_system money;
    ev_subsystem money_subsystems[2];
    const ev_system *systems[3];
    ev_route routes[VENUE_BENCH_ROUTES];
    ev_application alone;
    ev_application pair;
    evplan plan;
    evwire_report report;
    _Alignas(8) evplan_kind kinds[VENUE_BENCH_KINDS];
    _Alignas(8) evplan_ref refs[VENUE_BENCH_REFS];
    _Alignas(8) evplan_instance instances[VENUE_BENCH_INSTANCES];
} venue_bench;

void venue_bench_describe(venue_bench *bench);
evplan_rc venue_bench_build(venue_bench *bench, const ev_application *application, evwire_mode mode);
const evplan_instance *venue_bench_find(const venue_bench *bench, uint16_t subsystem, const char *module);

#endif
