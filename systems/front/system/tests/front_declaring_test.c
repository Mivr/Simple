#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/declare/declare.h"
#include "systems/front/system/front_table.h"
#include "systems/front/system/tests/front_rig.h"

enum { ANSWER_ROOM = 70000, EARLY_CONN = 31, LATER_CONN = 32, SUBSYSTEMS_MAX = 4, VARIANT_ENDPOINTS = 2 };

static const char declaring[] = "HTTP/1.1 503 Service Unavailable\r\nRetry-After: 1\r\n";
static const char served[] = "HTTP/1.1 200";
static char answer[ANSWER_ROOM];
static ev_instance variant_instances[FRONT_INSTANCES];
static ev_subsystem variant_subsystems[SUBSYSTEMS_MAX];
static ev_system variant_front;
static const ev_system *variant_systems[RIG_SYSTEMS];
static ev_application variant_application;
static declare_state variant_declare;
static declare_action variant_actions[FRONT_ACTIONS];
static declare_endpoint variant_endpoints[VARIANT_ENDPOINTS];

static bool answered_with(uint64_t conn, const char *start) {
    uint32_t length = rig_answer_of(conn, answer, sizeof answer);
    return length >= strlen(start) && memcmp(answer, start, strlen(start)) == 0;
}

static bool call_answers(uint64_t conn, const char *start) {
    if (rig_push_call(conn, rig_call_body) != EVHOST_OK || rig_run_idle() != EVHOST_OK) return false;
    return answered_with(conn, start);
}

static uint32_t declare_index(const ev_subsystem *subsystem) {
    for (uint32_t index = 0; index < subsystem->instance_count && index < FRONT_INSTANCES; index++) {
        if (strcmp(subsystem->instances[index].module->name, "declare.rows") == 0) return index;
    }
    return FRONT_INSTANCES;
}

static const ev_application *variant_of(void (*change)(declare_table *table)) {
    uint32_t index = declare_index(&front_system.subsystems[0]);
    if (index >= FRONT_INSTANCES || front_system.subsystem_count > SUBSYSTEMS_MAX) return NULL;
    memcpy(variant_instances, front_system.subsystems[0].instances, sizeof variant_instances);
    memcpy(variant_subsystems, front_system.subsystems, front_system.subsystem_count * sizeof(ev_subsystem));
    memcpy(&variant_declare, variant_instances[index].initial, sizeof variant_declare);
    change(&variant_declare.table);
    variant_instances[index].initial = &variant_declare;
    variant_subsystems[0].instances = variant_instances;
    variant_front = front_system;
    variant_front.subsystems = variant_subsystems;
    memcpy(variant_systems, rig_application.systems, sizeof variant_systems);
    variant_systems[RIG_FRONT] = &variant_front;
    variant_application = rig_application;
    variant_application.systems = variant_systems;
    return &variant_application;
}

static void change_every_action_summary(declare_table *table) {
    memcpy(variant_actions, table->actions, sizeof variant_actions);
    for (uint32_t index = 0; index < FRONT_ACTIONS; index++) {
        variant_actions[index].summary = "A summary the next version words differently.";
    }
    table->actions = variant_actions;
}

static void add_a_malformed_endpoint(declare_table *table) {
    memset(variant_endpoints, 0, sizeof variant_endpoints);
    memcpy(variant_endpoints, table->endpoints, sizeof(declare_endpoint));
    variant_endpoints[1] = (declare_endpoint){.path = "/second", .verbs = 1, .serve = 2, .order = 1};
    table->endpoints = variant_endpoints;
    table->endpoint_count = VARIANT_ENDPOINTS;
}

static void t_a_new_log_is_503_until_complete(ctest_t *test) {
    uint32_t ticks = 0;
    CHECK(test, rig_open_as(&rig_application, false));
    CHECK(test, !rig_declared());
    CHECK(test, call_answers(EARLY_CONN, declaring));
    CHECK_EQ_U64(test, rig_open_calls(), 0);
    CHECK(test, rig_rest_until_declared(&ticks));
    CHECK(test, ticks > 0u);
    CHECK(test, call_answers(LATER_CONN, served));
    rig_close();
}

static void t_a_restart_on_a_full_log_is_complete_when_the_rows_are_back(ctest_t *test) {
    CHECK(test, rig_open());
    CHECK(test, rig_reopen(&rig_application));
    CHECK(test, rig_declared());
    CHECK(test, call_answers(LATER_CONN, served));
    rig_close();
}

static void t_an_upgrade_with_changed_rows_is_503_until_they_are_accepted(ctest_t *test) {
    const ev_application *upgraded = variant_of(change_every_action_summary);
    uint32_t ticks = 0;
    CHECK(test, upgraded != NULL);
    CHECK(test, rig_open());
    CHECK(test, rig_reopen(upgraded));
    CHECK(test, !rig_declared());
    CHECK(test, call_answers(EARLY_CONN, declaring));
    CHECK(test, rig_rest_until_declared(&ticks));
    CHECK(test, ticks > 0u);
    CHECK(test, call_answers(LATER_CONN, served));
    rig_close();
}

static void t_a_refused_row_keeps_503(ctest_t *test) {
    const ev_application *refusing = variant_of(add_a_malformed_endpoint);
    uint32_t ticks = 0;
    CHECK(test, refusing != NULL);
    CHECK(test, rig_open_as(refusing, false));
    CHECK(test, !rig_rest_until_declared(&ticks));
    CHECK(test, call_answers(EARLY_CONN, declaring));
    CHECK_EQ_U64(test, rig_open_calls(), 0);
    rig_close();
}

CTEST_SUITE("front_declaring", {"a_new_log_is_503_until_complete", t_a_new_log_is_503_until_complete},
            {"a_restart_on_a_full_log_is_complete_when_the_rows_are_back",
             t_a_restart_on_a_full_log_is_complete_when_the_rows_are_back},
            {"an_upgrade_with_changed_rows_is_503_until_they_are_accepted",
             t_an_upgrade_with_changed_rows_is_503_until_they_are_accepted},
            {"a_refused_row_keeps_503", t_a_refused_row_keeps_503})
