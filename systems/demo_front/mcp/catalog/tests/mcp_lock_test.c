#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/demo_front/mcp/catalog/mcp_catalog.h"
#include "systems/demo_front/mcp/catalog/mcp_lock.h"

static void t_mcp_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&demo_mcp_catalog, &report), EVCAT_OK);
}

static void t_mcp_lock_matches_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&demo_mcp_catalog, mcp_lock, mcp_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

CTEST_SUITE("mcp_lock",
            {"mcp_catalog_layout_holds", t_mcp_catalog_layout_holds},
            {"mcp_lock_matches_catalog", t_mcp_lock_matches_catalog})
