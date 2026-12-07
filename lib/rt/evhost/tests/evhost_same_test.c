#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evhost/src/evhost_internal.h"
#include "lib/rt/evhost/tests/kit.h"
#include "lib/rt/evhost/tests/pair.h"
#include "lib/rt/evhost/tests/wide.h"
#include "lib/rt/evstep/evstep.h"

enum { SAME_AREA_BYTES = 131072, SAME_SCRATCH_BYTES = 4096, SAME_SEQ = 1 };

typedef struct start_case {
    uint16_t system;
    uint16_t kind;
    bool routed;
} start_case;

typedef struct same_tally {
    uint32_t cases;
    uint32_t mismatches;
    uint32_t bounded;
} same_tally;

static _Alignas(8) unsigned char area_bytes[SAME_AREA_BYTES];
static _Alignas(8) unsigned char scratch[SAME_SCRATCH_BYTES];
static _Alignas(8) const unsigned char payload[EV_ALIGN] = {0};

static bool host_fits(const start_case *start, uint32_t room) {
    evhost_group group;
    evhost_group_start(&group, &kit_host);
    group.area.used = 0;
    group.area.cap = room;
    return evhost_group_fits(&group, start->system, start->kind, start->routed);
}

static evstep_rc engine_run(const start_case *start, uint32_t room) {
    evstep_engine engine = {.plan = &kit_host.plan, .scratch = scratch, .scratch_bytes = sizeof scratch,
                            .check_states = false, .blobs = NULL, .blob_context = NULL};
    rawfile_origin origin = {.system = (uint16_t)((start->system + 1u) % kit_host.plan.system_count + 1u), .seq = 1,
                             .offset = 0};
    evstep_input input = {.system = start->system, .stored = false, .origin = start->routed ? &origin : NULL,
                          .payload = payload};
    evstep_area area = {.bytes = area_bytes, .used = 0, .cap = room};
    evstep_result result;
    input.head = (ev_head){.len = 0, .kind = start->kind, .reserved = 0, .seq = SAME_SEQ, .cause = 0, .time_us = 0};
    memset(area_bytes, 0, sizeof area_bytes);
    return evstep_run(&engine, &input, &area, &result);
}

static void compare(const start_case *start, same_tally *tally) {
    uint32_t reservation = evstep_reservation(&kit_host.plan, start->system, start->kind, start->routed);
    evstep_rc wider = engine_run(start, reservation);
    bool same = reservation > 0 && reservation <= SAME_AREA_BYTES;
    same = same && !host_fits(start, reservation - 1u) && host_fits(start, reservation);
    same = same && engine_run(start, reservation - 1u) == EVSTEP_NO_ROOM;
    same = same && wider != EVSTEP_NO_ROOM && wider != EVSTEP_ARG;
    tally->cases++;
    tally->mismatches += same ? 0u : 1u;
    tally->bounded += reservation < evplan_step_bytes(&kit_host.plan, start->system) ? 1u : 0u;
}

static void compare_system(uint16_t system, same_tally *tally) {
    const evplan_system *layout = &kit_host.plan.systems[system];
    for (uint16_t scope = 0; scope < EV_SCOPE_COUNT; scope++) {
        for (uint16_t index = 0; index < layout->scope_entries[scope]; index++) {
            start_case local = {.system = system, .kind = (uint16_t)(scope * EV_SCOPE_KINDS + index), .routed = false};
            start_case routed = {.system = system, .kind = local.kind, .routed = true};
            compare(&local, tally);
            compare(&routed, tally);
        }
    }
}

static same_tally compare_application(ctest_t *test, const ev_application *application) {
    same_tally tally = {0, 0, 0};
    evhost_config config;
    kit_reset();
    wide_reset();
    config = kit_config(application);
    CHECK_EQ_I64(test, kit_open(&config, NULL), EVHOST_OK);
    for (uint16_t system = 0; system < kit_host.plan.system_count; system++) compare_system(system, &tally);
    evhost_close(&kit_host);
    return tally;
}

static void t_the_host_and_the_engine_reserve_the_same_bytes(ctest_t *test) {
    const ev_application *const applications[] = {&wide_application, &pair_application, &pair_roomy_application};
    for (uint32_t index = 0; index < sizeof applications / sizeof applications[0]; index++) {
        same_tally tally = compare_application(test, applications[index]);
        CHECK(test, tally.cases > 8);
        CHECK(test, tally.bounded > 2);
        CHECK_EQ_U64(test, tally.mismatches, 0);
    }
}

CTEST_SUITE("evhost_same",
            {"the_host_and_the_engine_reserve_the_same_bytes", t_the_host_and_the_engine_reserve_the_same_bytes})
