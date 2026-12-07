#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/drv/loop/tests/fixture.h"

static void t_one_tick_per_second_into_each_system_that_declares_it(ctest_t *test) {
    loop_fx_reset();
    CHECK(test, fx_open());
    CHECK_EQ_I64(test, loop_fx_turns(3, 1000), DRVLOOP_OK);
    CHECK_EQ_U64(test, fixture_tock.ticks, 3);
    CHECK_EQ_U64(test, fixture_tock.seconds, 3);
    CHECK_EQ_U64(test, fixture_calm.inputs, 0);
    CHECK_EQ_U64(test, fixture_echo.ticks, 0);
    CHECK_EQ_I64(test, fixture_tock.last_time_us, (int64_t)(FIXTURE_WALL_SECONDS + 2) * 1000000);
}

static void t_every_tick_binding_gets_its_own_ticks(ctest_t *test) {
    loop_fx_reset();
    fx_settings.ticks[fx_settings.tick_count++] = (drv_tick){.system = ECHO, .kind = ECHO_TICK};
    CHECK(test, fx_open());
    CHECK_EQ_I64(test, loop_fx_turns(5, 1000), DRVLOOP_OK);
    CHECK_EQ_U64(test, fixture_tock.ticks, 5);
    CHECK_EQ_U64(test, fixture_echo.ticks, 5);
    CHECK_EQ_U64(test, fixture_calm.inputs, 0);
}

static void t_a_step_of_zero_gives_no_tick(ctest_t *test) {
    loop_fx_reset();
    CHECK(test, fx_open());
    CHECK_EQ_I64(test, loop_fx_turns(5, 0), DRVLOOP_OK);
    CHECK_EQ_U64(test, fixture_tock.ticks, 1);
}

static void t_a_fraction_of_a_second_repeatedly_ticks_once_per_whole_second(ctest_t *test) {
    loop_fx_reset();
    CHECK(test, fx_open());
    CHECK_EQ_I64(test, loop_fx_turns(10, 400), DRVLOOP_OK);
    CHECK_EQ_U64(test, fixture_tock.ticks, 4);
    CHECK_EQ_U64(test, fixture_tock.seconds, 4);
    CHECK_EQ_I64(test, loop_fx_turns(1, 0), DRVLOOP_OK);
    CHECK_EQ_U64(test, fixture_tock.ticks, 5);
}

static void t_a_step_of_two_seconds_gives_one_tick_with_missed_one(ctest_t *test) {
    loop_fx_reset();
    CHECK(test, fx_open());
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    fx_advance(1000);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, fixture_tock.ticks, 2);
    CHECK_EQ_U64(test, fixture_tock.last_missed, 0);
    fx_advance(2000);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, fixture_tock.ticks, 3);
    CHECK_EQ_U64(test, fixture_tock.seconds, 4);
    CHECK_EQ_U64(test, fixture_tock.last_missed, 1);
}

static void t_many_seconds_due_in_one_turn_are_one_tick(ctest_t *test) {
    loop_fx_reset();
    CHECK(test, fx_open());
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    fx_advance(10000);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, fixture_tock.ticks, 2);
    CHECK(test, !fx_loop.tick_inlets[0].holding);
    CHECK_EQ_U64(test, fixture_tock.last_missed, 9);
    CHECK_EQ_U64(test, fixture_tock.seconds, 11);
    CHECK_EQ_U64(test, fixture_tock.bad_ticks, 0);
}

static void t_seconds_beyond_the_inbox_size_are_one_tick_too(ctest_t *test) {
    loop_fx_reset();
    CHECK(test, fx_open());
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    fx_advance(FIXTURE_INBOX_INPUTS * 1000u);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, fixture_tock.ticks, 2);
    CHECK_EQ_U64(test, fixture_tock.last_missed, FIXTURE_INBOX_INPUTS - 1u);
    fx_advance((FIXTURE_INBOX_INPUTS + 1u) * 1000u);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK(test, !fx_loop.tick_inlets[0].holding);
    CHECK_EQ_U64(test, fixture_tock.ticks, 3);
    CHECK_EQ_U64(test, fixture_tock.last_missed, FIXTURE_INBOX_INPUTS);
    CHECK_EQ_U64(test, fixture_tock.seconds, 2 + 2 * FIXTURE_INBOX_INPUTS);
}

static void t_one_held_tick_does_not_hold_another_systems_tick(ctest_t *test) {
    loop_fx_reset();
    fx_settings.ticks[fx_settings.tick_count++] = (drv_tick){.system = ECHO, .kind = ECHO_TICK};
    fx_settings.ticks[fx_settings.tick_count++] = (drv_tick){.system = LONE, .kind = LONE_TICK};
    CHECK(test, fx_open());
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_I64(test, fx_push(LONE, ACT_QUIET, 1), EVHOST_OK);
    fx_advance(1000);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK(test, fx_loop.tick_inlets[2].holding);
    CHECK(test, !fx_loop.tick_inlets[0].holding);
    CHECK(test, !fx_loop.tick_inlets[1].holding);
    CHECK_EQ_U64(test, fixture_tock.ticks, 2);
    CHECK_EQ_U64(test, fixture_echo.ticks, 2);
    CHECK_EQ_U64(test, fixture_lone.ticks, 1);
    CHECK_EQ_U64(test, fixture_lone.asks, 1);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK(test, !fx_loop.tick_inlets[2].holding);
    CHECK_EQ_U64(test, fixture_lone.ticks, 2);
    CHECK_EQ_U64(test, fixture_lone.seconds, 2);
    CHECK_EQ_U64(test, fixture_tock.seconds, 2);
}

static void t_no_extra_tick_follows_a_writing_request(ctest_t *test) {
    loop_fx_reset();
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

static void t_a_tick_into_a_kind_of_another_size_stops_the_loop(ctest_t *test) {
    loop_fx_reset();
    fx_settings.ticks[0] = (drv_tick){.system = CALM, .kind = TOCK_TICK + 7};
    CHECK(test, fx_open());
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_DRIVER);
    CHECK_EQ_I64(test, fx_loop.host_rc, EVHOST_NOT_INPUT);
    CHECK(test, !evhost_is_open(&loop_fx_host));
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_DRIVER);
    CHECK_EQ_U64(test, fixture_calm.inputs, 0);
    loop_fx_reset();
    fx_settings.ticks[0] = (drv_tick){.system = CALM, .kind = CALM_WIDE};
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
            {"a_step_of_two_seconds_gives_one_tick_with_missed_one", t_a_step_of_two_seconds_gives_one_tick_with_missed_one},
            {"many_seconds_due_in_one_turn_are_one_tick", t_many_seconds_due_in_one_turn_are_one_tick},
            {"seconds_beyond_the_inbox_size_are_one_tick_too", t_seconds_beyond_the_inbox_size_are_one_tick_too},
            {"one_held_tick_does_not_hold_another_systems_tick", t_one_held_tick_does_not_hold_another_systems_tick},
            {"no_extra_tick_follows_a_writing_request", t_no_extra_tick_follows_a_writing_request},
            {"a_tick_into_a_kind_of_another_size_stops_the_loop",
             t_a_tick_into_a_kind_of_another_size_stops_the_loop})
