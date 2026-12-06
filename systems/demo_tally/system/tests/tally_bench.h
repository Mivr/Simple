#ifndef SYSTEMS_DEMO_TALLY_SYSTEM_TESTS_TALLY_BENCH_H
#define SYSTEMS_DEMO_TALLY_SYSTEM_TESTS_TALLY_BENCH_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evwire/evwire.h"

enum { TALLY_BENCH_KINDS = 17, TALLY_BENCH_REFS = 32, TALLY_BENCH_INSTANCES = 4, TALLY_BENCH_SYSTEM = 0 };

typedef struct tally_bench {
    const ev_system *systems[1];
    ev_application application;
    evplan plan;
    _Alignas(8) evplan_kind kinds[TALLY_BENCH_KINDS];
    _Alignas(8) evplan_ref refs[TALLY_BENCH_REFS];
    _Alignas(8) evplan_instance instances[TALLY_BENCH_INSTANCES];
} tally_bench;

void tally_bench_describe(tally_bench *bench);
evwire_finding tally_bench_check(const tally_bench *bench, evwire_mode mode, evwire_report *report);
evplan_rc tally_bench_build(tally_bench *bench, evwire_mode mode, evwire_report *report);

#endif
