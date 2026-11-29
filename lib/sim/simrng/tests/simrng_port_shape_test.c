/* Tests for simrng.h: the shape of the port, asserted before anything is called through it (so a broken port
 * reports failed checks instead of crashing a binary that has other tests). Public header only. */
#include <stdint.h>

#include "lib/sim/simrng/simrng.h"
#include "ctest/ctest.h"

static void t_port(ctest_t *t) {
    simrng_t a = {{0}}, b = {{0}};
    ports_random_t pa, pb;
    uint8_t one = 0xA7;
    simrng_seed(&a, 1);
    simrng_seed(&b, 2);
    pa = simrng_port(&a);
    pb = simrng_port(&b);
    CHECK(t, pa.ops != NULL);
    CHECK(t, pb.ops != NULL);
    CHECK(t, pa.ctx == (void *)&a);
    CHECK(t, pb.ctx == (void *)&b);
    CHECK(t, pa.ops == pb.ops);
    if (pa.ops == NULL || pa.ops->fill == NULL) {
        CHECK(t, pa.ops != NULL && pa.ops->fill != NULL);
        return;
    }
    CHECK(t, pa.ops->fill != NULL);
    CHECK_EQ_I64(t, pa.ops->fill(pa.ctx, &one, 1), PORTS_RANDOM_OK);
}

static void t_null_object_port(ctest_t *t) {
    ports_random_t p = simrng_port(NULL);
    uint8_t buf[2] = {0xA7, 0xA7};
    CHECK(t, p.ops != NULL);
    CHECK(t, p.ctx == NULL);
    if (p.ops == NULL || p.ops->fill == NULL) {
        CHECK(t, p.ops != NULL && p.ops->fill != NULL);
        return;
    }
    CHECK(t, p.ops->fill != NULL);
    CHECK_EQ_I64(t, p.ops->fill(p.ctx, buf, 2), PORTS_RANDOM_E_FAIL);
}

CTEST_SUITE("simrng_port_shape",
    { "port", t_port },
    { "null_object_port", t_null_object_port })
