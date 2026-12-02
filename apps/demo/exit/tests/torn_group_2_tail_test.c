#include <stdbool.h>
#include <stdint.h>

#include "apps/demo/exit/tests/crash_steps.h"

static void t_torn_group_at_every_byte_recovers(ctest_t *test) {
    torn_group(test, 2u, false);
}

CTEST_SUITE("torn_group_2_tail", {"torn_group_at_every_byte_recovers", t_torn_group_at_every_byte_recovers})
