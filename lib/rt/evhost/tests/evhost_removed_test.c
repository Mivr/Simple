#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evhost/tests/kit.h"

enum { FILE_CAP = 65536 };

static const ev_module quiet_module = {.name = "log.quiet", .state_bytes = sizeof(audit_seen)};
static audit_seen quiet_state;
static const ev_instance quiet_instances[] = {
    {.module = &quiet_module, .state = &quiet_state, .state_bytes = sizeof(audit_seen)},
};
static const ev_subsystem quiet_subsystems[] = {
    {.name = "log", .catalog = &audit_log_catalog, .instances = quiet_instances, .instance_count = 1},
};
static const ev_system quiet_system = {.name = "audit", .subsystems = quiet_subsystems, .subsystem_count = 1,
                                       .foreign = &audit_foreign_catalog, .step_bytes = PAIR_STEP_BYTES};
static const ev_system *g_systems[3];
static ev_application g_unrouted;
static unsigned char g_before[FILE_CAP];
static unsigned char g_after[FILE_CAP];

static const ev_application *unrouted_application(void) {
    g_systems[0] = trio_late_application.systems[0];
    g_systems[1] = trio_late_application.systems[1];
    g_systems[2] = &quiet_system;
    g_unrouted = trio_late_application;
    g_unrouted.systems = g_systems;
    g_unrouted.route_count = 2;
    return &g_unrouted;
}

static void order_pending(ctest_t *test) {
    kit_reset();
    CHECK_EQ_I64(test, kit_open_app(&trio_late_application), EVHOST_OK);
    CHECK_EQ_I64(test, kit_ask(9, ACT_ORDER), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_OK);
    CHECK_EQ_U64(test, evlink_pending(&kit_host.links, AUDIT), 1);
    evhost_close(&kit_host);
}

static uint64_t file_bytes(unsigned char *into) {
    uint64_t size = 0;
    return kit_read_file(into, FILE_CAP, &size) ? size : UINT64_MAX;
}

static void t_removed_route_with_pending_record_is_links_file_unchanged(ctest_t *test) {
    evhost_config config;
    evhost_report report;
    uint64_t size;
    uint64_t steps;
    uint32_t records;
    order_pending(test);
    size = file_bytes(g_before);
    records = kit_walk();
    steps = simfs_steps(&kit_fs);
    config = kit_config(unrouted_application());
    CHECK_EQ_I64(test, kit_open(&config, &report), EVHOST_LINKS);
    CHECK_EQ_U64(test, simfs_steps(&kit_fs), steps);
    CHECK_EQ_I64(test, report.result, EVHOST_LINKS);
    CHECK_EQ_I64(test, report.links, EVLINK_DROPPED);
    CHECK(test, !evhost_is_open(&kit_host));
    CHECK(test, !kit_lock_held());
    CHECK_EQ_U64(test, kit_outlet.count, 0);
    CHECK_EQ_U64(test, file_bytes(g_after), size);
    CHECK_EQ_I64(test, memcmp(g_before, g_after, (size_t)size), 0);
    CHECK_EQ_U64(test, kit_walk(), records);
    CHECK_EQ_U64(test, kit_count_kind(records, FRONT, EV_KIND_STARTED), 1);
}

static void t_refused_open_writes_no_start_and_the_route_can_return(ctest_t *test) {
    evhost_config config;
    order_pending(test);
    config = kit_config(unrouted_application());
    CHECK_EQ_I64(test, kit_open(&config, NULL), EVHOST_LINKS);
    CHECK_EQ_U64(test, evhost_starts(&kit_host), 0);
    CHECK_EQ_I64(test, kit_open_app(&trio_late_application), EVHOST_OK);
    CHECK_EQ_I64(test, kit_drain(NULL), EVHOST_IDLE);
    CHECK_EQ_U64(test, pair_audit_state()->orders, 1);
    CHECK_EQ_U64(test, kit_count_kind(kit_walk(), AUDIT, AUDIT_ORDER), 1);
    CHECK(test, kit_states_match());
}

static void t_a_removed_route_with_nothing_pending_opens(ctest_t *test) {
    evhost_config config;
    order_pending(test);
    CHECK_EQ_I64(test, kit_open_app(&trio_late_application), EVHOST_OK);
    CHECK_EQ_I64(test, kit_drain(NULL), EVHOST_IDLE);
    evhost_close(&kit_host);
    config = kit_config(unrouted_application());
    CHECK_EQ_I64(test, kit_open(&config, NULL), EVHOST_OK);
    CHECK_EQ_U64(test, evlink_pending(&kit_host.links, AUDIT), 0);
}

static void t_a_removed_route_whose_source_system_is_gone_is_systems_first(ctest_t *test) {
    evhost_report report;
    evhost_config config;
    uint64_t steps;
    kit_reset();
    CHECK_EQ_I64(test, kit_open_app(&trio_late_application), EVHOST_OK);
    CHECK_EQ_I64(test, kit_ask(4, ACT_ORDER), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_OK);
    evhost_close(&kit_host);
    steps = simfs_steps(&kit_fs);
    config = kit_config(&pair_application);
    CHECK_EQ_I64(test, kit_open(&config, &report), EVHOST_SYSTEMS);
    CHECK_EQ_I64(test, report.links, EVLINK_SYSTEMS);
    CHECK_EQ_U64(test, simfs_steps(&kit_fs), steps);
    CHECK(test, !evhost_is_open(&kit_host));
}

CTEST_SUITE("evhost_removed",
            {"removed_route_with_pending_record_is_links_file_unchanged",
             t_removed_route_with_pending_record_is_links_file_unchanged},
            {"refused_open_writes_no_start_and_the_route_can_return",
             t_refused_open_writes_no_start_and_the_route_can_return},
            {"a_removed_route_with_nothing_pending_opens", t_a_removed_route_with_nothing_pending_opens},
            {"a_removed_route_whose_source_system_is_gone_is_systems_first",
             t_a_removed_route_whose_source_system_is_gone_is_systems_first})
