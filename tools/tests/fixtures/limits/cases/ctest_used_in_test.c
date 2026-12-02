#include "ctest/ctest.h"

static void t_one_is_one(ctest_t *test) {
    CHECK(test, 1 == 1);
    CHECK_EQ_U64(test, 1, 1);
}

CTEST_SUITE("sample_case", {"one_is_one", t_one_is_one})
