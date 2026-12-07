#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/loop/tests/fixture.h"
#include "lib/rt/evcat/evcat.h"

enum { SPACE_LEFT = 100 };

static void t_a_backward_step_gives_no_tick_until_the_next_second_comes(ctest_t *test) {
    loop_fx_reset();
    CHECK(test, fx_open());
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    fx_rewind(3000);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, fixture_tock.ticks, 1);
    CHECK_EQ_U64(test, drvloop_wait_ms(&fx_loop), DRVLOOP_WAIT_MAX_MS);
    fx_advance(3999);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, fixture_tock.ticks, 1);
    CHECK_EQ_U64(test, drvloop_wait_ms(&fx_loop), 1);
    fx_advance(1);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, fixture_tock.ticks, 2);
    CHECK_EQ_U64(test, fixture_tock.seconds, 2);
}

static void t_ticks_with_the_wall_clock_unsynced_are_pushed_with_unknown_time(ctest_t *test) {
    fx_reset_unsynced();
    CHECK(test, fx_open());
    CHECK_EQ_I64(test, loop_fx_turns(3, 1000), DRVLOOP_OK);
    CHECK_EQ_U64(test, fixture_tock.ticks, 3);
    CHECK_EQ_I64(test, fixture_tock.last_time_us, INT64_MIN);
    simclock_wall_set(&fx_wall, FIXTURE_WALL_SECONDS, 0);
    CHECK_EQ_I64(test, loop_fx_turns(1, 1000), DRVLOOP_OK);
    CHECK_EQ_U64(test, fixture_tock.ticks, 4);
    CHECK_EQ_I64(test, fixture_tock.last_time_us, (int64_t)FIXTURE_WALL_SECONDS * 1000000);
}

static void t_every_tick_has_the_catalog_layout_and_passes_its_value_check(ctest_t *test) {
    clock_tick sample = {.missed = UINT32_MAX, .reserved = 0};
    loop_fx_reset();
    CHECK(test, fx_open());
    CHECK_EQ_I64(test, loop_fx_turns(3, 7000), DRVLOOP_OK);
    CHECK_EQ_I64(test, loop_fx_turns(3, 0), DRVLOOP_OK);
    CHECK(test, fixture_tock.ticks > 3);
    CHECK(test, fixture_tock.seconds > fixture_tock.ticks);
    CHECK_EQ_U64(test, fixture_tock.bad_ticks, 0);
    CHECK_EQ_U64(test, sizeof sample, CLOCK_TICK_BYTES);
    CHECK_EQ_I64(test, evcat_layout(&clock_tick_entry, (const unsigned char *)&sample, sizeof sample), EVCAT_VALID);
    CHECK(test, sizeof fx_loop.tick_space[0] >= CLOCK_TICK_BYTES);
}

static uint32_t held_missed_after(ctest_t *test, uint64_t seconds) {
    loop_fx_reset();
    CHECK(test, fx_open());
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    fx_space_left(SPACE_LEFT);
    fx_advance(1000);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_LOW_SPACE);
    fx_advance(seconds * 1000u);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_LOW_SPACE);
    CHECK(test, fx_loop.tick_inlets[0].holding);
    fx_space_back();
    CHECK_EQ_I64(test, loop_fx_turns(2, 0), DRVLOOP_OK);
    CHECK(test, !fx_loop.tick_inlets[0].holding);
    CHECK_EQ_U64(test, fixture_tock.ticks, 3);
    return fixture_tock.last_missed;
}

static void t_the_missed_count_stops_at_its_largest_value(ctest_t *test) {
    CHECK_EQ_U64(test, held_missed_after(test, (uint64_t)UINT32_MAX), UINT32_MAX - 1u);
    CHECK_EQ_U64(test, fixture_tock.seconds, 2u + (uint64_t)UINT32_MAX);
    CHECK_EQ_U64(test, held_missed_after(test, (uint64_t)UINT32_MAX + 1u), UINT32_MAX);
    CHECK_EQ_U64(test, fixture_tock.seconds, 3u + (uint64_t)UINT32_MAX);
    CHECK_EQ_U64(test, held_missed_after(test, (uint64_t)UINT32_MAX + 2u), UINT32_MAX);
    CHECK_EQ_U64(test, fixture_tock.seconds, 3u + (uint64_t)UINT32_MAX);
}

static void t_a_monotonic_reading_past_the_signed_range_is_held_at_its_top(ctest_t *test) {
    loop_fx_reset();
    CHECK(test, fx_open());
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    fx_advance(UINT64_MAX);
    CHECK_EQ_U64(test, fx_mono(), UINT64_MAX);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_I64(test, fx_loop.next_tick_ms, INT64_MAX);
    CHECK(test, !fx_loop.tick_inlets[0].holding);
    CHECK_EQ_U64(test, fixture_tock.last_missed, UINT32_MAX);
    CHECK_EQ_I64(test, loop_fx_turns(2, 0), DRVLOOP_OK);
    CHECK(test, !fx_loop.stopped);
    CHECK(test, fixture_tock.seconds > (uint64_t)UINT32_MAX);
    CHECK_EQ_U64(test, fixture_tock.bad_ticks, 0);
}

CTEST_SUITE("drvloop_tick_limits",
            {"a_backward_step_gives_no_tick_until_the_next_second_comes",
             t_a_backward_step_gives_no_tick_until_the_next_second_comes},
            {"ticks_with_the_wall_clock_unsynced_are_pushed_with_unknown_time",
             t_ticks_with_the_wall_clock_unsynced_are_pushed_with_unknown_time},
            {"every_tick_has_the_catalog_layout_and_passes_its_value_check",
             t_every_tick_has_the_catalog_layout_and_passes_its_value_check},
            {"the_missed_count_stops_at_its_largest_value", t_the_missed_count_stops_at_its_largest_value},
            {"a_monotonic_reading_past_the_signed_range_is_held_at_its_top",
             t_a_monotonic_reading_past_the_signed_range_is_held_at_its_top})
