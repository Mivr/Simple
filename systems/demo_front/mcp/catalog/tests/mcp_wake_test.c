#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/tests/listing_kit.h"
#include "systems/demo_front/mcp/catalog/mcp_before_wake.h"
#include "systems/demo_front/mcp/catalog/mcp_catalog.h"
#include "systems/demo_front/mcp/catalog/mcp_lock.h"

static void t_no_listed_kind_moves(ctest_t *test) {
    listing_text before = {mcp_before_wake, mcp_before_wake_len};
    CHECK_EQ_STR(test, listing_kinds_moved(&demo_mcp_catalog, before), "");
}

static void t_every_listing_lock_is_produced_again(ctest_t *test) {
    listing_text lock = {mcp_lock, mcp_lock_len};
    CHECK_EQ_STR(test, listing_lock_stale(&demo_mcp_catalog, lock, MCP_CLOCK_WAKE), "");
}

CTEST_SUITE("mcp_wake",
            {"no_listed_kind_moves", t_no_listed_kind_moves},
            {"every_listing_lock_is_produced_again", t_every_listing_lock_is_produced_again})
