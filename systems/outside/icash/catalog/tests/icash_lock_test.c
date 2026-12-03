#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/outside/icash/catalog/icash_catalog.h"
#include "systems/outside/icash/catalog/icash_lock.h"

static void t_the_icash_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&icash_catalog, &report), EVCAT_OK);
}

static void t_icash_lock_matches(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&icash_catalog, icash_lock, icash_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

CTEST_SUITE("icash_lock",
            {"the_icash_catalog_layout_holds", t_the_icash_catalog_layout_holds},
            {"icash_lock_matches", t_icash_lock_matches})
