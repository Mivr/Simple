#include <string.h>

#include "apps/club/app/tests/club_bench.h"

void club_bench_describe(club_bench *bench) {
    memset(bench, 0, sizeof *bench);
    for (uint16_t system = 0; system < club_application.system_count; system++) {
        bench->systems[system] = club_application.systems[system];
    }
    memcpy(bench->routes, club_application.routes, club_application.route_count * sizeof bench->routes[0]);
    bench->application = club_application;
    bench->application.systems = bench->systems;
    bench->application.routes = bench->routes;
}

void club_bench_remove_route(club_bench *bench, uint16_t index) {
    for (uint16_t route = index; route + 1u < bench->application.route_count; route++) {
        bench->routes[route] = bench->routes[route + 1];
    }
    bench->application.route_count--;
}

evwire_finding club_bench_check(const club_bench *bench, evwire_mode mode, evwire_report *report) {
    evwire_args args = {.application = &bench->application, .mode = mode};
    return evreach_check(&args, report);
}

evplan_rc club_bench_build(club_bench *bench, evwire_mode mode, evwire_report *report) {
    evplan_args args = {.application = &bench->application, .mode = mode,
                        .tables = {.kinds = bench->kinds, .kind_cap = CLUB_PLAN_KINDS, .refs = bench->refs,
                                   .ref_cap = CLUB_PLAN_REFS, .instances = bench->instances,
                                   .instance_cap = CLUB_PLAN_INSTANCES}};
    return evplan_build(&bench->plan, &args, report);
}
