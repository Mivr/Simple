#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/drv/loop/tests/fixture.h"

enum { LONG_TURNS = 700, DRAIN_TURNS = 64, SPACE_LEFT = 100, BEFORE_CRASH = 100, AFTER_CRASH = 30, DOWN_MS = 50000 };

static const uint64_t STEPS_MS[] = {250, 900, 1000, 1700, 3100, 7000, 400, 9000};

static bool open_flooded(void) {
    loop_fx_reset();
    fx_settings.ticks[fx_settings.tick_count++] = (drv_tick){.system = ECHO, .kind = ECHO_TICK};
    fx_settings.ticks[fx_settings.tick_count++] = (drv_tick){.system = LONE, .kind = LONE_TICK};
    fx_ring_to(1);
    if (!fx_open()) return false;
    fake_flood_and_spin(0, TOCK);
    fake_flood_and_spin(1, LONE);
    watch_start();
    return true;
}

static bool low_space_turn(uint32_t turn) {
    return (turn >= 200 && turn < 260) || (turn >= 500 && turn < 512) || turn == 650;
}

static void set_space(uint32_t turn) {
    bool low_now = low_space_turn(turn);
    bool low_before = turn > 0 && low_space_turn(turn - 1u);
    if (low_now && !low_before) fx_space_left(SPACE_LEFT);
    if (!low_now && low_before) fx_space_back();
}

static void check_seconds(ctest_t *test, const tock_state *state, uint64_t seconds) {
    CHECK_EQ_U64(test, state->seconds, seconds);
    CHECK_EQ_U64(test, state->bad_ticks, 0);
}

static uint32_t run_long(uint32_t *low_turns) {
    uint32_t unexpected = 0;
    for (uint32_t turn = 0; turn < LONG_TURNS; turn++) {
        drvloop_rc expected = low_space_turn(turn) ? DRVLOOP_LOW_SPACE : DRVLOOP_OK;
        drvloop_rc code;
        set_space(turn);
        code = watch_turn(STEPS_MS[turn % (sizeof STEPS_MS / sizeof STEPS_MS[0])]);
        unexpected += code == expected ? 0u : 1u;
        *low_turns += code == DRVLOOP_LOW_SPACE ? 1u : 0u;
    }
    return unexpected;
}

static void t_every_second_counts_once_over_a_long_run_with_full_and_low_space(ctest_t *test) {
    uint32_t low_turns = 0;
    CHECK(test, open_flooded());
    CHECK_EQ_U64(test, run_long(&low_turns), 0);
    CHECK_EQ_U64(test, low_turns, 73);
    CHECK_EQ_U64(test, fx_watch.late, 0);
    CHECK(test, fx_watch.held > 0 && fx_watch.bounded > 0);
    CHECK(test, fx_watch.most_steps <= DRVLOOP_RUN_STEPS + FIXTURE_GROUP_STEPS - 1u);
    CHECK(test, drain_quiet(DRAIN_TURNS));
    CHECK(test, fx_mono() - FIXTURE_MONO_START > 2000000u);
    check_seconds(test, &fixture_tock, (fx_mono() - FIXTURE_MONO_START) / 1000u + 1u);
    check_seconds(test, &fixture_echo, fixture_tock.seconds);
    check_seconds(test, &fixture_lone, fixture_tock.seconds);
    CHECK(test, fixture_tock.ticks < fixture_tock.seconds);
}

static void crash_in_a_turn(ctest_t *test) {
    fx_advance(1000);
    CHECK(test, simfs_fault(&fx_fs, &(simfs_fault_t){SIMFS_FAULT_DIE, 1}));
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_HOST);
    CHECK(test, simfs_revive(&fx_fs));
    fx_process_died();
    fake_reset();
    fx_advance(DOWN_MS);
}

static void t_the_seconds_while_the_process_was_down_are_not_ticked(ctest_t *test) {
    uint64_t restarted_ms;
    CHECK(test, open_flooded());
    CHECK_EQ_I64(test, watch_turns(BEFORE_CRASH, 1000), DRVLOOP_OK);
    CHECK(test, drain_quiet(DRAIN_TURNS));
    CHECK_EQ_U64(test, fixture_tock.seconds, BEFORE_CRASH + 1u);
    crash_in_a_turn(test);
    CHECK(test, fx_open());
    CHECK_EQ_U64(test, fixture_tock.seconds, BEFORE_CRASH + 1u);
    CHECK_EQ_U64(test, fixture_lone.seconds, BEFORE_CRASH + 1u);
    restarted_ms = fx_mono();
    fake_flood_and_spin(0, TOCK);
    fake_flood_and_spin(1, LONE);
    watch_start();
    CHECK_EQ_I64(test, watch_turns(AFTER_CRASH, 1000), DRVLOOP_OK);
    CHECK_EQ_U64(test, fx_watch.late, 0);
    CHECK(test, drain_quiet(DRAIN_TURNS));
    check_seconds(test, &fixture_echo, BEFORE_CRASH + 1u + (fx_mono() - restarted_ms) / 1000u + 1u);
    CHECK_EQ_U64(test, fixture_tock.seconds, fixture_echo.seconds);
    CHECK_EQ_U64(test, fixture_lone.seconds, fixture_echo.seconds);
    CHECK_EQ_U64(test, fixture_tock.starts, 2);
}

CTEST_SUITE("drvloop_long",
            {"every_second_counts_once_over_a_long_run_with_full_and_low_space",
             t_every_second_counts_once_over_a_long_run_with_full_and_low_space},
            {"the_seconds_while_the_process_was_down_are_not_ticked",
             t_the_seconds_while_the_process_was_down_are_not_ticked})
