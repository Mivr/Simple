#ifndef SYSTEMS_DEMO_TALLY_FOREIGN_TESTS_TALLY_FOREIGN_BENCH_H
#define SYSTEMS_DEMO_TALLY_FOREIGN_TESTS_TALLY_FOREIGN_BENCH_H

#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evwire/evwire.h"

enum { TALLY_FOREIGN_BENCH_FRONT = 0, TALLY_FOREIGN_BENCH_TALLY = 1, TALLY_FOREIGN_BENCH_ROUTES = 2 };

typedef struct tally_foreign_bench {
    ev_system tally;
    ev_system front;
    ev_subsystem front_subsystem;
    const ev_system *systems[2];
    ev_route routes[TALLY_FOREIGN_BENCH_ROUTES];
    ev_application alone;
    ev_application pair;
} tally_foreign_bench;

void tally_foreign_bench_describe(tally_foreign_bench *bench);
evwire_finding tally_foreign_bench_check(const ev_application *application, evwire_mode mode, evwire_report *report);

#endif
