#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/outside/sync/catalog/sync_catalog.h"
#include "systems/outside/sync/catalog/sync_lock.h"

static void t_the_sync_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&sync_catalog, &report), EVCAT_OK);
}

static void t_sync_lock_matches(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&sync_catalog, sync_lock, sync_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

CTEST_SUITE("sync_lock",
            {"the_sync_catalog_layout_holds", t_the_sync_catalog_layout_holds},
            {"sync_lock_matches", t_sync_lock_matches})
