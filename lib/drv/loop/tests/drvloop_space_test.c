#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/drv/loop/tests/fixture.h"

enum { SPACE_LEFT = 100 };

static void t_low_space_is_reported_and_the_next_turn_tries_again(ctest_t *test) {
    loop_fx_reset();
    fx_settings.tick_count = 0;
    CHECK(test, fx_open());
    fake_script(&fake_drivers[0], TOCK, ACT_LEFT, 4);
    fx_space_left(SPACE_LEFT);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_LOW_SPACE);
    CHECK_EQ_I64(test, fx_loop.host_rc, EVHOST_LOW_SPACE);
    CHECK(test, fx_loop.low_space);
    CHECK(test, !fx_loop.stopped);
    CHECK(test, evhost_is_open(&loop_fx_host));
    CHECK_EQ_U64(test, fixture_tock.asks, 0);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_LOW_SPACE);
    CHECK(test, fake_drivers[0].turns[1].low_space);
    CHECK(test, !fake_drivers[0].turns[0].low_space);
    fx_space_back();
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK(test, fake_drivers[1].turns[2].low_space);
    CHECK(test, !fx_loop.low_space);
    CHECK_EQ_U64(test, fixture_tock.asks, 1);
    CHECK_EQ_U64(test, fake_drivers[0].seen_count, 1);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK(test, !fake_drivers[1].turns[3].low_space);
}

static void t_a_driver_push_below_the_push_mark_is_held_not_lost(ctest_t *test) {
    loop_fx_reset();
    fx_settings.tick_count = 0;
    CHECK(test, fx_open());
    fx_space_left(SPACE_LEFT);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_LOW_SPACE);
    fake_script(&fake_drivers[0], TOCK, ACT_LEFT, 4);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_LOW_SPACE);
    CHECK_EQ_I64(test, fake_drivers[0].last_push, DRV_HELD);
    CHECK(test, drv_inlet_holding(&fake_drivers[0].inlet));
    fx_space_back();
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK(test, drv_inlet_holding(&fake_drivers[0].inlet));
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK(test, !drv_inlet_holding(&fake_drivers[0].inlet));
    CHECK_EQ_U64(test, fixture_tock.ask_sum, 4);
    CHECK_EQ_U64(test, fake_drivers[0].seen_count, 1);
}

static void t_ticks_coalesce_while_space_is_low_and_no_second_is_lost(ctest_t *test) {
    loop_fx_reset();
    CHECK(test, fx_open());
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    fx_space_left(SPACE_LEFT);
    fx_advance(1000);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_LOW_SPACE);
    CHECK_EQ_I64(test, loop_fx_turns(4, 1000), DRVLOOP_LOW_SPACE);
    CHECK(test, fx_loop.tick_inlets[0].holding);
    CHECK_EQ_U64(test, fixture_tock.ticks, 1);
    fx_space_back();
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, fixture_tock.ticks, 2);
    CHECK(test, fx_loop.tick_inlets[0].holding);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK(test, !fx_loop.tick_inlets[0].holding);
    CHECK_EQ_U64(test, fixture_tock.ticks, 3);
    CHECK_EQ_U64(test, fixture_tock.last_missed, 3);
    CHECK_EQ_U64(test, fixture_tock.seconds, 6);
    CHECK_EQ_U64(test, fixture_tock.bad_ticks, 0);
}

static void open_low_with_both_drivers_holding(ctest_t *test) {
    loop_fx_reset();
    fx_settings.tick_count = 0;
    CHECK(test, fx_open());
    fx_space_left(SPACE_LEFT);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_LOW_SPACE);
    CHECK(test, fx_loop.low_space);
    for (uint64_t value = 4; value <= 6; value++) fake_script(&fake_drivers[0], TOCK, ACT_LEFT, value);
    fake_script(&fake_drivers[1], CALM, ACT_QUIET, 9);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_LOW_SPACE);
    CHECK(test, drv_inlet_holding(&fake_drivers[0].inlet));
    CHECK(test, drv_inlet_holding(&fake_drivers[1].inlet));
}

static void t_low_space_is_seen_in_one_turn_with_nothing_ready(ctest_t *test) {
    evhost_space space;
    open_low_with_both_drivers_holding(test);
    CHECK(test, fx_loop.low_space);
    CHECK_EQ_I64(test, fx_loop.host_rc, EVHOST_IDLE);
    CHECK(test, evhost_space_read(&loop_fx_host, &space));
    CHECK(test, space.free_bytes < space.push_mark);
    CHECK(test, !fake_drivers[0].turns[0].low_space);
    CHECK(test, fake_drivers[0].turns[1].low_space);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_LOW_SPACE);
    CHECK(test, fake_drivers[0].turns[2].low_space);
    CHECK(test, fake_drivers[1].turns[2].low_space);
    CHECK(test, evhost_is_open(&loop_fx_host));
    CHECK(test, !fx_loop.stopped);
    CHECK_EQ_U64(test, fixture_tock.asks + fixture_calm.asks, 0);
}

static void t_space_returning_clears_low_space_and_the_held_inputs_go_in_order(ctest_t *test) {
    open_low_with_both_drivers_holding(test);
    fx_space_back();
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK(test, !fx_loop.low_space);
    CHECK(test, fake_drivers[1].turns[2].low_space);
    CHECK(test, drv_inlet_holding(&fake_drivers[0].inlet));
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK(test, !fake_drivers[0].turns[3].low_space);
    CHECK(test, !drv_inlet_holding(&fake_drivers[0].inlet));
    CHECK(test, !drv_inlet_holding(&fake_drivers[1].inlet));
    CHECK_EQ_U64(test, fixture_tock.asks, 3);
    CHECK_EQ_U64(test, fixture_calm.ask_sum, 9);
    CHECK_EQ_U64(test, fake_count(&fake_drivers[0], TOCK, TOCK_LEFT), 3);
    for (uint32_t index = 0; index < 3; index++) CHECK_EQ_U64(test, fake_drivers[0].seen[index].value, 4u + index);
}

CTEST_SUITE("drvloop_space",
            {"low_space_is_reported_and_the_next_turn_tries_again", t_low_space_is_reported_and_the_next_turn_tries_again},
            {"a_driver_push_below_the_push_mark_is_held_not_lost", t_a_driver_push_below_the_push_mark_is_held_not_lost},
            {"ticks_coalesce_while_space_is_low_and_no_second_is_lost",
             t_ticks_coalesce_while_space_is_low_and_no_second_is_lost},
            {"low_space_is_seen_in_one_turn_with_nothing_ready", t_low_space_is_seen_in_one_turn_with_nothing_ready},
            {"space_returning_clears_low_space_and_the_held_inputs_go_in_order",
             t_space_returning_clears_low_space_and_the_held_inputs_go_in_order})
