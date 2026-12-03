#include "ctest/ctest.h"

static void t_placeholder(ctest_t *test) {
    CHECK(test, 1);
}

CTEST_SUITE("placeholder", {"placeholder", t_placeholder})
