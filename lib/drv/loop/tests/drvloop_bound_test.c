#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/drv/loop/tests/fixture.h"

enum { BOUND_TURNS = 10, WINDOW_STEPS = 2 * EV_MAX_SYSTEMS, LOG_TURNS = 20, CALM_ASKS = 24, SPACE_LEFT = 100 };

static unsigned char first_file[FIXTURE_FILE_BYTES];
static unsigned char second_file[FIXTURE_FILE_BYTES];

static void spin_from(uint8_t number, uint16_t system) {
    fake_driver *driver = &fake_drivers[number];
    driver->spin = true;
    driver->spin_left = UINT32_MAX;
    fake_script(driver, system, ACT_LEFT, 1);
}

static void t_a_turn_stops_after_64_steps_and_the_next_starts_at_once(ctest_t *test) {
    loop_fx_reset();
    CHECK(test, fx_open());
    spin_from(0, TOCK);
    fake_drivers[1].flood = true;
    fake_drivers[1].flood_system = CALM;
    watch_start();
    for (uint32_t turn = 0; turn < BOUND_TURNS; turn++) {
        uint64_t calm_before = fixture_calm.asks;
        CHECK_EQ_I64(test, watch_turn(1000), DRVLOOP_OK);
        CHECK(test, fx_loop.work_left);
        CHECK_EQ_U64(test, drvloop_wait_ms(&fx_loop), 0);
        CHECK(test, fixture_calm.asks > calm_before);
        CHECK_EQ_U64(test, fixture_tock.seconds, turn + 1u);
    }
    CHECK(test, fx_watch.most_steps >= DRVLOOP_RUN_STEPS);
    CHECK(test, fx_watch.most_steps <= DRVLOOP_RUN_STEPS + FIXTURE_GROUP_STEPS - 1u);
    CHECK_EQ_U64(test, fake_drivers[1].turn_count, BOUND_TURNS);
    for (uint32_t turn = 1; turn < BOUND_TURNS; turn++) CHECK_EQ_U64(test, fake_drivers[1].turns[turn].wait_ms, 0);
    CHECK_EQ_U64(test, fx_watch.late, 0);
    CHECK(test, fake_drivers[0].spins > BOUND_TURNS * DRVLOOP_RUN_STEPS / 4u);
}

static void t_with_one_step_groups_a_turn_runs_exactly_64_steps(ctest_t *test) {
    loop_fx_reset();
    fx_settings.tick_count = 0;
    fx_settings.group_steps = 1;
    CHECK(test, fx_open());
    spin_from(0, TOCK);
    for (uint32_t turn = 0; turn < BOUND_TURNS; turn++) {
        uint64_t before = step_total;
        CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
        CHECK_EQ_U64(test, step_total - before, DRVLOOP_RUN_STEPS);
        CHECK(test, fx_loop.work_left);
        CHECK_EQ_I64(test, fx_loop.host_rc, EVHOST_OK);
    }
    fake_drivers[0].spin = false;
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK(test, !fx_loop.work_left);
    CHECK_EQ_I64(test, fx_loop.host_rc, EVHOST_IDLE);
    CHECK_EQ_U64(test, drvloop_wait_ms(&fx_loop), DRVLOOP_WAIT_MAX_MS);
}

static void t_two_spinning_systems_both_make_progress(ctest_t *test) {
    loop_fx_reset();
    fx_ring_to(1);
    CHECK(test, fx_open());
    spin_from(0, TOCK);
    spin_from(1, LONE);
    watch_start();
    for (uint32_t turn = 0; turn < BOUND_TURNS; turn++) {
        uint64_t tock_before = fixture_tock.asks;
        uint64_t lone_before = fixture_lone.asks;
        CHECK_EQ_I64(test, watch_turn(1000), DRVLOOP_OK);
        CHECK(test, fx_loop.work_left);
        CHECK(test, fixture_tock.asks > tock_before);
        CHECK(test, fixture_lone.asks > lone_before);
    }
    CHECK_EQ_U64(test, fx_watch.late, 0);
    CHECK(test, fx_watch.most_steps <= DRVLOOP_RUN_STEPS + FIXTURE_GROUP_STEPS - 1u);
}

static bool taken_within(uint32_t from, uint8_t system) {
    for (uint32_t index = from; index < from + WINDOW_STEPS; index++) {
        if (step_log[index].system == system) return true;
    }
    return false;
}

static uint32_t windows_kept(uint32_t *waiting_seen) {
    uint32_t kept = 0;
    for (uint32_t from = 0; from + WINDOW_STEPS <= step_log_count; from++) {
        for (uint8_t system = 0; system < FIXTURE_SYSTEMS; system++) {
            if (step_log[from].waiting[system] == 0) continue;
            *waiting_seen += 1u;
            kept += taken_within(from, system) ? 1u : 0u;
        }
    }
    return kept;
}

static void t_every_waiting_system_takes_a_step_within_32_steps(ctest_t *test) {
    uint32_t waiting_seen = 0;
    loop_fx_reset();
    fx_settings.ticks[fx_settings.tick_count++] = (drv_tick){.system = ECHO, .kind = ECHO_TICK};
    fx_settings.ticks[fx_settings.tick_count++] = (drv_tick){.system = LONE, .kind = LONE_TICK};
    fx_ring_to(1);
    CHECK(test, fx_open());
    for (uint64_t value = 1; value <= CALM_ASKS; value++) fake_script(&fake_drivers[0], CALM, ACT_QUIET, value);
    fake_drivers[0].flood = true;
    fake_drivers[0].flood_system = TOCK;
    spin_from(0, TOCK);
    spin_from(1, LONE);
    step_log_count = 0;
    CHECK_EQ_I64(test, loop_fx_turns(LOG_TURNS, 1000), DRVLOOP_OK);
    CHECK(test, step_log_count > LOG_TURNS * DRVLOOP_RUN_STEPS / 2u);
    CHECK(test, step_log_count < STEP_LOG);
    CHECK_EQ_U64(test, windows_kept(&waiting_seen), waiting_seen);
    CHECK(test, waiting_seen > step_log_count);
    CHECK_EQ_U64(test, fixture_calm.asks, CALM_ASKS);
    CHECK_EQ_U64(test, fixture_echo.seconds, LOG_TURNS);
}

static uint64_t flooded_run(unsigned char *file) {
    loop_fx_reset();
    fx_settings.ticks[fx_settings.tick_count++] = (drv_tick){.system = LONE, .kind = LONE_TICK};
    fx_ring_to(1);
    if (!fx_open()) return 0;
    fake_flood_and_spin(0, TOCK);
    fake_flood_and_spin(1, LONE);
    (void)loop_fx_turns(LOG_TURNS, 700);
    fx_space_left(SPACE_LEFT);
    (void)loop_fx_turns(3, 1000);
    fx_space_back();
    (void)loop_fx_turns(LOG_TURNS, 1300);
    return fx_file(file, FIXTURE_FILE_BYTES);
}

static void t_the_same_flood_and_clock_steps_give_the_same_file(ctest_t *test) {
    uint64_t first = flooded_run(first_file);
    uint64_t second = flooded_run(second_file);
    CHECK(test, first > 0);
    CHECK(test, fixture_tock.asks > LOG_TURNS * 2u);
    CHECK_EQ_MEM(test, first_file, first, second_file, second);
}

CTEST_SUITE("drvloop_bound",
            {"a_turn_stops_after_64_steps_and_the_next_starts_at_once",
             t_a_turn_stops_after_64_steps_and_the_next_starts_at_once},
            {"with_one_step_groups_a_turn_runs_exactly_64_steps", t_with_one_step_groups_a_turn_runs_exactly_64_steps},
            {"two_spinning_systems_both_make_progress", t_two_spinning_systems_both_make_progress},
            {"every_waiting_system_takes_a_step_within_32_steps", t_every_waiting_system_takes_a_step_within_32_steps},
            {"the_same_flood_and_clock_steps_give_the_same_file", t_the_same_flood_and_clock_steps_give_the_same_file})
