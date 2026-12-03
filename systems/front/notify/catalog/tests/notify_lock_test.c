#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/front/notify/catalog/notify_catalog.h"
#include "systems/front/notify/catalog/notify_lock.h"

static void t_the_notify_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&notify_catalog, &report), EVCAT_OK);
}

static void t_notify_lock_matches(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&notify_catalog, notify_lock, notify_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

CTEST_SUITE("notify_lock",
            {"the_notify_catalog_layout_holds", t_the_notify_catalog_layout_holds},
            {"notify_lock_matches", t_notify_lock_matches})
