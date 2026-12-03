#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/outside/foreign/outside_foreign.h"
#include "systems/outside/foreign/outside_foreign_lock.h"

static void t_foreign_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&outside_foreign, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_outside_foreign_lock_matches(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&outside_foreign, outside_foreign_lock, outside_foreign_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

CTEST_SUITE("outside_foreign_lock",
            {"foreign_catalog_layout_holds", t_foreign_catalog_layout_holds},
            {"outside_foreign_lock_matches", t_outside_foreign_lock_matches})
