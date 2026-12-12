#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/hostsim/tests/asked.h"
#include "lib/sim/hostsim/tests/asked_steps.h"
#include "lib/sim/hostsim/tests/wake.h"

enum { ASKED_BINDING = 0, PERIOD_S = 5, OWED = 3, SECOND_MS = 1000 };

static const hostsim_probe probes[] = {{.module = &asked_module, .probe = &asked_probe}};

static bool started(bool asked, uint32_t owed, uint32_t period_s, bool forget) {
    memset(&wake_given, 0, sizeof wake_given);
    wake_given.asked = asked;
    asked_given = (asked_plan){.owed = owed, .period_s = period_s, .forget = forget};
    return wake_init() && hostsim_start(&wake_sim) == HOSTSIM_RUNNING;
}

static bool gap_now(hostsim_gap *gap) {
    return hostsim_clock_gap(&wake_sim, probes, 1, gap);
}

static void t_the_sim_clock_drives_the_clock_driver(ctest_t *test) {
    uint32_t due;
    CHECK(test, started(true, 0, PERIOD_S, false));
    CHECK_EQ_U64(test, wake_sim.memory.clock.config.mode, DRVCLOCK_ASKED);
    due = drvclock_due(&wake_sim.memory.clock, ASKED_BINDING);
    CHECK(test, due != 0);
    CHECK_EQ_U64(test, asked_desk.acts, 0);
    CHECK_EQ_I64(test, hostsim_run_for(&wake_sim, (uint64_t)(due - hostsim_second(&wake_sim)) * SECOND_MS + 1u),
                 HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, drvclock_last(&wake_sim.memory.clock, ASKED_BINDING), due);
    CHECK_EQ_U64(test, asked_desk.acts, 1);
    CHECK_EQ_U64(test, drvclock_due(&wake_sim.memory.clock, ASKED_BINDING), due + PERIOD_S);
}

static void t_a_settle_runs_the_owed_work_a_second_a_link(ctest_t *test) {
    uint64_t before;
    uint32_t second;
    CHECK(test, started(true, OWED, 0, false));
    second = hostsim_second(&wake_sim);
    CHECK_EQ_I64(test, hostsim_settle(&wake_sim), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, asked_desk.acts, OWED);
    CHECK_EQ_U64(test, hostsim_second(&wake_sim) - second, OWED - 1u);
    CHECK_EQ_U64(test, drvclock_last(&wake_sim.memory.clock, ASKED_BINDING), second + OWED - 1u);
    before = hostsim_now(&wake_sim);
    CHECK_EQ_I64(test, hostsim_settle(&wake_sim), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, hostsim_now(&wake_sim), before);
}

static void t_a_settle_stops_short_of_a_wake_two_seconds_away(ctest_t *test) {
    uint32_t second;
    CHECK(test, started(true, 0, 2, false));
    second = hostsim_second(&wake_sim);
    CHECK_EQ_U64(test, drvclock_due(&wake_sim.memory.clock, ASKED_BINDING), second + 1u);
    CHECK_EQ_I64(test, hostsim_settle(&wake_sim), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, hostsim_second(&wake_sim), second + 1u);
    CHECK_EQ_U64(test, asked_desk.acts, 1);
    CHECK_EQ_U64(test, drvclock_due(&wake_sim.memory.clock, ASKED_BINDING), second + 3u);
}

static void t_a_calm_settle_leaves_a_wake_one_second_away(ctest_t *test) {
    uint32_t second;
    CHECK(test, started(true, 0, 2, false));
    second = hostsim_second(&wake_sim);
    CHECK_EQ_I64(test, hostsim_settle_calm(&wake_sim), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, hostsim_second(&wake_sim), second);
    CHECK_EQ_U64(test, asked_desk.acts, 0);
    CHECK_EQ_U64(test, drvclock_due(&wake_sim.memory.clock, ASKED_BINDING), second + 1u);
}

static void t_a_dense_settle_is_the_quiet_window(ctest_t *test) {
    uint64_t before;
    CHECK(test, started(false, 0, 0, false));
    before = hostsim_now(&wake_sim);
    CHECK_EQ_I64(test, hostsim_settle(&wake_sim), HOSTSIM_RUNNING);
    CHECK(test, hostsim_now(&wake_sim) - before >= HOSTSIM_QUIET_MS);
}

static void t_every_need_asked_for_leaves_no_gap(ctest_t *test) {
    hostsim_gap gap;
    CHECK(test, started(true, 0, PERIOD_S, false));
    CHECK(test, !gap_now(&gap));
    for (uint32_t second = 0; second <= 3u * PERIOD_S; second++) {
        CHECK_EQ_I64(test, hostsim_run_for(&wake_sim, SECOND_MS), HOSTSIM_RUNNING);
        CHECK(test, !gap_now(&gap));
    }
    CHECK_EQ_U64(test, asked_desk.acts, 3);
}

static void t_a_module_that_forgets_its_wake_is_a_gap(ctest_t *test) {
    hostsim_gap gap;
    memset(&gap, 0, sizeof gap);
    CHECK(test, started(true, 0, PERIOD_S, true));
    CHECK(test, !gap_now(&gap));
    CHECK_EQ_I64(test, hostsim_run_for(&wake_sim, (uint64_t)(PERIOD_S + 1) * SECOND_MS), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, asked_desk.acts, 0);
    CHECK(test, gap_now(&gap));
    CHECK_EQ_U64(test, gap.system, 0);
    CHECK_EQ_U64(test, gap.binding, ASKED_BINDING);
    CHECK_EQ_U64(test, gap.need_s, PERIOD_S - 1u);
    CHECK_EQ_U64(test, gap.due_s, 0);
}

static void t_the_check_is_off_in_dense_mode(ctest_t *test) {
    hostsim_gap gap;
    CHECK(test, started(false, 0, PERIOD_S, true));
    CHECK_EQ_I64(test, hostsim_run_for(&wake_sim, (uint64_t)(PERIOD_S + 1) * SECOND_MS), HOSTSIM_RUNNING);
    CHECK(test, !gap_now(&gap));
}

static void t_a_client_reset_is_a_fuzz_step(ctest_t *test) {
    bool held = true;
    CHECK(test, asked_fuzz_open(2, PERIOD_S));
    CHECK(test, asked_fuzz_step(ASKED_STEP_RESET, 9));
    CHECK_EQ_U64(test, asked_counted.resets, 1);
    for (uint8_t step = 0; step < 4u * ASKED_STEPS && held; step++) held = asked_fuzz_step(step, (uint8_t)(step * 7u));
    CHECK(test, held);
    CHECK_EQ_U64(test, asked_counted.resets, 5);
    CHECK_EQ_U64(test, asked_counted.restarts, 4);
    CHECK_EQ_U64(test, asked_counted.gaps, 0);
    CHECK_EQ_I64(test, asked_counted.code, HOSTSIM_RUNNING);
}

CTEST_SUITE("hostsim_asked",
            {"a_client_reset_is_a_fuzz_step", t_a_client_reset_is_a_fuzz_step},
            {"the_sim_clock_drives_the_clock_driver", t_the_sim_clock_drives_the_clock_driver},
            {"a_settle_runs_the_owed_work_a_second_a_link", t_a_settle_runs_the_owed_work_a_second_a_link},
            {"a_settle_stops_short_of_a_wake_two_seconds_away", t_a_settle_stops_short_of_a_wake_two_seconds_away},
            {"a_calm_settle_leaves_a_wake_one_second_away", t_a_calm_settle_leaves_a_wake_one_second_away},
            {"a_dense_settle_is_the_quiet_window", t_a_dense_settle_is_the_quiet_window},
            {"every_need_asked_for_leaves_no_gap", t_every_need_asked_for_leaves_no_gap},
            {"a_module_that_forgets_its_wake_is_a_gap", t_a_module_that_forgets_its_wake_is_a_gap},
            {"the_check_is_off_in_dense_mode", t_the_check_is_off_in_dense_mode})
