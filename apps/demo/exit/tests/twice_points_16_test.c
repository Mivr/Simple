#include <stdbool.h>
#include <stdint.h>

#include "apps/demo/exit/tests/twice_steps.h"

static void t_crash_twice_at_every_pair_recovers(ctest_t *test) {
    twice_points(test, 15u, 18u);
}

CTEST_SUITE("twice_points_16", {"crash_twice_at_every_pair_recovers", t_crash_twice_at_every_pair_recovers})
