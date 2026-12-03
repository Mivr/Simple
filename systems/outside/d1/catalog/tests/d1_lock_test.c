#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/outside/d1/catalog/d1_catalog.h"
#include "systems/outside/d1/catalog/d1_lock.h"

static void t_the_d1_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&d1_catalog, &report), EVCAT_OK);
}

static void t_d1_lock_matches(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&d1_catalog, d1_lock, d1_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

CTEST_SUITE("d1_lock",
            {"the_d1_catalog_layout_holds", t_the_d1_catalog_layout_holds},
            {"d1_lock_matches", t_d1_lock_matches})
