#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/signin/catalog/signin_catalog.h"
#include "lib/rt/evplan/evplan.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/outside/sync/catalog/sync_catalog.h"
#include "systems/outside/system/tests/outside_bench.h"

static outside_bench bench;

static bool build_strict(void) {
    outside_bench_describe(&bench);
    return outside_bench_build(&bench, EVWIRE_STRICT) == EVPLAN_OK;
}

static void t_sync_sends_the_fetch_now_that_the_catalog_of_mcp_lists(ctest_t *test) {
    const evplan_kind *sent;
    const evplan_kind *taken;
    CHECK(test, build_strict());
    sent = evplan_kind_of(&bench.plan, OUTSIDE_BENCH_OUTSIDE, SYNC_SIGNIN_FETCH_NOW);
    taken = evplan_kind_of(&bench.plan, OUTSIDE_BENCH_FRONT, MCP_SIGNIN_FETCH_NOW);
    CHECK(test, sent != NULL && taken != NULL);
    if (sent == NULL || taken == NULL) return;
    CHECK(test, sent->entry == &signin_fetch_now_entry);
    CHECK(test, taken->entry == &signin_fetch_now_entry);
    CHECK(test, (sent->flags & EVPLAN_EMITTED) != 0);
    CHECK_EQ_U64(test, sent->target_count, 1);
    CHECK(test, (taken->flags & EVPLAN_ROUTED_IN) != 0);
}

static void t_sync_takes_the_fetch_status_that_the_catalog_of_mcp_lists(ctest_t *test) {
    const evplan_kind *sent;
    const evplan_kind *taken;
    CHECK(test, build_strict());
    sent = evplan_kind_of(&bench.plan, OUTSIDE_BENCH_FRONT, MCP_SIGNIN_FETCH_STATUS);
    taken = evplan_kind_of(&bench.plan, OUTSIDE_BENCH_OUTSIDE, SYNC_SIGNIN_FETCH_STATUS);
    CHECK(test, sent != NULL && taken != NULL);
    if (sent == NULL || taken == NULL) return;
    CHECK(test, sent->entry == &signin_fetch_status_entry);
    CHECK(test, taken->entry == &signin_fetch_status_entry);
    CHECK(test, (sent->flags & EVPLAN_EMITTED) != 0);
    CHECK(test, (taken->flags & EVPLAN_ROUTED_IN) != 0);
}

CTEST_SUITE("outside_front",
            {"sync_sends_the_fetch_now_that_the_catalog_of_mcp_lists", t_sync_sends_the_fetch_now_that_the_catalog_of_mcp_lists},
            {"sync_takes_the_fetch_status_that_the_catalog_of_mcp_lists",
             t_sync_takes_the_fetch_status_that_the_catalog_of_mcp_lists})
