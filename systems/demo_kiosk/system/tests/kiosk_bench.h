#ifndef SYSTEMS_DEMO_KIOSK_SYSTEM_TESTS_KIOSK_BENCH_H
#define SYSTEMS_DEMO_KIOSK_SYSTEM_TESTS_KIOSK_BENCH_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evwire/evwire.h"

enum { KIOSK_BENCH_KINDS = 16, KIOSK_BENCH_REFS = 64, KIOSK_BENCH_INSTANCES = 4, KIOSK_BENCH_SYSTEM = 0 };

typedef struct kiosk_bench {
    const ev_system *systems[1];
    ev_application application;
    evplan plan;
    _Alignas(8) evplan_kind kinds[KIOSK_BENCH_KINDS];
    _Alignas(8) evplan_ref refs[KIOSK_BENCH_REFS];
    _Alignas(8) evplan_instance instances[KIOSK_BENCH_INSTANCES];
} kiosk_bench;

void kiosk_bench_describe(kiosk_bench *bench);
evwire_finding kiosk_bench_check(const kiosk_bench *bench, evwire_mode mode, evwire_report *report);
evplan_rc kiosk_bench_build(kiosk_bench *bench, evwire_mode mode, evwire_report *report);

#endif
