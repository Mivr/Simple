#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/loop/tests/fixture.h"

static bool open_quiet(void) {
    loop_fx_reset();
    fx_settings.tick_count = 0;
    return fx_open();
}

static uint64_t first_left_seq(void) {
    return fake_drivers[0].seen_count > 0 ? fake_drivers[0].seen[0].seq : 0;
}

static void crash_in_the_next_run(ctest_t *test) {
    fake_script(&fake_drivers[0], TOCK, ACT_LEFT, 8);
    CHECK(test, simfs_fault(&fx_fs, &(simfs_fault_t){SIMFS_FAULT_DIE, 1}));
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_HOST);
    CHECK_EQ_I64(test, fx_loop.host_rc, EVHOST_IO);
    CHECK(test, simfs_revive(&fx_fs));
    fx_process_died();
}

static void t_again_reaches_the_driver_as_the_host_set_it_after_a_crash(ctest_t *test) {
    uint64_t seq;
    CHECK(test, open_quiet());
    fake_script(&fake_drivers[0], TOCK, ACT_LEFT, 7);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    seq = first_left_seq();
    CHECK(test, fake_saw(&fake_drivers[0], TOCK, seq, false));
    crash_in_the_next_run(test);
    fake_reset();
    CHECK(test, fx_open());
    CHECK_EQ_U64(test, fake_drivers[0].seen_count, 1);
    CHECK(test, fake_saw(&fake_drivers[0], TOCK, seq, true));
    CHECK_EQ_U64(test, fake_drivers[0].seen[0].value, 7);
    CHECK_EQ_U64(test, fake_drivers[1].seen_count, 0);
    fake_script(&fake_drivers[0], TOCK, ACT_LEFT, 9);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, fake_drivers[0].seen_count, 2);
    CHECK(test, !fake_drivers[0].seen[1].again);
    CHECK_EQ_U64(test, fake_drivers[0].seen[1].value, 9);
    CHECK_EQ_U64(test, fixture_tock.ask_sum, 16);
}

static void deliver_then_reopen(ctest_t *test, bool fresh_loop) {
    CHECK(test, open_quiet());
    fake_script(&fake_drivers[0], TOCK, ACT_LEFT, 7);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, fake_drivers[0].seen_count, 1);
    evhost_close(&loop_fx_host);
    CHECK(test, fresh_loop ? fx_open() : fx_reopen());
}

static void t_a_reopen_by_the_same_loop_drops_what_it_delivered(ctest_t *test) {
    deliver_then_reopen(test, false);
    CHECK_EQ_U64(test, fake_drivers[0].seen_count, 1);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, fake_drivers[0].seen_count, 1);
    deliver_then_reopen(test, true);
    CHECK_EQ_U64(test, fake_drivers[0].seen_count, 2);
    CHECK(test, fake_drivers[0].seen[1].again);
    CHECK_EQ_U64(test, fake_drivers[0].seen[1].seq, fake_drivers[0].seen[0].seq);
}

static void t_an_answer_pushed_for_again_runs_after_the_start(ctest_t *test) {
    uint64_t seq;
    CHECK(test, open_quiet());
    fake_script(&fake_drivers[0], TOCK, ACT_LEFT, 7);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    seq = first_left_seq();
    crash_in_the_next_run(test);
    fake_reset();
    fake_drivers[0].answer_again = true;
    CHECK(test, fx_open());
    CHECK_EQ_I64(test, fake_drivers[0].last_push, DRV_PUSHED);
    CHECK_EQ_U64(test, fixture_calm.asks, 0);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, fixture_calm.asks, 1);
    CHECK_EQ_U64(test, fixture_calm.ask_sum, 1000000u + seq);
    CHECK_EQ_U64(test, fixture_calm.starts, 2);
}

static void t_a_refusal_during_redelivery_fails_the_open(ctest_t *test) {
    CHECK(test, open_quiet());
    fake_script(&fake_drivers[0], TOCK, ACT_LEFT, 7);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    crash_in_the_next_run(test);
    fake_reset();
    fake_drivers[0].refuse_at = 1;
    CHECK(test, !fx_open());
    CHECK_EQ_I64(test, fx_opened, EVHOST_OUTLET);
    fx_process_died();
    fake_reset();
    CHECK(test, fx_open());
    CHECK_EQ_U64(test, fake_drivers[0].seen_count, 1);
    CHECK(test, fake_drivers[0].seen[0].again);
}

static void check_only_redelivered(ctest_t *test) {
    CHECK_EQ_U64(test, fake_count(&fake_drivers[0], TOCK, TOCK_RIGHT), 0);
    CHECK_EQ_U64(test, fake_count(&fake_drivers[1], TOCK, TOCK_LEFT), 0);
    CHECK_EQ_U64(test, fake_count(&fake_drivers[0], CALM, CALM_NOTE), 0);
    CHECK_EQ_U64(test, fake_count(&fake_drivers[1], CALM, CALM_DONE), 0);
    for (uint32_t index = 0; index < fake_drivers[0].seen_count; index++) CHECK(test, fake_drivers[0].seen[index].again);
    for (uint32_t index = 0; index < fake_drivers[1].seen_count; index++) CHECK(test, fake_drivers[1].seen[index].again);
    CHECK_EQ_U64(test, fake_drivers[0].seen_count, fake_drivers[1].seen_count);
}

static void t_every_crash_point_delivers_each_outlet_with_the_hosts_flag(ctest_t *test) {
    uint32_t redelivered = 0;
    for (uint64_t step = 1; step <= 24; step++) {
        CHECK(test, open_quiet());
        fake_script(&fake_drivers[0], TOCK, ACT_BOTH, 1);
        fake_script(&fake_drivers[1], CALM, ACT_BOTH, 2);
        CHECK(test, simfs_fault(&fx_fs, &(simfs_fault_t){SIMFS_FAULT_DIE, step}));
        (void)loop_fx_turns(2, 1000);
        CHECK(test, simfs_revive(&fx_fs));
        fx_process_died();
        fake_reset();
        CHECK(test, fx_open());
        CHECK_EQ_I64(test, loop_fx_turns(1, 0), DRVLOOP_OK);
        check_only_redelivered(test);
        redelivered += fake_drivers[0].seen_count > 0 ? 1u : 0u;
    }
    CHECK(test, redelivered > 0);
    CHECK(test, redelivered < 24);
}

CTEST_SUITE("drvloop_again",
            {"again_reaches_the_driver_as_the_host_set_it_after_a_crash",
             t_again_reaches_the_driver_as_the_host_set_it_after_a_crash},
            {"a_reopen_by_the_same_loop_drops_what_it_delivered", t_a_reopen_by_the_same_loop_drops_what_it_delivered},
            {"an_answer_pushed_for_again_runs_after_the_start", t_an_answer_pushed_for_again_runs_after_the_start},
            {"a_refusal_during_redelivery_fails_the_open", t_a_refusal_during_redelivery_fails_the_open},
            {"every_crash_point_delivers_each_outlet_with_the_hosts_flag",
             t_every_crash_point_delivers_each_outlet_with_the_hosts_flag})
