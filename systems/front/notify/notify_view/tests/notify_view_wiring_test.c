#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "lib/rt/evplan/evplan.h"
#include "systems/front/foreign/front_foreign.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/front/notify/alerts/alerts.h"
#include "systems/front/notify/notify_view/notify_view.h"
#include "systems/front/shared/front_people/front_people.h"

enum { KINDS = 512, REFS = 1024, INSTANCES = 32, STEP_BYTES = 1048576 };

static alerts_state alerts_instance;
static front_people_state people_instance;
static evplan plan;
static evwire_report report;
static evplan_kind kinds[KINDS];
static evplan_ref refs[REFS];
static evplan_instance instances[INSTANCES];

static const ev_instance notify_instances[] = {
    {.module = &alerts_module, .state = &alerts_instance, .state_bytes = sizeof alerts_instance},
    {.module = &notify_view_module},
};

static const ev_subsystem subsystems[] = {
    {.name = "mcp", .catalog = &mcp_catalog},
    {.name = "notify", .catalog = &notify_catalog, .instances = notify_instances, .instance_count = 2},
};

static const ev_instance shared[] = {
    {.module = &front_people_module, .state = &people_instance, .state_bytes = sizeof people_instance},
};

static const ev_system front = {.name = "front", .subsystems = subsystems, .subsystem_count = 2,
                                .foreign = &front_foreign, .shared = shared, .shared_count = 1,
                                .step_bytes = STEP_BYTES};

static const ev_system *const systems[] = {&front};

static const ev_application application = {.name = "front_notify", .systems = systems, .system_count = 1};

static evplan_rc build_plan(void) {
    evplan_args args = {.application = &application, .mode = EVWIRE_BENCH,
                        .tables = {kinds, KINDS, refs, REFS, instances, INSTANCES}};
    return evplan_build(&plan, &args, &report);
}

static void t_the_view_wires_into_front_beside_mcp_and_alerts(ctest_t *test) {
    CHECK_EQ_U64(test, build_plan(), EVPLAN_OK);
    CHECK_EQ_U64(test, report.finding, EVWIRE_OK);
}

static void t_the_kind_the_view_emits_is_mcps_call_reply(ctest_t *test) {
    CHECK(test, evcat_entry(&mcp_catalog, MCP_CALL_REPLY) == &call_reply_entry);
    CHECK(test, evcat_entry(&notify_catalog, NOTIFY_ANSWERED) == &notify_answered_entry);
    CHECK_EQ_U64(test, notify_view_module.handlers[0].emits[0].kind, MCP_CALL_REPLY);
}

CTEST_SUITE("notify_view_wiring",
            {"the_view_wires_into_front_beside_mcp_and_alerts", t_the_view_wires_into_front_beside_mcp_and_alerts},
            {"the_kind_the_view_emits_is_mcps_call_reply", t_the_kind_the_view_emits_is_mcps_call_reply})
