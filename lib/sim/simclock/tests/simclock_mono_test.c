/* Tests for simclock.h, monotonic side: init, advance, saturation, the clock port, NULL handling. Public
 * header only; readings go through the ports_clock_t table. */
#include <stdint.h>

#include "lib/sim/simclock/simclock.h"
#include "ctest/ctest.h"

static uint64_t now(ports_clock_t p) {
    return p.ops->now_ms(p.ctx);
}

static void t_init_start(ctest_t *t) {
    simclock_t c;
    simclock_init(&c, 5000);
    CHECK_EQ_U64(t, now(simclock_port(&c)), 5000);
    simclock_init(&c, 1);
    CHECK_EQ_U64(t, now(simclock_port(&c)), 1);
    simclock_init(&c, 2);
    CHECK_EQ_U64(t, now(simclock_port(&c)), 2);
    simclock_init(&c, UINT64_MAX);
    CHECK_EQ_U64(t, now(simclock_port(&c)), UINT64_MAX);
}

static void t_zero_start_is_one(ctest_t *t) {
    simclock_t c;
    simclock_init(&c, 0);
    CHECK_EQ_U64(t, now(simclock_port(&c)), 1);
    CHECK(t, now(simclock_port(&c)) != PORTS_NO_DEADLINE);
    simclock_advance(&c, 9);
    CHECK_EQ_U64(t, now(simclock_port(&c)), 10);
}

static void t_time_only_moves_on_advance(ctest_t *t) {
    simclock_t c;
    ports_clock_t p;
    int i;
    simclock_init(&c, 100);
    p = simclock_port(&c);
    for (i = 0; i < 10; i++) CHECK_EQ_U64(t, now(p), 100);
    simclock_advance(&c, 0);
    CHECK_EQ_U64(t, now(p), 100);
}

static void t_scripted_advances(ctest_t *t) {
    static const uint64_t steps[] = {1, 0, 7, 1000, 3, 0, 250, 1u << 20};
    simclock_t c;
    ports_clock_t p;
    uint64_t expect = 40, last;
    size_t i;
    simclock_init(&c, 40);
    p = simclock_port(&c);
    last = now(p);
    for (i = 0; i < sizeof steps / sizeof steps[0]; i++) {
        simclock_advance(&c, steps[i]);
        expect += steps[i];
        CHECK_EQ_U64(t, now(p), expect);
        CHECK(t, now(p) >= last);
        CHECK(t, now(p) != 0);
        last = now(p);
    }
}

static void t_ports_track_clock(ctest_t *t) {
    simclock_t c, d;
    ports_clock_t a, b, e;
    simclock_init(&c, 10);
    simclock_init(&d, 20);
    a = simclock_port(&c);
    b = simclock_port(&d);
    e = simclock_port(&c);
    CHECK_EQ_U64(t, now(a), 10);
    CHECK_EQ_U64(t, now(b), 20);
    simclock_advance(&c, 5);
    CHECK_EQ_U64(t, now(e), 15); /* a port made earlier still sees the clock */
    CHECK_EQ_U64(t, now(b), 20); /* the other clock is independent */
    CHECK(t, sizeof(simclock_t) <= 32);
}

static void t_saturation(ctest_t *t) {
    simclock_t c;
    ports_clock_t p;
    simclock_init(&c, UINT64_MAX - 10);
    p = simclock_port(&c);
    simclock_advance(&c, 10);
    CHECK_EQ_U64(t, now(p), UINT64_MAX);
    simclock_advance(&c, 1);
    CHECK_EQ_U64(t, now(p), UINT64_MAX);
    simclock_init(&c, UINT64_MAX - 10);
    simclock_advance(&c, 9);
    CHECK_EQ_U64(t, now(p), UINT64_MAX - 1);
    simclock_advance(&c, 2);
    CHECK_EQ_U64(t, now(p), UINT64_MAX);
    simclock_init(&c, 5);
    simclock_advance(&c, UINT64_MAX);
    CHECK_EQ_U64(t, now(p), UINT64_MAX);
    simclock_init(&c, 1);
    simclock_advance(&c, UINT64_MAX - 1);
    CHECK_EQ_U64(t, now(p), UINT64_MAX);
    simclock_init(&c, 1);
    simclock_advance(&c, UINT64_MAX - 2);
    CHECK_EQ_U64(t, now(p), UINT64_MAX - 1);
    simclock_advance(&c, 0);
    CHECK_EQ_U64(t, now(p), UINT64_MAX - 1);
}

static void t_init_resets(ctest_t *t) {
    simclock_t c;
    simclock_init(&c, 10);
    simclock_advance(&c, 90);
    simclock_wall_set(&c, 77, 0);
    simclock_init(&c, 3);
    CHECK_EQ_U64(t, now(simclock_port(&c)), 3);
    {
        ports_wall_time_t w = {123, 45};
        ports_wall_t wp = simclock_wall_port(&c);
        CHECK_EQ_I64(t, wp.ops->now_utc(wp.ctx, &w), PORTS_WALL_E_UNSYNCED);
        CHECK_EQ_I64(t, w.sec, 123);
        CHECK_EQ_I64(t, w.ms, 45);
    }
}

static void t_null_handling(ctest_t *t) {
    simclock_t c;
    ports_clock_t p;
    simclock_init(NULL, 5);
    simclock_advance(NULL, 5);
    simclock_wall_set(NULL, 1, 1);
    p = simclock_port(NULL);
    CHECK_EQ_U64(t, p.ops->now_ms(p.ctx), 1);
    simclock_init(&c, 8);
    CHECK_EQ_U64(t, now(simclock_port(&c)), 8);
}

CTEST_SUITE("simclock_mono",
    { "init_start", t_init_start },
    { "zero_start_is_one", t_zero_start_is_one },
    { "time_only_moves_on_advance", t_time_only_moves_on_advance },
    { "scripted_advances", t_scripted_advances },
    { "ports_track_clock", t_ports_track_clock },
    { "saturation", t_saturation },
    { "init_resets", t_init_resets },
    { "null_handling", t_null_handling })
