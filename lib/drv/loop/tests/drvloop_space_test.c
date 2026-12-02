#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/drv/loop/tests/fixture.h"

enum { SPACE_LEFT = 100 };

static void t_low_space_is_reported_and_the_next_turn_tries_again(ctest_t *test) {
    fx_reset();
    fx_settings.tick_count = 0;
    CHECK(test, fx_open());
    fake_script(&fake_drivers[0], TOCK, ACT_LEFT, 4);
    fx_space_left(SPACE_LEFT);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_LOW_SPACE);
    CHECK_EQ_I64(test, fx_loop.host_rc, EVHOST_LOW_SPACE);
    CHECK(test, fx_loop.low_space);
    CHECK(test, !fx_loop.stopped);
    CHECK(test, evhost_is_open(&fx_host));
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
    fx_reset();
    fx_settings.tick_count = 0;
    CHECK(test, fx_open());
    fx_space_left(SPACE_LEFT);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    fake_script(&fake_drivers[0], TOCK, ACT_LEFT, 4);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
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
    fx_reset();
    CHECK(test, fx_open());
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    fx_space_left(SPACE_LEFT);
    fx_advance(1000);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_LOW_SPACE);
    CHECK_EQ_I64(test, fx_turns(4, 1000), DRVLOOP_LOW_SPACE);
    CHECK(test, fx_loop.tick_inlet.holding);
    CHECK_EQ_U64(test, fixture_tock.ticks, 1);
    fx_space_back();
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, fixture_tock.ticks, 2);
    CHECK(test, fx_loop.tick_inlet.holding);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK(test, !fx_loop.tick_inlet.holding);
    CHECK_EQ_U64(test, fixture_tock.ticks, 3);
    CHECK_EQ_U64(test, fixture_tock.last_missed, 3);
    CHECK_EQ_U64(test, fixture_tock.seconds, 6);
    CHECK_EQ_U64(test, fixture_tock.bad_ticks, 0);
}

CTEST_SUITE("drvloop_space",
            {"low_space_is_reported_and_the_next_turn_tries_again", t_low_space_is_reported_and_the_next_turn_tries_again},
            {"a_driver_push_below_the_push_mark_is_held_not_lost", t_a_driver_push_below_the_push_mark_is_held_not_lost},
            {"ticks_coalesce_while_space_is_low_and_no_second_is_lost",
             t_ticks_coalesce_while_space_is_low_and_no_second_is_lost})
