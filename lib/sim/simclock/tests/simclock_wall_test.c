/* Tests for simclock.h, wall side: unsynced start, set, forwards and backwards jumps, advance with the
 * monotonic clock, carry and saturation, the wall port, NULL handling. Public header only. */
#include <stdint.h>

#include "lib/sim/simclock/simclock.h"
#include "ctest/ctest.h"

static ports_wall_err_t wall(simclock_t *c, ports_wall_time_t *out) {
    ports_wall_t p = simclock_wall_port(c);
    return p.ops->now_utc(p.ctx, out);
}

/* Checks the wall reading is exactly (sec, ms). */
#define CHECK_WALL(t, c, s, m)                                    \
    do {                                                          \
        ports_wall_time_t w_ = {-999, 999};                       \
        CHECK_EQ_I64((t), wall((c), &w_), PORTS_WALL_OK);         \
        CHECK_EQ_I64((t), w_.sec, (s));                           \
        CHECK_EQ_I64((t), w_.ms, (m));                            \
    } while (0)

static void t_unsynced_after_init(ctest_t *t) {
    simclock_t c;
    ports_wall_time_t w = {1234, 567};
    simclock_init(&c, 10);
    CHECK_EQ_I64(t, wall(&c, &w), PORTS_WALL_E_UNSYNCED);
    CHECK_EQ_I64(t, w.sec, 1234);
    CHECK_EQ_I64(t, w.ms, 567);
    simclock_advance(&c, 100000); /* advancing does not sync it */
    CHECK_EQ_I64(t, wall(&c, &w), PORTS_WALL_E_UNSYNCED);
    CHECK_EQ_I64(t, w.sec, 1234);
    CHECK_EQ_I64(t, w.ms, 567);
}

static void t_set_reads_back(ctest_t *t) {
    simclock_t c;
    simclock_init(&c, 10);
    simclock_wall_set(&c, 1700000000, 250);
    CHECK_WALL(t, &c, 1700000000, 250);
    simclock_wall_set(&c, 0, 0);
    CHECK_WALL(t, &c, 0, 0);
    simclock_wall_set(&c, 5, 999);
    CHECK_WALL(t, &c, 5, 999);
    simclock_wall_set(&c, -86400, 1);
    CHECK_WALL(t, &c, -86400, 1);
    simclock_wall_set(&c, INT64_MAX, 0);
    CHECK_WALL(t, &c, INT64_MAX, 0);
    simclock_wall_set(&c, INT64_MIN, 0);
    CHECK_WALL(t, &c, INT64_MIN, 0);
}

static void t_set_does_not_touch_mono(ctest_t *t) {
    simclock_t c;
    ports_clock_t p;
    simclock_init(&c, 42);
    p = simclock_port(&c);
    simclock_wall_set(&c, 1700000000, 0);
    CHECK_EQ_U64(t, p.ops->now_ms(p.ctx), 42);
    simclock_wall_set(&c, 3, 0);
    CHECK_EQ_U64(t, p.ops->now_ms(p.ctx), 42);
}

static void t_wall_follows_advance(ctest_t *t) {
    simclock_t c;
    simclock_init(&c, 1);
    simclock_wall_set(&c, 100, 0);
    simclock_advance(&c, 0);
    CHECK_WALL(t, &c, 100, 0);
    simclock_advance(&c, 1);
    CHECK_WALL(t, &c, 100, 1);
    simclock_advance(&c, 998);
    CHECK_WALL(t, &c, 100, 999);
    simclock_advance(&c, 1);
    CHECK_WALL(t, &c, 101, 0);
    simclock_advance(&c, 1500);
    CHECK_WALL(t, &c, 102, 500);
    simclock_advance(&c, 499);
    CHECK_WALL(t, &c, 102, 999);
    simclock_advance(&c, 2);
    CHECK_WALL(t, &c, 103, 1);
    simclock_advance(&c, 86400u * 1000u);
    CHECK_WALL(t, &c, 103 + 86400, 1);
}

static void t_advance_before_set_is_not_counted(ctest_t *t) {
    simclock_t c;
    simclock_init(&c, 1);
    simclock_advance(&c, 5000);
    simclock_wall_set(&c, 100, 7);
    CHECK_WALL(t, &c, 100, 7);
}

static void t_set_after_advance_overrides(ctest_t *t) {
    simclock_t c;
    simclock_init(&c, 1);
    simclock_wall_set(&c, 100, 0);
    simclock_advance(&c, 2500);
    simclock_wall_set(&c, 50, 900);
    CHECK_WALL(t, &c, 50, 900);
    simclock_advance(&c, 100);
    CHECK_WALL(t, &c, 51, 0);
}

static void t_backward_jump(ctest_t *t) {
    simclock_t c;
    ports_clock_t p;
    simclock_init(&c, 1000);
    p = simclock_port(&c);
    simclock_wall_set(&c, 2000000000, 0);
    simclock_advance(&c, 4000);
    CHECK_WALL(t, &c, 2000000004, 0);
    simclock_wall_set(&c, 1000000000, 500); /* back by about 31 years: legal */
    CHECK_WALL(t, &c, 1000000000, 500);
    CHECK_EQ_U64(t, p.ops->now_ms(p.ctx), 5000); /* the monotonic clock did not follow */
    simclock_advance(&c, 600);
    CHECK_WALL(t, &c, 1000000001, 100);
    CHECK_EQ_U64(t, p.ops->now_ms(p.ctx), 5600);
    simclock_wall_set(&c, 1000000001, 99); /* back by 1 ms */
    CHECK_WALL(t, &c, 1000000001, 99);
}

static void t_forward_jump(ctest_t *t) {
    simclock_t c;
    simclock_init(&c, 1);
    simclock_wall_set(&c, 10, 0);
    simclock_advance(&c, 1000);
    simclock_wall_set(&c, 4000000000LL, 0);
    CHECK_WALL(t, &c, 4000000000LL, 0);
    simclock_advance(&c, 1);
    CHECK_WALL(t, &c, 4000000000LL, 1);
}

static void t_negative_seconds(ctest_t *t) {
    simclock_t c;
    simclock_init(&c, 1);
    simclock_wall_set(&c, -5, 500);
    simclock_advance(&c, 500);
    CHECK_WALL(t, &c, -4, 0);
    simclock_advance(&c, 4000);
    CHECK_WALL(t, &c, 0, 0);
    simclock_advance(&c, 1);
    CHECK_WALL(t, &c, 0, 1);
    simclock_wall_set(&c, -1, 999);
    simclock_advance(&c, 1);
    CHECK_WALL(t, &c, 0, 0);
}

static void t_set_ms_carries(ctest_t *t) {
    simclock_t c;
    simclock_init(&c, 1);
    simclock_wall_set(&c, 10, 1000);
    CHECK_WALL(t, &c, 11, 0);
    simclock_wall_set(&c, 10, 1500);
    CHECK_WALL(t, &c, 11, 500);
    simclock_wall_set(&c, 10, 2999);
    CHECK_WALL(t, &c, 12, 999);
    simclock_wall_set(&c, -1, 65535);
    CHECK_WALL(t, &c, 64, 535);
    simclock_wall_set(&c, 10, 999);
    CHECK_WALL(t, &c, 10, 999);
}

static void t_wall_saturation(ctest_t *t) {
    simclock_t c;
    simclock_init(&c, 1);
    simclock_wall_set(&c, INT64_MAX, 990);
    CHECK_WALL(t, &c, INT64_MAX, 990);
    simclock_advance(&c, 9);
    CHECK_WALL(t, &c, INT64_MAX, 999);
    simclock_advance(&c, 1);
    CHECK_WALL(t, &c, INT64_MAX, 999);
    simclock_wall_set(&c, INT64_MAX, 1000); /* carry would overflow */
    CHECK_WALL(t, &c, INT64_MAX, 999);
    simclock_wall_set(&c, INT64_MAX - 1, 1500);
    CHECK_WALL(t, &c, INT64_MAX, 500);
    simclock_wall_set(&c, 0, 0);
    simclock_advance(&c, UINT64_MAX);
    CHECK_WALL(t, &c, (int64_t)(UINT64_MAX / 1000u), (int64_t)(UINT64_MAX % 1000u));
    simclock_wall_set(&c, INT64_MAX - 1, 0);
    simclock_advance(&c, 5000);
    CHECK_WALL(t, &c, INT64_MAX, 999);
}

static void t_wall_advances_past_mono_saturation(ctest_t *t) {
    simclock_t c;
    ports_clock_t p;
    simclock_init(&c, UINT64_MAX - 1);
    p = simclock_port(&c);
    simclock_wall_set(&c, 100, 0);
    simclock_advance(&c, 5000);
    CHECK_EQ_U64(t, p.ops->now_ms(p.ctx), UINT64_MAX);
    CHECK_WALL(t, &c, 105, 0);
}

static void t_wall_ports_track_clock(ctest_t *t) {
    simclock_t c, d;
    ports_wall_t a;
    simclock_init(&c, 1);
    simclock_init(&d, 1);
    simclock_wall_set(&c, 10, 0);
    simclock_wall_set(&d, 20, 0);
    a = simclock_wall_port(&c);
    simclock_advance(&c, 3000);
    CHECK_WALL(t, &c, 13, 0); /* via a fresh port */
    {
        ports_wall_time_t w = {0, 0};
        CHECK_EQ_I64(t, a.ops->now_utc(a.ctx, &w), PORTS_WALL_OK); /* via the old port */
        CHECK_EQ_I64(t, w.sec, 13);
        CHECK_EQ_I64(t, w.ms, 0);
    }
    CHECK_WALL(t, &d, 20, 0);
}

static void t_out_null(ctest_t *t) {
    simclock_t c;
    ports_wall_t p;
    simclock_init(&c, 1);
    p = simclock_wall_port(&c);
    CHECK_EQ_I64(t, p.ops->now_utc(p.ctx, NULL), PORTS_WALL_E_ARG); /* unsynced: ARG wins */
    simclock_wall_set(&c, 10, 0);
    CHECK_EQ_I64(t, p.ops->now_utc(p.ctx, NULL), PORTS_WALL_E_ARG);
    CHECK_WALL(t, &c, 10, 0); /* state not disturbed */
}

static void t_null_handling(ctest_t *t) {
    ports_wall_t p = simclock_wall_port(NULL);
    ports_wall_time_t w = {7, 8};
    CHECK_EQ_I64(t, p.ops->now_utc(p.ctx, &w), PORTS_WALL_E_UNSYNCED);
    CHECK_EQ_I64(t, w.sec, 7);
    CHECK_EQ_I64(t, w.ms, 8);
    CHECK_EQ_I64(t, p.ops->now_utc(p.ctx, NULL), PORTS_WALL_E_ARG);
    simclock_wall_set(NULL, 5, 5);
    simclock_advance(NULL, 5);
}

CTEST_SUITE("simclock_wall",
    { "unsynced_after_init", t_unsynced_after_init },
    { "set_reads_back", t_set_reads_back },
    { "set_does_not_touch_mono", t_set_does_not_touch_mono },
    { "wall_follows_advance", t_wall_follows_advance },
    { "advance_before_set_is_not_counted", t_advance_before_set_is_not_counted },
    { "set_after_advance_overrides", t_set_after_advance_overrides },
    { "backward_jump", t_backward_jump },
    { "forward_jump", t_forward_jump },
    { "negative_seconds", t_negative_seconds },
    { "set_ms_carries", t_set_ms_carries },
    { "wall_saturation", t_wall_saturation },
    { "wall_advances_past_mono_saturation", t_wall_advances_past_mono_saturation },
    { "wall_ports_track_clock", t_wall_ports_track_clock },
    { "out_null", t_out_null },
    { "null_handling", t_null_handling })
