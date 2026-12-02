#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/drv/loop/tests/fixture.h"

static void t_one_tick_per_second_into_each_system_that_declares_it(ctest_t *test) {
    fx_reset();
    CHECK(test, fx_open());
    CHECK_EQ_I64(test, fx_turns(3, 1000), DRVLOOP_OK);
    CHECK_EQ_U64(test, fixture_tock.ticks, 3);
    CHECK_EQ_U64(test, fixture_tock.seconds, 3);
    CHECK_EQ_U64(test, fixture_calm.inputs, 0);
    CHECK_EQ_U64(test, fixture_echo.ticks, 0);
    CHECK_EQ_I64(test, fixture_tock.last_time_us, (int64_t)(FIXTURE_WALL_SECONDS + 2) * 1000000);
}

static void t_every_tick_binding_gets_its_own_ticks(ctest_t *test) {
    fx_reset();
    fx_settings.ticks[fx_settings.tick_count++] = (drv_tick){.system = ECHO, .kind = ECHO_TICK};
    CHECK(test, fx_open());
    CHECK_EQ_I64(test, fx_turns(5, 1000), DRVLOOP_OK);
    CHECK_EQ_U64(test, fixture_tock.ticks, 5);
    CHECK_EQ_U64(test, fixture_echo.ticks, 5);
    CHECK_EQ_U64(test, fixture_calm.inputs, 0);
}

static void t_a_step_of_zero_gives_no_tick(ctest_t *test) {
    fx_reset();
    CHECK(test, fx_open());
    CHECK_EQ_I64(test, fx_turns(5, 0), DRVLOOP_OK);
    CHECK_EQ_U64(test, fixture_tock.ticks, 1);
}

static void t_a_fraction_of_a_second_repeatedly_ticks_once_per_whole_second(ctest_t *test) {
    fx_reset();
    CHECK(test, fx_open());
    CHECK_EQ_I64(test, fx_turns(10, 400), DRVLOOP_OK);
    CHECK_EQ_U64(test, fixture_tock.ticks, 4);
    CHECK_EQ_U64(test, fixture_tock.seconds, 4);
    CHECK_EQ_I64(test, fx_turns(1, 0), DRVLOOP_OK);
    CHECK_EQ_U64(test, fixture_tock.ticks, 5);
}

static void t_a_step_of_one_and_of_two_seconds_gives_one_and_two_ticks(ctest_t *test) {
    fx_reset();
    CHECK(test, fx_open());
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    fx_advance(1000);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, fixture_tock.ticks, 2);
    fx_advance(2000);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, fixture_tock.ticks, 4);
    CHECK_EQ_U64(test, fixture_tock.seconds, 4);
    CHECK_EQ_U64(test, fixture_tock.last_missed, 0);
}

static void t_many_seconds_fill_the_inbox_and_the_rest_ride_on_the_held_tick(ctest_t *test) {
    fx_reset();
    CHECK(test, fx_open());
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    fx_advance(10000);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, fixture_tock.ticks, 1 + FIXTURE_INBOX_INPUTS);
    CHECK(test, fx_loop.tick_inlet.holding);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK(test, !fx_loop.tick_inlet.holding);
    CHECK_EQ_U64(test, fixture_tock.ticks, 2 + FIXTURE_INBOX_INPUTS);
    CHECK_EQ_U64(test, fixture_tock.last_missed, 10 - FIXTURE_INBOX_INPUTS - 1);
    CHECK_EQ_U64(test, fixture_tock.seconds, 11);
    CHECK_EQ_U64(test, fixture_tock.bad_ticks, 0);
}

static void t_seconds_up_to_the_inbox_size_are_ticks_and_one_more_is_held(ctest_t *test) {
    fx_reset();
    CHECK(test, fx_open());
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    fx_advance(FIXTURE_INBOX_INPUTS * 1000u);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK(test, !fx_loop.tick_inlet.holding);
    CHECK_EQ_U64(test, fixture_tock.ticks, 1 + FIXTURE_INBOX_INPUTS);
    fx_advance((FIXTURE_INBOX_INPUTS + 1u) * 1000u);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK(test, fx_loop.tick_inlet.holding);
    CHECK_EQ_U64(test, fixture_tock.ticks, 1 + 2 * FIXTURE_INBOX_INPUTS);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, fixture_tock.ticks, 2 + 2 * FIXTURE_INBOX_INPUTS);
    CHECK_EQ_U64(test, fixture_tock.last_missed, 0);
    CHECK_EQ_U64(test, fixture_tock.seconds, 2 + 2 * FIXTURE_INBOX_INPUTS);
}

static void t_a_held_tick_blocks_the_other_bindings_which_keep_their_seconds(ctest_t *test) {
    fx_reset();
    fx_settings.ticks[fx_settings.tick_count++] = (drv_tick){.system = ECHO, .kind = ECHO_TICK};
    CHECK(test, fx_open());
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    fx_advance(5000);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, fixture_tock.ticks, 1 + FIXTURE_INBOX_INPUTS);
    CHECK_EQ_U64(test, fixture_echo.ticks, 1);
    CHECK_EQ_U64(test, fx_loop.missed[1], 5);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, fixture_tock.ticks, 2 + FIXTURE_INBOX_INPUTS);
    CHECK_EQ_U64(test, fixture_echo.ticks, 1 + ECHO_INBOX_INPUTS);
    CHECK(test, fx_loop.tick_inlet.holding);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, fixture_echo.ticks, 2 + ECHO_INBOX_INPUTS);
    CHECK_EQ_U64(test, fixture_echo.last_missed, 5 - ECHO_INBOX_INPUTS - 1);
    CHECK_EQ_U64(test, fixture_echo.seconds, 6);
    CHECK_EQ_U64(test, fixture_tock.seconds, 6);
}

static void t_no_extra_tick_follows_a_writing_request(ctest_t *test) {
    fx_reset();
    CHECK(test, fx_open());
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    fx_advance(300);
    fake_script(&fake_drivers[0], TOCK, ACT_LEFT, 3);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, fixture_tock.asks, 1);
    CHECK_EQ_U64(test, fake_drivers[0].seen_count, 1);
    CHECK_EQ_U64(test, fixture_tock.ticks, 1);
    fx_advance(699);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, fixture_tock.ticks, 1);
    fx_advance(1);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, fixture_tock.ticks, 2);
}

static void t_a_tick_into_a_system_that_does_not_declare_it_stops_the_loop(ctest_t *test) {
    fx_reset();
    fx_settings.ticks[0] = (drv_tick){.system = CALM, .kind = TOCK_TICK + 7};
    CHECK(test, fx_open());
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_DRIVER);
    CHECK_EQ_I64(test, fx_loop.host_rc, EVHOST_NOT_INPUT);
    CHECK(test, !evhost_is_open(&fx_host));
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_DRIVER);
    CHECK_EQ_U64(test, fixture_calm.inputs, 0);
    fx_reset();
    fx_settings.ticks[0] = (drv_tick){.system = CALM, .kind = CALM_ASK};
    CHECK(test, fx_open());
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_DRIVER);
    CHECK_EQ_I64(test, fx_loop.host_rc, EVHOST_INVALID);
}

CTEST_SUITE("drvloop_tick",
            {"one_tick_per_second_into_each_system_that_declares_it",
             t_one_tick_per_second_into_each_system_that_declares_it},
            {"every_tick_binding_gets_its_own_ticks", t_every_tick_binding_gets_its_own_ticks},
            {"a_step_of_zero_gives_no_tick", t_a_step_of_zero_gives_no_tick},
            {"a_fraction_of_a_second_repeatedly_ticks_once_per_whole_second",
             t_a_fraction_of_a_second_repeatedly_ticks_once_per_whole_second},
            {"a_step_of_one_and_of_two_seconds_gives_one_and_two_ticks",
             t_a_step_of_one_and_of_two_seconds_gives_one_and_two_ticks},
            {"many_seconds_fill_the_inbox_and_the_rest_ride_on_the_held_tick",
             t_many_seconds_fill_the_inbox_and_the_rest_ride_on_the_held_tick},
            {"seconds_up_to_the_inbox_size_are_ticks_and_one_more_is_held",
             t_seconds_up_to_the_inbox_size_are_ticks_and_one_more_is_held},
            {"a_held_tick_blocks_the_other_bindings_which_keep_their_seconds",
             t_a_held_tick_blocks_the_other_bindings_which_keep_their_seconds},
            {"no_extra_tick_follows_a_writing_request", t_no_extra_tick_follows_a_writing_request},
            {"a_tick_into_a_system_that_does_not_declare_it_stops_the_loop",
             t_a_tick_into_a_system_that_does_not_declare_it_stops_the_loop})
