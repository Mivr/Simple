#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/demo_kiosk/desk/catalog/desk_catalog.h"
#include "systems/demo_kiosk/desk/catalog/desk_lock.h"

static void t_desk_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&desk_catalog, &report), EVCAT_OK);
}

static void t_desk_lock_matches_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&desk_catalog, desk_lock, desk_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

CTEST_SUITE("desk_lock",
            {"desk_catalog_layout_holds", t_desk_catalog_layout_holds},
            {"desk_lock_matches_catalog", t_desk_lock_matches_catalog})
