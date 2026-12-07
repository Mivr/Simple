#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/drv/loop/tests/fixture.h"

enum { FLOOD_TURNS = 600, DRAIN_TURNS = 32 };

static void check_guarantee_held(ctest_t *test) {
    CHECK_EQ_U64(test, fx_watch.late, 0);
    CHECK(test, fx_watch.held > 0);
    CHECK(test, fx_watch.bounded > 0);
    CHECK_EQ_U64(test, fx_watch.checks, fx_watch.turns);
    CHECK(test, fx_watch.most_steps <= DRVLOOP_RUN_STEPS + FIXTURE_GROUP_STEPS - 1u);
    CHECK(test, drain_quiet(DRAIN_TURNS));
}

static void check_every_second_once(ctest_t *test, const tock_state *state) {
    CHECK_EQ_U64(test, state->seconds, fx_seconds_so_far());
    CHECK_EQ_U64(test, state->ticks, state->seconds);
    CHECK_EQ_U64(test, state->bad_ticks, 0);
}

static void t_a_tick_reaches_the_smallest_flooded_inbox_by_the_second_turn(ctest_t *test) {
    loop_fx_reset();
    fx_settings.ticks[0] = (drv_tick){.system = LONE, .kind = LONE_TICK};
    fx_ring_to(1);
    CHECK(test, fx_open());
    fake_flood_and_spin(1, LONE);
    watch_start();
    for (uint32_t second = 0; second < FLOOD_TURNS; second++) {
        CHECK_EQ_I64(test, watch_turn(0), DRVLOOP_OK);
        CHECK_EQ_I64(test, watch_turn(1000), DRVLOOP_OK);
    }
    CHECK(test, fake_drivers[1].floods > FLOOD_TURNS);
    CHECK(test, fake_drivers[1].spins > FLOOD_TURNS);
    check_guarantee_held(test);
    check_every_second_once(test, &fixture_lone);
    CHECK_EQ_U64(test, fixture_tock.ticks, 0);
}

CTEST_SUITE("drvloop_flood_small",
            {"a_tick_reaches_the_smallest_flooded_inbox_by_the_second_turn", t_a_tick_reaches_the_smallest_flooded_inbox_by_the_second_turn})
