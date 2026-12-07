#ifndef APPS_DEMO_APP_TESTS_DEMO_BENCH_H
#define APPS_DEMO_APP_TESTS_DEMO_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/demo/app/demo_app.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evreach/evreach.h"
#include "lib/rt/evwire/evwire.h"

enum { DEMO_BENCH_SYSTEMS = 2, DEMO_BENCH_ROUTES = 4 };

typedef struct demo_bench {
    const ev_system *systems[DEMO_BENCH_SYSTEMS];
    ev_route routes[DEMO_BENCH_ROUTES];
    ev_application application;
    evplan plan;
    _Alignas(8) evplan_kind kinds[DEMO_PLAN_KINDS];
    _Alignas(8) evplan_ref refs[DEMO_PLAN_REFS];
    _Alignas(8) evplan_instance instances[DEMO_PLAN_INSTANCES];
} demo_bench;

void demo_bench_describe(demo_bench *bench);
void demo_bench_remove_route(demo_bench *bench, uint16_t index);
void demo_bench_swap_systems(demo_bench *bench, bool renumber_routes);
evwire_finding demo_bench_check(const demo_bench *bench, evwire_mode mode, evwire_report *report);
evplan_rc demo_bench_build(demo_bench *bench, evwire_mode mode, evwire_report *report);

#endif
