#ifndef SYSTEMS_DEMO_TALLY_SYSTEM_TESTS_SERVED_BENCH_H
#define SYSTEMS_DEMO_TALLY_SYSTEM_TESTS_SERVED_BENCH_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evwire/evwire.h"

enum {
    SERVED_BENCH_KINDS = 128,
    SERVED_BENCH_REFS = 256,
    SERVED_BENCH_INSTANCES = 32,
    SERVED_BENCH_FRONT = 0,
    SERVED_BENCH_TALLY = 1,
    SERVED_BENCH_ROUTES = 2
};

typedef struct served_bench {
    ev_system front;
    ev_subsystem front_subsystem;
    const ev_system *systems[2];
    ev_route routes[SERVED_BENCH_ROUTES];
    ev_application alone;
    ev_application pair;
    evplan plan;
    _Alignas(8) evplan_kind kinds[SERVED_BENCH_KINDS];
    _Alignas(8) evplan_ref refs[SERVED_BENCH_REFS];
    _Alignas(8) evplan_instance instances[SERVED_BENCH_INSTANCES];
} served_bench;

void served_bench_describe(served_bench *bench);
evplan_rc tally_served_bench_build(served_bench *bench, const ev_application *application, evwire_mode mode);

#endif
