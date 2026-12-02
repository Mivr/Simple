#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/demo_kiosk/desk/catalog/desk_catalog.h"
#include "systems/demo_kiosk/desk/catalog/desk_lock.h"

static void t_desk_catalog_layout_holds(ctest_t *t) {
    evcat_report report;
    CHECK_EQ_I64(t, evcat_check(&desk_catalog, &report), EVCAT_OK);
}

static void t_desk_lock_matches_catalog(ctest_t *t) {
    evcat_lock_report report;
    evcat_lock_rc rc = evcat_lock_check(&desk_catalog, desk_lock, desk_lock_len, &report);
    CHECK_EQ_STR(t, report.expected, "");
    CHECK_EQ_I64(t, rc, EVCAT_LOCK_OK);
}

CTEST_SUITE("desk_lock",
            {"desk_catalog_layout_holds", t_desk_catalog_layout_holds},
            {"desk_lock_matches_catalog", t_desk_lock_matches_catalog})
