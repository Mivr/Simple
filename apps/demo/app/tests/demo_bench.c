#include <string.h>

#include "apps/demo/app/tests/demo_bench.h"

void demo_bench_describe(demo_bench *bench) {
    memset(bench, 0, sizeof *bench);
    for (uint16_t system = 0; system < demo_application.system_count; system++) {
        bench->systems[system] = demo_application.systems[system];
    }
    memcpy(bench->routes, demo_application.routes, demo_application.route_count * sizeof bench->routes[0]);
    bench->application = demo_application;
    bench->application.systems = bench->systems;
    bench->application.routes = bench->routes;
}

void demo_bench_remove_route(demo_bench *bench, uint16_t index) {
    for (uint16_t route = index; route + 1u < bench->application.route_count; route++) {
        bench->routes[route] = bench->routes[route + 1];
    }
    bench->application.route_count--;
}

void demo_bench_swap_systems(demo_bench *bench, bool renumber_routes) {
    const ev_system *first = bench->systems[0];
    bench->systems[0] = bench->systems[1];
    bench->systems[1] = first;
    if (!renumber_routes) return;
    for (uint16_t route = 0; route < bench->application.route_count; route++) {
        bench->routes[route].from = (uint16_t)(1 - bench->routes[route].from);
        bench->routes[route].into = (uint16_t)(1 - bench->routes[route].into);
    }
}

evwire_finding demo_bench_check(const demo_bench *bench, evwire_mode mode, evwire_report *report) {
    evwire_args args = {.application = &bench->application, .mode = mode};
    return evreach_check(&args, report);
}

evplan_rc demo_bench_build(demo_bench *bench, evwire_mode mode, evwire_report *report) {
    evplan_args args = {.application = &bench->application, .mode = mode,
                        .tables = {.kinds = bench->kinds, .kind_cap = DEMO_PLAN_KINDS, .refs = bench->refs,
                                   .ref_cap = DEMO_PLAN_REFS, .instances = bench->instances,
                                   .instance_cap = DEMO_PLAN_INSTANCES}};
    return evplan_build(&bench->plan, &args, report);
}
