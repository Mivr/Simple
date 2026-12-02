#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/demo_kiosk/foreign/kiosk_foreign.h"
#include "systems/demo_kiosk/foreign/kiosk_foreign_lock.h"

static void t_foreign_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&kiosk_foreign, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_foreign_lock_matches_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&kiosk_foreign, kiosk_foreign_lock, kiosk_foreign_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

CTEST_SUITE("kiosk_foreign_lock",
            {"foreign_catalog_layout_holds", t_foreign_catalog_layout_holds},
            {"foreign_lock_matches_catalog", t_foreign_lock_matches_catalog})
