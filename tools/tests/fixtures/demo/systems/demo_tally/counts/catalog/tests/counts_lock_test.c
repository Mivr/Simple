#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"
#include "systems/demo_tally/counts/catalog/counts_lock.h"

static void t_counts_catalog_layout_holds(ctest_t *t) {
    evcat_report report;
    CHECK_EQ_I64(t, evcat_check(&counts_catalog, &report), EVCAT_OK);
}

static void t_counts_lock_matches_catalog(ctest_t *t) {
    evcat_lock_report report;
    evcat_lock_rc rc = evcat_lock_check(&counts_catalog, counts_lock, counts_lock_len, &report);
    CHECK_EQ_STR(t, report.expected, "");
    CHECK_EQ_I64(t, rc, EVCAT_LOCK_OK);
}

CTEST_SUITE("counts_lock",
            {"counts_catalog_layout_holds", t_counts_catalog_layout_holds},
            {"counts_lock_matches_catalog", t_counts_lock_matches_catalog})
