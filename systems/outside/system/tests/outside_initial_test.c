#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/declare/declare.h"
#include "lib/mod/outcall/outcall.h"
#include "systems/outside/sync/catalog/sync_catalog.h"
#include "systems/outside/system/outside_system.h"

static const declare_state *sync_initial(void) {
    const ev_subsystem *subsystem = &outside_system.subsystems[3];
    return subsystem->instances[subsystem->instance_count - 2].initial;
}

static void t_the_initial_table_equals_sync_table(ctest_t *test) {
    const declare_state *initial = sync_initial();
    CHECK(test, initial != NULL);
    if (initial == NULL) return;
    CHECK(test, initial->table.tools == sync_table.tools);
    CHECK_EQ_U64(test, initial->table.tool_count, sync_table.tool_count);
    CHECK_EQ_U64(test, sync_table.tool_count, SYNC_TOOLS);
    CHECK(test, initial->table.families == sync_table.families);
    CHECK(test, initial->table.actions == sync_table.actions);
    CHECK(test, initial->table.server == sync_table.server);
    CHECK(test, initial->table.endpoints == sync_table.endpoints);
}

static void t_the_table_holds_tools_only(ctest_t *test) {
    const declare_state *initial = sync_initial();
    CHECK(test, initial != NULL);
    if (initial == NULL) return;
    CHECK_EQ_U64(test, initial->table.family_count + initial->table.action_count + initial->table.endpoint_count, 0);
    CHECK(test, initial->table.server == NULL);
}

static void t_the_own_address_of_the_initial_is_the_sync_slot(ctest_t *test) {
    const declare_state *initial = sync_initial();
    CHECK(test, initial != NULL);
    if (initial == NULL) return;
    CHECK_EQ_U64(test, initial->progress.own.system, OUTSIDE_SYSTEM_NUMBER);
    CHECK_EQ_U64(test, initial->progress.own.slot, OUTSIDE_SYNC_SLOT);
}

static void check_queue_initial(ctest_t *test, const ev_subsystem *subsystem) {
    const ev_instance *queue = &subsystem->instances[subsystem->instance_count - 1];
    const outcall_state *initial = queue->initial;
    CHECK_EQ_STR(test, queue->module->name, "outcall.queue");
    CHECK(test, initial != NULL);
    if (initial == NULL) return;
    CHECK_EQ_U64(test, initial->blobs.system, OUTSIDE_SYSTEM_NUMBER);
    CHECK_EQ_U64(test, initial->calls.count, 0);
}

static void t_every_queue_names_the_system_in_its_blob_counts(ctest_t *test) {
    check_queue_initial(test, &outside_system.subsystems[0]);
    check_queue_initial(test, &outside_system.subsystems[1]);
    check_queue_initial(test, &outside_system.subsystems[2]);
}

static void t_the_other_instances_have_no_initial(ctest_t *test) {
    for (uint16_t sub = 0; sub < 3; sub++) {
        const ev_subsystem *subsystem = &outside_system.subsystems[sub];
        for (uint16_t index = 0; index + 1 < subsystem->instance_count; index++) {
            CHECK(test, subsystem->instances[index].initial == NULL);
        }
    }
    for (uint16_t index = 0; index < outside_system.shared_count; index++) CHECK(test, outside_system.shared[index].initial == NULL);
}

CTEST_SUITE("outside_initial",
            {"the_initial_table_equals_sync_table", t_the_initial_table_equals_sync_table},
            {"the_table_holds_tools_only", t_the_table_holds_tools_only},
            {"the_own_address_of_the_initial_is_the_sync_slot", t_the_own_address_of_the_initial_is_the_sync_slot},
            {"every_queue_names_the_system_in_its_blob_counts", t_every_queue_names_the_system_in_its_blob_counts},
            {"the_other_instances_have_no_initial", t_the_other_instances_have_no_initial})
