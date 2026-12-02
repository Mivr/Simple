#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"

static void t_total_adds_every_value(ctest_t *test) {
    const int values[] = {1, 2, 3};
    CHECK_EQ_U64(test, evcat_total(values, 3), 6);
    CHECK(test, evcat_total(values, 0) == 0);
}

CTEST_SUITE("evcat",
    {"total_adds_every_value", t_total_adds_every_value})
