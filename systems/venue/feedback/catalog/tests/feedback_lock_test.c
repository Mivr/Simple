#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/venue/feedback/catalog/feedback_catalog.h"
#include "systems/venue/feedback/catalog/feedback_lock.h"

static void t_the_feedback_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&feedback_catalog, &report), EVCAT_OK);
}

static void t_feedback_lock_matches(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&feedback_catalog, feedback_lock, feedback_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

CTEST_SUITE("feedback_lock",
            {"the_feedback_catalog_layout_holds", t_the_feedback_catalog_layout_holds},
            {"feedback_lock_matches", t_feedback_lock_matches})
