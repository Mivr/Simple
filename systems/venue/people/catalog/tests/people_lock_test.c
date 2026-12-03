#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/venue/people/catalog/people_catalog.h"
#include "systems/venue/people/catalog/people_lock.h"

static void t_the_people_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&people_catalog, &report), EVCAT_OK);
}

static void t_people_lock_matches(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&people_catalog, people_lock, people_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

CTEST_SUITE("people_lock",
            {"the_people_catalog_layout_holds", t_the_people_catalog_layout_holds},
            {"people_lock_matches", t_people_lock_matches})
