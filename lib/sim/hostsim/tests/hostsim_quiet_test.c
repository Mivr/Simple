#include <stdbool.h>
#include <stdint.h>

#include "apps/club/app/club_app.h"
#include "apps/club/app/tests/club_disk.h"
#include "ctest/ctest.h"
#include "lib/sim/hostsim/tests/fixture.h"
#include "lib/sim/hostsim/tests/asked.h"
#include "lib/sim/hostsim/tests/j1.h"
#include "lib/sim/hostsim/tests/wake.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"

enum { POINTS = 10, LATER_MS = 60000, RUN_MS = 5000, LONG_RUN_MS = 10000, CALLS = 3, FAR_S = 3600, NEAR_S = 1, SECOND_MS = 1000 };

typedef struct quiet_point {
    int64_t code;
    uint64_t now_ms;
    uint64_t turns;
} quiet_point;

static const quiet_point PINNED[POINTS] = {
    {HOSTSIM_RUNNING, 7000, 6},  {HOSTSIM_RUNNING, 9000, 11}, {HOSTSIM_RUNNING, 11000, 15}, {HOSTSIM_RUNNING, 78000, 150},
    {HOSTSIM_RUNNING, 7000, 6},  {HOSTSIM_RUNNING, 9000, 11}, {HOSTSIM_RUNNING, 21000, 35}, {HOSTSIM_RUNNING, 9000, 18},
    {HOSTSIM_RUNNING, 21000, 42}, {HOSTSIM_RUNNING, 29000, 58}};

static const root_config club_config = {
    .host = &club_host,
    .program = "clubd",
    .bindings = club_bindings,
    .check = club_check,
    .binding_count = CLUB_BINDINGS,
    .front = CLUB_FRONT,
    .issuer_kind = MCP_SIGNIN_ISSUER,
    .keys_selector = "signin.keys",
    .endpoints_selector = "endpoints.table",
};

static hostsim club_sim;
static quiet_point seen[POINTS];
static uint32_t seen_count;

static void mark(hostsim *sim) {
    int code = hostsim_quiesce(sim);
    if (seen_count >= POINTS) return;
    seen[seen_count] = (quiet_point){.code = code, .now_ms = hostsim_now(sim), .turns = sim->turns};
    seen_count++;
}

static void fixture_points(void) {
    if (!fix_init() || fix_start() != HOSTSIM_RUNNING) return;
    mark(&fix_sim);
    for (uint32_t index = 0; index < CALLS; index++) (void)fix_call(hostsim_now(&fix_sim), NULL);
    mark(&fix_sim);
    (void)fix_call(hostsim_now(&fix_sim) + LATER_MS, NULL);
    mark(&fix_sim);
    (void)hostsim_run_for(&fix_sim, LATER_MS + RUN_MS);
    mark(&fix_sim);
    (void)hostsim_stop(&fix_sim);
}

static void j1_points(void) {
    if (!j1_init() || hostsim_start(&j1_sim) != HOSTSIM_RUNNING) return;
    mark(&j1_sim);
    (void)j1_call("alpha", NULL);
    mark(&j1_sim);
    (void)hostsim_run_for(&j1_sim, LONG_RUN_MS);
    mark(&j1_sim);
    (void)hostsim_stop(&j1_sim);
}

static void club_points(void) {
    hostsim_config given = {.root = &club_config};
    if (!club_disk_ready(&given)) return;
    if (!hostsim_init(&club_sim, &given) || hostsim_serve_keys(&club_sim) != 1) return;
    if (hostsim_start(&club_sim) != HOSTSIM_RUNNING) return;
    mark(&club_sim);
    (void)hostsim_run_for(&club_sim, LONG_RUN_MS);
    mark(&club_sim);
    (void)hostsim_run_for(&club_sim, RUN_MS + 1u);
    mark(&club_sim);
    (void)hostsim_stop(&club_sim);
}

static void t_quiesce_under_a_dense_clock_lands_on_the_pinned_points(ctest_t *test) {
    seen_count = 0;
    fixture_points();
    j1_points();
    club_points();
    CHECK_EQ_U64(test, seen_count, POINTS);
    for (uint32_t index = 0; index < seen_count; index++) {
        CHECK_EQ_I64(test, seen[index].code, PINNED[index].code);
        CHECK_EQ_U64(test, seen[index].now_ms, PINNED[index].now_ms);
        CHECK_EQ_U64(test, seen[index].turns, PINNED[index].turns);
    }
}

static int wake_quiesce(wake_plan plan) {
    wake_given = plan;
    if (!wake_init() || hostsim_start(&wake_sim) != HOSTSIM_RUNNING) return HOSTSIM_CRASHED;
    return hostsim_quiesce(&wake_sim);
}

static int asked_settle(wake_plan plan, asked_plan asked) {
    wake_given = plan;
    wake_given.asked = true;
    asked_given = asked;
    if (!wake_init() || hostsim_start(&wake_sim) != HOSTSIM_RUNNING) return HOSTSIM_CRASHED;
    return hostsim_settle(&wake_sim);
}

static uint32_t due_now(void) {
    return drvclock_due(&wake_sim.memory.clock, 0);
}

static void t_a_pending_wake_keeps_the_system_from_being_quiet(ctest_t *test) {
    CHECK_EQ_I64(test, asked_settle((wake_plan){0}, (asked_plan){.period_s = NEAR_S}), HOSTSIM_NOT_QUIET);
    CHECK(test, asked_desk.acts > 2);
    CHECK(test, due_now() != 0);
    CHECK_EQ_U64(test, hostsim_stop(&wake_sim), ROOT_EXIT_OK);
}

static void t_without_wakes_the_same_system_is_quiet(ctest_t *test) {
    CHECK_EQ_I64(test, asked_settle((wake_plan){0}, (asked_plan){0}), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, asked_desk.acts, 0);
    CHECK_EQ_U64(test, due_now(), 0);
    CHECK_EQ_U64(test, hostsim_stop(&wake_sim), ROOT_EXIT_OK);
}

static void t_a_wake_that_is_not_yet_due_does_not_keep_it_busy(ctest_t *test) {
    uint64_t began;
    CHECK_EQ_I64(test, asked_settle((wake_plan){0}, (asked_plan){0}), HOSTSIM_RUNNING);
    began = hostsim_now(&wake_sim);
    CHECK_EQ_U64(test, hostsim_stop(&wake_sim), ROOT_EXIT_OK);
    CHECK_EQ_I64(test, asked_settle((wake_plan){0}, (asked_plan){.period_s = FAR_S}), HOSTSIM_RUNNING);
    CHECK(test, hostsim_now(&wake_sim) - began < SECOND_MS);
    CHECK_EQ_U64(test, due_now(), hostsim_second(&wake_sim) + FAR_S - 1u);
    CHECK_EQ_U64(test, asked_desk.acts, 0);
    CHECK_EQ_U64(test, hostsim_stop(&wake_sim), ROOT_EXIT_OK);
}

static void t_a_refusal_to_the_clock_delays_the_quiet(ctest_t *test) {
    uint64_t plain_ms;
    uint32_t owed_s;
    CHECK_EQ_I64(test, asked_settle((wake_plan){0}, (asked_plan){.owed = 1}), HOSTSIM_RUNNING);
    plain_ms = hostsim_now(&wake_sim);
    owed_s = hostsim_second(&wake_sim);
    CHECK_EQ_U64(test, hostsim_stop(&wake_sim), ROOT_EXIT_OK);
    CHECK_EQ_I64(test, asked_settle((wake_plan){.refuse = true, .refuse_at_s = owed_s}, (asked_plan){.owed = 1}),
                 HOSTSIM_RUNNING);
    CHECK(test, hostsim_now(&wake_sim) > plain_ms);
    CHECK_EQ_U64(test, due_now(), 0);
    CHECK_EQ_U64(test, hostsim_stop(&wake_sim), ROOT_EXIT_OK);
}

static void t_wakes_and_refusals_leave_a_dense_quiesce_unchanged(ctest_t *test) {
    uint64_t plain_ms;
    CHECK_EQ_I64(test, wake_quiesce((wake_plan){.after_s = 0}), HOSTSIM_RUNNING);
    plain_ms = hostsim_now(&wake_sim);
    CHECK_EQ_U64(test, hostsim_stop(&wake_sim), ROOT_EXIT_OK);
    CHECK_EQ_I64(test, wake_quiesce((wake_plan){.after_s = NEAR_S, .every_tick = true}), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, hostsim_now(&wake_sim), plain_ms);
    CHECK(test, due_now() != 0);
    CHECK_EQ_U64(test, hostsim_stop(&wake_sim), ROOT_EXIT_OK);
    CHECK_EQ_I64(test, wake_quiesce((wake_plan){.refuse = true, .refuse_at_s = 1}), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, hostsim_now(&wake_sim), plain_ms);
    CHECK_EQ_U64(test, hostsim_stop(&wake_sim), ROOT_EXIT_OK);
}

CTEST_SUITE("hostsim_quiet",
            {"quiesce_under_a_dense_clock_lands_on_the_pinned_points", t_quiesce_under_a_dense_clock_lands_on_the_pinned_points},
            {"a_pending_wake_keeps_the_system_from_being_quiet", t_a_pending_wake_keeps_the_system_from_being_quiet},
            {"without_wakes_the_same_system_is_quiet", t_without_wakes_the_same_system_is_quiet},
            {"a_wake_that_is_not_yet_due_does_not_keep_it_busy", t_a_wake_that_is_not_yet_due_does_not_keep_it_busy},
            {"a_refusal_to_the_clock_delays_the_quiet", t_a_refusal_to_the_clock_delays_the_quiet},
            {"wakes_and_refusals_leave_a_dense_quiesce_unchanged", t_wakes_and_refusals_leave_a_dense_quiesce_unchanged})
