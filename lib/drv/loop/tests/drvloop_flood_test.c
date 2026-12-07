#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/drv/loop/tests/fixture.h"

enum { FLOOD_TURNS = 600, DRAIN_TURNS = 32 };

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

static void t_a_tick_reaches_a_flooded_inbox_by_the_second_turn(ctest_t *test) {
    loop_fx_reset();
    CHECK(test, fx_open());
    fake_flood_and_spin(0, TOCK);
    watch_start();
    CHECK_EQ_I64(test, watch_turns(FLOOD_TURNS, 1000), DRVLOOP_OK);
    CHECK(test, fake_drivers[0].floods > FLOOD_TURNS);
    CHECK(test, fake_drivers[0].spins > FLOOD_TURNS);
    check_guarantee_held(test);
    check_every_second_once(test, &fixture_tock);
}

static void t_a_held_tick_goes_in_before_a_take_refills_the_inbox(ctest_t *test) {
    loop_fx_reset();
    fx_settings.ticks[0] = (drv_tick){.system = LONE, .kind = LONE_TICK};
    fx_ring_to(1);
    CHECK(test, fx_open());
    fake_drivers[1].spin = true;
    fake_drivers[1].spin_left = UINT32_MAX;
    CHECK_EQ_I64(test, watch_turn(0), DRVLOOP_OK);
    fake_script(&fake_drivers[1], LONE, ACT_LEFT, 1);
    CHECK_EQ_I64(test, watch_turn(0), DRVLOOP_OK);
    CHECK(test, fx_loop.work_left);
    CHECK_EQ_I64(test, evinbox_count(&loop_fx_host.inboxes[LONE]), LONE_INBOX_INPUTS);
    fx_advance(1000);
    watch_start();
    CHECK_EQ_I64(test, watch_turn(0), DRVLOOP_OK);
    CHECK_EQ_U64(test, fx_watch.held, 1);
    CHECK(test, !fx_loop.tick_inlets[0].holding);
    CHECK(test, drv_inlet_holding(&fake_drivers[1].inlet));
    CHECK_EQ_U64(test, fixture_lone.ticks, 2);
    CHECK_EQ_U64(test, fixture_lone.last_missed, 0);
}

static void t_an_inbox_of_one_takes_a_held_input_only_in_a_turn_with_no_tick(ctest_t *test) {
    loop_fx_reset();
    fx_settings.ticks[0] = (drv_tick){.system = LONE, .kind = LONE_TICK};
    CHECK(test, fx_open());
    fake_drivers[1].flood = true;
    fake_drivers[1].flood_system = LONE;
    CHECK_EQ_I64(test, loop_fx_turns(FLOOD_TURNS, 1000), DRVLOOP_OK);
    CHECK_EQ_U64(test, fixture_lone.asks, 0);
    CHECK_EQ_U64(test, fixture_lone.seconds, FLOOD_TURNS);
    CHECK(test, drv_inlet_holding(&fake_drivers[1].inlet));
    CHECK_EQ_I64(test, loop_fx_turns(1, 0), DRVLOOP_OK);
    CHECK_EQ_U64(test, fixture_lone.asks, 0);
    CHECK_EQ_I64(test, loop_fx_turns(1, 0), DRVLOOP_OK);
    CHECK_EQ_U64(test, fixture_lone.asks, 1);
    CHECK_EQ_U64(test, fixture_lone.seconds, FLOOD_TURNS + 1u);
}

CTEST_SUITE("drvloop_flood",
            {"a_tick_reaches_a_flooded_inbox_by_the_second_turn", t_a_tick_reaches_a_flooded_inbox_by_the_second_turn},
            {"a_held_tick_goes_in_before_a_take_refills_the_inbox", t_a_held_tick_goes_in_before_a_take_refills_the_inbox},
            {"an_inbox_of_one_takes_a_held_input_only_in_a_turn_with_no_tick", t_an_inbox_of_one_takes_a_held_input_only_in_a_turn_with_no_tick})
