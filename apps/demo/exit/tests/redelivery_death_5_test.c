#include <stdbool.h>
#include <stdint.h>

#include "apps/demo/exit/tests/reopen_steps.h"

static void t_crash_during_redelivery_recovers(ctest_t *test) {
    redelivery_death_points(test, 4u, 5u);
}

CTEST_SUITE("redelivery_death_5", {"crash_during_redelivery_recovers", t_crash_during_redelivery_recovers})
