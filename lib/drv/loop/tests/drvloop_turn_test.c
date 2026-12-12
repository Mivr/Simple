#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/loop/tests/fixture.h"

static unsigned char first_file[FIXTURE_FILE_BYTES];
static unsigned char second_file[FIXTURE_FILE_BYTES];

static bool open_quiet(void) {
    loop_fx_reset();
    fx_settings.tick_count = 0;
    return fx_open();
}

static void t_each_driver_turns_once_per_loop_turn_in_array_order(ctest_t *test) {
    CHECK(test, open_quiet());
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, turn_log_count, 4);
    CHECK_EQ_U64(test, turn_log[0], 0);
    CHECK_EQ_U64(test, turn_log[1], 1);
    CHECK_EQ_U64(test, turn_log[2], 0);
    CHECK_EQ_U64(test, turn_log[3], 1);
}

static void t_only_the_last_driver_waits_and_for_the_least_idle_time(ctest_t *test) {
    CHECK(test, open_quiet());
    fake_drivers[0].idle_ms = 700;
    fake_drivers[1].idle_ms = 400;
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, fake_drivers[0].turns[0].wait_ms, 0);
    CHECK_EQ_U64(test, fake_drivers[1].turns[0].wait_ms, 400);
    fake_drivers[0].idle_ms = 250;
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, fake_drivers[1].turns[1].wait_ms, 250);
    fake_drivers[0].idle_ms = 5000;
    fake_drivers[1].idle_ms = 5000;
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, fake_drivers[1].turns[2].wait_ms, DRVLOOP_WAIT_MAX_MS);
    CHECK_EQ_U64(test, drvloop_wait_ms(&fx_loop), DRVLOOP_WAIT_MAX_MS);
}

static void t_the_wait_ends_at_the_next_tick(ctest_t *test) {
    loop_fx_reset();
    CHECK(test, fx_open());
    fake_drivers[0].spend_ms = 300;
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, fake_drivers[1].turns[0].wait_ms, 0);
    CHECK_EQ_U64(test, drvloop_wait_ms(&fx_loop), 700);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, fake_drivers[1].turns[1].wait_ms, 400);
    fx_advance(1000);
    CHECK_EQ_U64(test, drvloop_wait_ms(&fx_loop), 0);
}

static void t_an_input_queued_in_a_turn_is_handled_in_that_turn_without_a_wait(ctest_t *test) {
    CHECK(test, open_quiet());
    fake_drivers[0].idle_ms = 700;
    fake_drivers[1].idle_ms = 400;
    fake_script(&fake_drivers[0], TOCK, ACT_QUIET, 11);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, fake_drivers[1].turns[0].wait_ms, 0);
    CHECK_EQ_U64(test, fixture_tock.asks, 1);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, fake_drivers[1].turns[1].wait_ms, 400);
}

static void t_an_idle_loop_waits_its_whole_time_at_every_turn(ctest_t *test) {
    uint64_t waited = 0;
    uint32_t turns = 0;
    CHECK(test, open_quiet());
    fake_drivers[0].idle_ms = 5000;
    fake_drivers[1].idle_ms = 5000;
    while (waited < 10u * DRVLOOP_WAIT_MAX_MS && turns < 100u) {
        uint32_t wait_ms;
        CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
        wait_ms = fake_drivers[1].turns[turns % FAKE_TURNS].wait_ms;
        CHECK_EQ_U64(test, wait_ms, DRVLOOP_WAIT_MAX_MS);
        fx_advance(wait_ms);
        waited += wait_ms;
        turns++;
    }
    CHECK_EQ_U64(test, turns, 10);
    CHECK_EQ_U64(test, fixture_tock.asks, 0);
}

static void t_away_is_the_time_spent_outside_the_drivers_own_turns(ctest_t *test) {
    CHECK(test, open_quiet());
    fake_drivers[0].spend_ms = 300;
    fake_drivers[1].spend_ms = 200;
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, fake_drivers[0].turns[0].away_ms, 0);
    CHECK_EQ_U64(test, fake_drivers[1].turns[0].away_ms, 0);
    fx_advance(1000);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, fake_drivers[0].turns[1].away_ms, 1200);
    CHECK_EQ_U64(test, fake_drivers[1].turns[1].away_ms, 1300);
    fx_rewind(5000);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, fake_drivers[0].turns[2].away_ms, 0);
}

static void t_away_is_the_time_since_the_turn_ended(ctest_t *test) {
    CHECK(test, open_quiet());
    fake_drivers[0].spend_ms = 250;
    fake_drivers[1].spend_ms = 40;
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, fx_loop.turn_ended_ms[0], FIXTURE_MONO_START + 250u);
    CHECK_EQ_U64(test, fx_loop.turn_ended_ms[1], FIXTURE_MONO_START + 290u);
    fx_advance(3000);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, fake_drivers[0].turns[1].away_ms, 3040);
    CHECK_EQ_U64(test, fake_drivers[1].turns[1].away_ms, 3250);
    CHECK_EQ_U64(test, fx_loop.turn_ended_ms[1], fx_mono());
    fake_drivers[0].spend_ms = 0;
    fx_loop.turn_ended_ms[0] = UINT64_MAX;
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, fake_drivers[0].turns[2].away_ms, 0);
}

static void t_accept_is_false_while_any_driver_is_busy(ctest_t *test) {
    CHECK(test, open_quiet());
    fake_drivers[0].busy = true;
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK(test, !fake_drivers[0].turns[0].accept);
    CHECK(test, !fake_drivers[1].turns[0].accept);
    fake_drivers[0].busy = false;
    fake_drivers[1].busy = true;
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK(test, !fake_drivers[0].turns[1].accept);
    fake_drivers[1].busy = false;
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK(test, fake_drivers[0].turns[2].accept);
    CHECK(test, fake_drivers[1].turns[2].accept);
}

static void t_starts_is_the_hosts_count_of_starts(ctest_t *test) {
    CHECK(test, open_quiet());
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, fake_drivers[0].turns[0].starts, 1);
    evhost_close(&loop_fx_host);
    CHECK(test, fx_open());
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, fake_drivers[0].turns[1].starts, 2);
    CHECK(test, !fake_drivers[0].turns[1].low_space);
}

static void t_inputs_pushed_in_a_turn_are_stepped_in_that_turn(ctest_t *test) {
    CHECK(test, open_quiet());
    fake_script(&fake_drivers[0], TOCK, ACT_QUIET, 11);
    fake_script(&fake_drivers[1], CALM, ACT_QUIET, 22);
    fake_script(&fake_drivers[1], TOCK, ACT_QUIET, 33);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, fixture_tock.asks, 2);
    CHECK_EQ_U64(test, fixture_tock.ask_sum, 44);
    CHECK_EQ_U64(test, fixture_calm.ask_sum, 22);
    CHECK_EQ_I64(test, evhost_run(&loop_fx_host, NULL), EVHOST_IDLE);
}

static void t_the_loop_runs_the_host_until_idle(ctest_t *test) {
    loop_fx_reset();
    fx_settings.tick_count = 0;
    fx_settings.group_steps = 1;
    CHECK(test, fx_open());
    for (uint64_t value = 1; value <= FIXTURE_INBOX_INPUTS; value++) fake_script(&fake_drivers[0], TOCK, ACT_LEFT, value);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, fixture_tock.asks, FIXTURE_INBOX_INPUTS);
    CHECK_EQ_U64(test, fake_count(&fake_drivers[0], TOCK, TOCK_LEFT), FIXTURE_INBOX_INPUTS);
    CHECK_EQ_I64(test, fx_loop.host_rc, EVHOST_IDLE);
    CHECK_EQ_I64(test, evhost_run(&loop_fx_host, NULL), EVHOST_IDLE);
}

static void t_a_closed_host_stops_the_loop_before_any_driver_turns(ctest_t *test) {
    CHECK(test, open_quiet());
    evhost_close(&loop_fx_host);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_HOST);
    CHECK_EQ_I64(test, fx_loop.host_rc, EVHOST_NOT_OPEN);
    CHECK(test, fx_loop.stopped);
    CHECK_EQ_U64(test, turn_log_count, 0);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_HOST);
    CHECK_EQ_U64(test, drvloop_wait_ms(&fx_loop), 0);
}

static void t_a_host_stop_in_the_run_stops_the_loop(ctest_t *test) {
    CHECK(test, open_quiet());
    fake_script(&fake_drivers[0], TOCK, ACT_QUIET, 1);
    CHECK(test, simfs_fault(&fx_fs, &(simfs_fault_t){SIMFS_FAULT_DIE, 1}));
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_HOST);
    CHECK_EQ_I64(test, fx_loop.host_rc, EVHOST_IO);
    CHECK(test, !evhost_is_open(&loop_fx_host));
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_HOST);
    CHECK_EQ_U64(test, turn_log_count, 2);
}

static void scripted_run(ctest_t *test, unsigned char *file, uint64_t *size) {
    loop_fx_reset();
    CHECK(test, fx_open());
    fake_drivers[0].spend_ms = 130;
    fake_script(&fake_drivers[0], TOCK, ACT_BOTH, 5);
    fake_script(&fake_drivers[1], CALM, ACT_RIGHT, 6);
    (void)loop_fx_turns(3, 700);
    fake_script(&fake_drivers[1], TOCK, ACT_LOST, 7);
    (void)loop_fx_turns(4, 2600);
    *size = fx_file(file, FIXTURE_FILE_BYTES);
}

static void t_the_same_inputs_and_clock_steps_give_the_same_file(ctest_t *test) {
    uint64_t first = 0;
    uint64_t second = 0;
    scripted_run(test, first_file, &first);
    scripted_run(test, second_file, &second);
    CHECK(test, first > 0);
    CHECK_EQ_MEM(test, first_file, first, second_file, second);
}

CTEST_SUITE("drvloop_turn",
            {"each_driver_turns_once_per_loop_turn_in_array_order", t_each_driver_turns_once_per_loop_turn_in_array_order},
            {"only_the_last_driver_waits_and_for_the_least_idle_time",
             t_only_the_last_driver_waits_and_for_the_least_idle_time},
            {"the_wait_ends_at_the_next_tick", t_the_wait_ends_at_the_next_tick},
            {"an_input_queued_in_a_turn_is_handled_in_that_turn_without_a_wait",
             t_an_input_queued_in_a_turn_is_handled_in_that_turn_without_a_wait},
            {"an_idle_loop_waits_its_whole_time_at_every_turn", t_an_idle_loop_waits_its_whole_time_at_every_turn},
            {"away_is_the_time_spent_outside_the_drivers_own_turns",
             t_away_is_the_time_spent_outside_the_drivers_own_turns},
            {"away_is_the_time_since_the_turn_ended", t_away_is_the_time_since_the_turn_ended},
            {"accept_is_false_while_any_driver_is_busy", t_accept_is_false_while_any_driver_is_busy},
            {"starts_is_the_hosts_count_of_starts", t_starts_is_the_hosts_count_of_starts},
            {"inputs_pushed_in_a_turn_are_stepped_in_that_turn", t_inputs_pushed_in_a_turn_are_stepped_in_that_turn},
            {"the_loop_runs_the_host_until_idle", t_the_loop_runs_the_host_until_idle},
            {"a_closed_host_stops_the_loop_before_any_driver_turns",
             t_a_closed_host_stops_the_loop_before_any_driver_turns},
            {"a_host_stop_in_the_run_stops_the_loop", t_a_host_stop_in_the_run_stops_the_loop},
            {"the_same_inputs_and_clock_steps_give_the_same_file", t_the_same_inputs_and_clock_steps_give_the_same_file})
