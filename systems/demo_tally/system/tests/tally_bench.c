#include <string.h>

#include "systems/demo_tally/system/tally_system.h"
#include "systems/demo_tally/system/tests/tally_bench.h"

void tally_bench_describe(tally_bench *bench) {
    memset(bench, 0, sizeof *bench);
    bench->systems[0] = &tally_system;
    bench->application = (ev_application){.name = "bench", .systems = bench->systems, .system_count = 1};
}

evwire_finding tally_bench_check(const tally_bench *bench, evwire_mode mode, evwire_report *report) {
    evwire_args args = {.application = &bench->application, .mode = mode};
    return evwire_check(&args, report);
}

evplan_rc tally_bench_build(tally_bench *bench, evwire_mode mode, evwire_report *report) {
    evplan_args args = {.application = &bench->application, .mode = mode,
                        .tables = {.kinds = bench->kinds, .kind_cap = TALLY_BENCH_KINDS, .refs = bench->refs,
                                   .ref_cap = TALLY_BENCH_REFS, .instances = bench->instances,
                                   .instance_cap = TALLY_BENCH_INSTANCES}};
    return evplan_build(&bench->plan, &args, report);
}
