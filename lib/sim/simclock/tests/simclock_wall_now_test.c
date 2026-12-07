#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/base/ports/ports.h"
#include "lib/sim/simclock/simclock.h"

static void t_wall_now_reads_the_set_wall_clock(ctest_t *test) {
    simclock_t clock;
    ports_wall_t port;
    ports_wall_time_t named = {0, 0};
    ports_wall_time_t ported = {0, 0};
    simclock_init(&clock, 5);
    simclock_wall_set(&clock, 1700000000, 250);
    simclock_advance(&clock, 1800);
    port = simclock_wall_port(&clock);
    CHECK_EQ_I64(test, simclock_wall_now(&clock, &named), PORTS_WALL_OK);
    CHECK_EQ_I64(test, port.ops->now_utc(port.ctx, &ported), PORTS_WALL_OK);
    CHECK_EQ_I64(test, named.sec, 1700000002);
    CHECK_EQ_U64(test, named.ms, 50);
    CHECK_EQ_I64(test, named.sec, ported.sec);
    CHECK_EQ_U64(test, named.ms, ported.ms);
}

static void t_wall_now_before_a_set_is_unsynced(ctest_t *test) {
    simclock_t clock;
    ports_wall_time_t now = {0, 0};
    simclock_init(&clock, 5);
    CHECK_EQ_I64(test, simclock_wall_now(&clock, &now), PORTS_WALL_E_UNSYNCED);
    CHECK_EQ_I64(test, simclock_wall_now(NULL, &now), PORTS_WALL_E_UNSYNCED);
}

static void t_wall_now_without_a_place_is_refused(ctest_t *test) {
    simclock_t clock;
    simclock_init(&clock, 5);
    simclock_wall_set(&clock, 1700000000, 0);
    CHECK_EQ_I64(test, simclock_wall_now(&clock, NULL), PORTS_WALL_E_ARG);
}

CTEST_SUITE("simclock_wall_now", {"wall_now_reads_the_set_wall_clock", t_wall_now_reads_the_set_wall_clock},
            {"wall_now_before_a_set_is_unsynced", t_wall_now_before_a_set_is_unsynced},
            {"wall_now_without_a_place_is_refused", t_wall_now_without_a_place_is_refused})
