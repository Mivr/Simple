#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/runtime_lock.h"
#include "lib/rt/evdecl/runtime_lock_bytes.h"

static void t_fixture_runtime_lock_equals_evdecl(ctest_t *test) {
    CHECK(test, runtime_lock_len > 0);
    CHECK_EQ_U64(test, runtime_lock_len, evdecl_runtime_lock_len);
    CHECK_EQ_MEM(test, runtime_lock, runtime_lock_len, evdecl_runtime_lock, evdecl_runtime_lock_len);
}

CTEST_SUITE("evcat_fixture_lock", {"fixture_runtime_lock_equals_evdecl", t_fixture_runtime_lock_equals_evdecl})
