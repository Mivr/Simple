#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/loop/tests/fixture.h"
#include "lib/rt/evcat/evcat.h"

enum { SPACE_LEFT = 100, HOUR_SECONDS = 3600, HELD_TURNS = 5 };

static const uint64_t TOP_SECONDS = (uint64_t)UINT32_MAX + 1u;

static void tick_every_system(void) {
    fx_settings.ticks[fx_settings.tick_count++] = (drv_tick){.system = ECHO, .kind = ECHO_TICK};
    fx_settings.ticks[fx_settings.tick_count++] = (drv_tick){.system = LONE, .kind = LONE_TICK};
}

static void check_one_tick_each(ctest_t *test, uint64_t ticks, uint64_t seconds, uint32_t missed) {
    const tock_state *states[] = {&fixture_tock, &fixture_echo, &fixture_lone};
    for (uint32_t index = 0; index < 3; index++) {
        CHECK_EQ_U64(test, states[index]->ticks, ticks);
        CHECK_EQ_U64(test, states[index]->seconds, seconds);
        CHECK_EQ_U64(test, states[index]->last_missed, missed);
        CHECK_EQ_U64(test, states[index]->bad_ticks, 0);
    }
}

static void t_a_stall_of_an_hour_pushes_one_tick_with_missed_3599(ctest_t *test) {
    loop_fx_reset();
    tick_every_system();
    CHECK(test, fx_open());
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    fx_advance(HOUR_SECONDS * 1000u);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    check_one_tick_each(test, 2, 1u + HOUR_SECONDS, HOUR_SECONDS - 1u);
    CHECK(test, ticks_settled());
}

static void t_one_tick_per_binding_per_turn(ctest_t *test) {
    static const uint64_t steps[] = {2500, 7000, 1000, 999, 1, 60000};
    uint64_t seconds = 1;
    uint64_t ticks = 1;
    loop_fx_reset();
    tick_every_system();
    CHECK(test, fx_open());
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    for (uint32_t index = 0; index < sizeof steps / sizeof steps[0]; index++) {
        uint64_t due = (fx_mono() - FIXTURE_MONO_START + steps[index]) / 1000u + 1u - seconds;
        fx_advance(steps[index]);
        CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
        ticks += due > 0 ? 1u : 0u;
        seconds += due;
        check_one_tick_each(test, ticks, seconds, due > 0 ? (uint32_t)(due - 1u) : fixture_tock.last_missed);
    }
    CHECK_EQ_U64(test, ticks, 6);
}

static uint32_t held_missed(void) {
    clock_tick held;
    memcpy(&held, fx_loop.tick_space[0], sizeof held);
    return held.missed;
}

static void t_a_held_tick_takes_the_seconds_that_pass_while_it_waits(ctest_t *test) {
    loop_fx_reset();
    CHECK(test, fx_open());
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    fx_space_left(SPACE_LEFT);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_LOW_SPACE);
    for (uint32_t turn = 0; turn < HELD_TURNS; turn++) {
        fx_advance(turn == 0 ? 1000u : 1000u + turn);
        CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_LOW_SPACE);
        CHECK(test, fx_loop.tick_inlets[0].holding);
        CHECK_EQ_U64(test, held_missed(), turn);
        CHECK_EQ_U64(test, fx_loop.missed[0], 0);
    }
    fx_space_back();
    CHECK_EQ_I64(test, loop_fx_turns(2, 0), DRVLOOP_OK);
    CHECK_EQ_U64(test, fixture_tock.ticks, 2);
    CHECK_EQ_U64(test, fixture_tock.last_missed, HELD_TURNS - 1u);
    CHECK_EQ_U64(test, fixture_tock.seconds, 1u + HELD_TURNS);
}

static void t_missed_stops_at_the_top_of_its_type(ctest_t *test) {
    loop_fx_reset();
    CHECK(test, fx_open());
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    fx_advance(TOP_SECONDS * 1000u);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, fixture_tock.last_missed, UINT32_MAX);
    CHECK_EQ_U64(test, fixture_tock.seconds, 1u + TOP_SECONDS);
    fx_advance((TOP_SECONDS + 1u) * 1000u);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, fixture_tock.ticks, 3);
    CHECK_EQ_U64(test, fixture_tock.last_missed, UINT32_MAX);
    CHECK_EQ_U64(test, fixture_tock.seconds, 1u + 2u * TOP_SECONDS);
    CHECK_EQ_U64(test, fixture_tock.bad_ticks, 0);
    CHECK(test, !fx_loop.tick_inlets[0].holding);
}

static void t_a_tick_with_missed_at_its_top_passes_the_catalog_checks(ctest_t *test) {
    clock_tick top = {.missed = UINT32_MAX, .reserved = 0};
    clock_tick reserved_set = {.missed = 0, .reserved = 1};
    const unsigned char *top_bytes = (const unsigned char *)&top;
    CHECK_EQ_I64(test, evcat_layout(&clock_tick_entry, top_bytes, sizeof top), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_values(&clock_tick_entry, top_bytes, sizeof top), EVCAT_VALID);
    CHECK(test, evcat_layout(&clock_tick_entry, (const unsigned char *)&reserved_set, sizeof reserved_set) != EVCAT_VALID);
    CHECK_EQ_U64(test, sizeof fx_loop.tick_space[0], 16);
    CHECK(test, sizeof fx_loop.tick_space[0] >= CLOCK_TICK_BYTES);
}

static void t_the_loop_needs_no_wall_clock(ctest_t *test) {
    drvloop_config config;
    drvloop_config full;
    fx_reset_unsynced();
    full = fx_loop_config();
    memset(&config, 0, sizeof config);
    config.host = full.host;
    config.mono = full.mono;
    config.ticks = full.ticks;
    config.tick_count = full.tick_count;
    CHECK(test, drvloop_init(&fx_loop, &config));
    CHECK(test, fx_reopen());
    CHECK_EQ_I64(test, loop_fx_turns(3, 1000), DRVLOOP_OK);
    CHECK_EQ_U64(test, fixture_tock.ticks, 3);
    CHECK_EQ_I64(test, fixture_tock.last_time_us, INT64_MIN);
    simclock_wall_set(&fx_wall, FIXTURE_WALL_SECONDS, 0);
    CHECK_EQ_I64(test, loop_fx_turns(1, 1000), DRVLOOP_OK);
    CHECK_EQ_I64(test, fixture_tock.last_time_us, (int64_t)FIXTURE_WALL_SECONDS * 1000000);
}

CTEST_SUITE("drvloop_missed",
            {"a_stall_of_an_hour_pushes_one_tick_with_missed_3599", t_a_stall_of_an_hour_pushes_one_tick_with_missed_3599},
            {"one_tick_per_binding_per_turn", t_one_tick_per_binding_per_turn},
            {"a_held_tick_takes_the_seconds_that_pass_while_it_waits",
             t_a_held_tick_takes_the_seconds_that_pass_while_it_waits},
            {"missed_stops_at_the_top_of_its_type", t_missed_stops_at_the_top_of_its_type},
            {"a_tick_with_missed_at_its_top_passes_the_catalog_checks",
             t_a_tick_with_missed_at_its_top_passes_the_catalog_checks},
            {"the_loop_needs_no_wall_clock", t_the_loop_needs_no_wall_clock})
