#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/outside/viva/catalog/viva_catalog.h"
#include "systems/outside/viva/catalog/viva_lock.h"

static void t_the_viva_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&viva_catalog, &report), EVCAT_OK);
}

static void t_viva_lock_matches(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&viva_catalog, viva_lock, viva_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

CTEST_SUITE("viva_lock",
            {"the_viva_catalog_layout_holds", t_the_viva_catalog_layout_holds},
            {"viva_lock_matches", t_viva_lock_matches})
