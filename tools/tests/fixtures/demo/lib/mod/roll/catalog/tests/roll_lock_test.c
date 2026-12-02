#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "lib/mod/roll/catalog/roll_catalog.h"
#include "lib/mod/roll/catalog/roll_lock.h"

static void t_roll_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&roll_library, &report), EVCAT_OK);
}

static void t_roll_lock_matches_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&roll_library, roll_lock, roll_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

CTEST_SUITE("roll_lock",
            {"roll_catalog_layout_holds", t_roll_catalog_layout_holds},
            {"roll_lock_matches_catalog", t_roll_lock_matches_catalog})
