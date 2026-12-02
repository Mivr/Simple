#include "ctest/ctest.h"

#define CHECK(test, cond) ctest_check((test), (cond), __FILE__, __LINE__, "")

static void t_one_is_one(ctest_t *test) {
    CHECK(test, 1 == 1);
}

CTEST_SUITE("sample_case", {"one_is_one", t_one_is_one})
