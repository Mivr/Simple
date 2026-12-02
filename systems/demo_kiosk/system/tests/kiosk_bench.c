#include <string.h>

#include "systems/demo_kiosk/system/kiosk_system.h"
#include "systems/demo_kiosk/system/tests/kiosk_bench.h"

void kiosk_bench_describe(kiosk_bench *bench) {
    memset(bench, 0, sizeof *bench);
    bench->systems[0] = &kiosk_system;
    bench->application = (ev_application){.name = "bench", .systems = bench->systems, .system_count = 1};
}

evwire_finding kiosk_bench_check(const kiosk_bench *bench, evwire_mode mode, evwire_report *report) {
    evwire_args args = {.application = &bench->application, .mode = mode};
    return evwire_check(&args, report);
}

evplan_rc kiosk_bench_build(kiosk_bench *bench, evwire_mode mode, evwire_report *report) {
    evplan_args args = {.application = &bench->application, .mode = mode,
                        .tables = {.kinds = bench->kinds, .kind_cap = KIOSK_BENCH_KINDS, .refs = bench->refs,
                                   .ref_cap = KIOSK_BENCH_REFS, .instances = bench->instances,
                                   .instance_cap = KIOSK_BENCH_INSTANCES}};
    return evplan_build(&bench->plan, &args, report);
}
