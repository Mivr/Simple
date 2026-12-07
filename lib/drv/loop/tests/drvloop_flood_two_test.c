#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/drv/loop/tests/fixture.h"

enum { TWO_TURNS = 400, UNDER_TURNS = 300, UNDER_STEP_MS = 400, DRAIN_TURNS = 32 };

static void check_guarantee_held(ctest_t *test) {
    CHECK_EQ_U64(test, fx_watch.late, 0);
    CHECK(test, fx_watch.held > 0);
    CHECK(test, fx_watch.bounded > 0);
    CHECK_EQ_U64(test, fx_watch.checks, fx_watch.turns);
    CHECK(test, fx_watch.most_steps <= DRVLOOP_RUN_STEPS + FIXTURE_GROUP_STEPS - 1u);
    CHECK(test, drain_quiet(DRAIN_TURNS));
}

static void check_every_second_once(ctest_t *test, const tock_state *state) {
    CHECK_EQ_U64(test, state->seconds, fx_seconds_so_far());
    CHECK_EQ_U64(test, state->ticks, state->seconds);
    CHECK_EQ_U64(test, state->bad_ticks, 0);
}

static void t_ticks_reach_two_flooded_systems_by_the_second_turn(ctest_t *test) {
    loop_fx_reset();
    fx_settings.ticks[fx_settings.tick_count++] = (drv_tick){.system = LONE, .kind = LONE_TICK};
    fx_ring_to(1);
    CHECK(test, fx_open());
    fake_flood_and_spin(0, TOCK);
    fake_flood_and_spin(1, LONE);
    watch_start();
    CHECK_EQ_I64(test, watch_turns(TWO_TURNS, 1000), DRVLOOP_OK);
    check_guarantee_held(test);
    check_every_second_once(test, &fixture_tock);
    check_every_second_once(test, &fixture_lone);
}

static void t_turns_under_a_second_apart_give_ticks_with_missed_0(ctest_t *test) {
    loop_fx_reset();
    CHECK(test, fx_open());
    fake_flood_and_spin(0, TOCK);
    watch_start();
    CHECK_EQ_I64(test, watch_turns(UNDER_TURNS, UNDER_STEP_MS), DRVLOOP_OK);
    check_guarantee_held(test);
    check_every_second_once(test, &fixture_tock);
    CHECK_EQ_U64(test, fixture_tock.seconds, UNDER_TURNS * UNDER_STEP_MS / 1000u + 1u);
}

CTEST_SUITE("drvloop_flood_two",
            {"ticks_reach_two_flooded_systems_by_the_second_turn", t_ticks_reach_two_flooded_systems_by_the_second_turn},
            {"turns_under_a_second_apart_give_ticks_with_missed_0", t_turns_under_a_second_apart_give_ticks_with_missed_0})
