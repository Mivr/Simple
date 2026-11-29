/* Tests for simclock.h: the shape of the two ports, asserted before anything is called through them (so a
 * broken port reports failed checks instead of crashing a binary that has other tests). Public header only. */
#include <stdint.h>

#include "lib/sim/simclock/simclock.h"
#include "ctest/ctest.h"

static void t_mono_port(ctest_t *t) {
    simclock_t c, d;
    ports_clock_t a, b;
    simclock_init(&c, 10);
    simclock_init(&d, 20);
    a = simclock_port(&c);
    b = simclock_port(&d);
    CHECK(t, a.ops != NULL);
    CHECK(t, b.ops != NULL);
    CHECK(t, a.ctx == (void *)&c);
    CHECK(t, b.ctx == (void *)&d);
    CHECK(t, a.ops == b.ops);
    if (a.ops == NULL || a.ops->now_ms == NULL) {
        CHECK(t, a.ops != NULL && a.ops->now_ms != NULL);
        return;
    }
    CHECK(t, a.ops->now_ms != NULL);
    CHECK_EQ_U64(t, a.ops->now_ms(a.ctx), 10);
}

static void t_wall_port(ctest_t *t) {
    simclock_t c, d;
    ports_wall_t a, b;
    ports_wall_time_t w = {0, 0};
    simclock_init(&c, 1);
    simclock_init(&d, 1);
    simclock_wall_set(&c, 10, 0);
    a = simclock_wall_port(&c);
    b = simclock_wall_port(&d);
    CHECK(t, a.ops != NULL);
    CHECK(t, b.ops != NULL);
    CHECK(t, a.ctx == (void *)&c);
    CHECK(t, b.ctx == (void *)&d);
    CHECK(t, a.ops == b.ops);
    if (a.ops == NULL || a.ops->now_utc == NULL) {
        CHECK(t, a.ops != NULL && a.ops->now_utc != NULL);
        return;
    }
    CHECK(t, a.ops->now_utc != NULL);
    CHECK_EQ_I64(t, a.ops->now_utc(a.ctx, &w), PORTS_WALL_OK);
    CHECK_EQ_I64(t, w.sec, 10);
}

static void t_null_object_ports(ctest_t *t) {
    ports_clock_t p = simclock_port(NULL);
    ports_wall_t q = simclock_wall_port(NULL);
    CHECK(t, p.ops != NULL);
    CHECK(t, q.ops != NULL);
    CHECK(t, p.ctx == NULL);
    CHECK(t, q.ctx == NULL);
    if (p.ops == NULL || p.ops->now_ms == NULL || q.ops == NULL || q.ops->now_utc == NULL) {
        CHECK(t, p.ops != NULL && p.ops->now_ms != NULL && q.ops != NULL && q.ops->now_utc != NULL);
        return;
    }
    CHECK(t, p.ops->now_ms != NULL);
    CHECK(t, q.ops->now_utc != NULL);
    CHECK_EQ_U64(t, p.ops->now_ms(p.ctx), 1);
}

CTEST_SUITE("simclock_port_shape",
    { "mono_port", t_mono_port },
    { "wall_port", t_wall_port },
    { "null_object_ports", t_null_object_ports })
