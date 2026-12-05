#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/signin/catalog/signin_catalog.h"
#include "lib/rt/evplan/evplan.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/front/system/front_system.h"
#include "systems/outside/sync/catalog/sync_catalog.h"
#include "systems/outside/system/tests/outside_bench.h"

enum { FRONT_PLAN_KINDS = 512, FRONT_PLAN_REFS = 1024, FRONT_PLAN_INSTANCES = 64 };

static const ev_system *const front_only[] = {&front_system};

static const ev_application front_application = {.name = "front", .systems = front_only, .system_count = 1};

static evplan plan;
static evwire_report report;
static _Alignas(8) evplan_kind kinds[FRONT_PLAN_KINDS];
static _Alignas(8) evplan_ref refs[FRONT_PLAN_REFS];
static _Alignas(8) evplan_instance instances[FRONT_PLAN_INSTANCES];

static bool build_front(void) {
    evplan_args args = {.application = &front_application, .mode = EVWIRE_BENCH,
                        .tables = {.kinds = kinds, .kind_cap = FRONT_PLAN_KINDS, .refs = refs, .ref_cap = FRONT_PLAN_REFS,
                                   .instances = instances, .instance_cap = FRONT_PLAN_INSTANCES}};
    return evplan_build(&plan, &args, &report) == EVPLAN_OK;
}

static void t_front_takes_the_fetch_now_that_sync_sends(ctest_t *test) {
    const evplan_kind *kind;
    CHECK(test, build_front());
    kind = evplan_kind_of(&plan, 0, MCP_SIGNIN_FETCH_NOW);
    CHECK(test, kind != NULL);
    if (kind == NULL) return;
    CHECK(test, kind->entry == &signin_fetch_now_entry);
    CHECK(test, kind->handler_count + kind->fold_count > 0);
}

static void t_front_gives_the_fetch_status_that_sync_takes(ctest_t *test) {
    const evplan_kind *kind;
    CHECK(test, build_front());
    kind = evplan_kind_of(&plan, 0, MCP_SIGNIN_FETCH_STATUS);
    CHECK(test, kind != NULL);
    if (kind == NULL) return;
    CHECK(test, kind->entry == &signin_fetch_status_entry);
    CHECK(test, (kind->flags & EVPLAN_EMITTED) != 0);
}

CTEST_SUITE("outside_front",
            {"front_takes_the_fetch_now_that_sync_sends", t_front_takes_the_fetch_now_that_sync_sends},
            {"front_gives_the_fetch_status_that_sync_takes", t_front_gives_the_fetch_status_that_sync_takes})
