#ifndef APPS_CLUB_APP_TESTS_CLUB_BENCH_H
#define APPS_CLUB_APP_TESTS_CLUB_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/club/app/club_app.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evreach/evreach.h"
#include "lib/rt/evwire/evwire.h"

enum { CLUB_BENCH_SYSTEMS = CLUB_SYSTEMS };

typedef struct club_bench {
    const ev_system *systems[CLUB_BENCH_SYSTEMS];
    ev_route routes[CLUB_ROUTES];
    ev_application application;
    evplan plan;
    _Alignas(8) evplan_kind kinds[CLUB_PLAN_KINDS];
    _Alignas(8) evplan_ref refs[CLUB_PLAN_REFS];
    _Alignas(8) evplan_instance instances[CLUB_PLAN_INSTANCES];
} club_bench;

void club_bench_describe(club_bench *bench);
void club_bench_remove_route(club_bench *bench, uint16_t index);
evwire_finding club_bench_check(const club_bench *bench, evwire_mode mode, evwire_report *report);
evplan_rc club_bench_build(club_bench *bench, evwire_mode mode, evwire_report *report);

#endif
