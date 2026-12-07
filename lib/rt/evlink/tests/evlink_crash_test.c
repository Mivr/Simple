#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evlink/evlink.h"
#include "lib/rt/evlink/tests/link_apps.h"
#include "lib/rt/evlink/tests/link_kit.h"

enum { RECORDS_CAP = 512, SYSTEMS = 3 };

static kit_host g_host;
static kit_host g_replay;
static kit_record g_records[RECORDS_CAP];

static const kit_step SCENARIO[] = {
    {KIT_OPEN, 0, 0, 0},
    {KIT_EMIT, ALPHA, ALPHA_NOTE, 3},
    {KIT_EMIT, GAMMA, GAMMA_NOTE, 2},
    {KIT_EMIT, ALPHA, ALPHA_MARK, 2},
    {KIT_DELIVER, BETA, 0, 2},
    {KIT_DELIVER, GAMMA, 0, 2},
    {KIT_EMIT, ALPHA, ALPHA_NOTE, 2},
    {KIT_DELIVER, BETA, 0, 3},
    {KIT_REFUSE, BETA, 0, ALPHA + 1},
    {KIT_DELIVER, ALPHA, 0, 1},
    {KIT_OPEN, 0, 0, 0},
    {KIT_DELIVER, BETA, 0, 1},
    {KIT_EMIT, GAMMA, GAMMA_NOTE, 1},
    {KIT_DRAIN, 0, 0, 0},
};

static bool trio_routes_into(const kit_record *record, uint16_t target) {
    uint16_t from = (uint16_t)(record->system - 1u);
    if (record->type != RAWFILE_EVENT || from == target) return false;
    if (record->kind == EV_KIND_STEP_REFUSED) return record->refusal_origin == target + 1u;
    if (from == ALPHA && record->kind == ALPHA_NOTE) return target == BETA || target == GAMMA;
    return from == GAMMA && record->kind == GAMMA_NOTE && target == BETA;
}

static uint32_t deliveries_of(uint32_t count, const kit_record *origin, uint16_t target) {
    uint32_t found = 0;
    uint32_t index;
    for (index = 0; index < count; index++) {
        const kit_record *record = &g_records[index];
        if (record->type != RAWFILE_RECEIVED || record->system != target + 1u) continue;
        if (record->origin.offset == origin->offset && record->origin.system == origin->system) found++;
    }
    return found;
}

static uint32_t received_count(uint32_t count) {
    uint32_t found = 0;
    uint32_t index;
    for (index = 0; index < count; index++) found += g_records[index].type == RAWFILE_RECEIVED;
    return found;
}

static uint32_t routed_records_delivered_once(void) {
    uint32_t count = evlink_kit_records(g_records, RECORDS_CAP);
    uint32_t routed = 0;
    uint32_t index;
    uint16_t target;
    if (count == UINT32_MAX) return UINT32_MAX;
    for (index = 0; index < count; index++) {
        for (target = 0; target < SYSTEMS; target++) {
            if (!trio_routes_into(&g_records[index], target)) continue;
            if (deliveries_of(count, &g_records[index], target) != 1) return UINT32_MAX;
            routed++;
        }
    }
    return routed == received_count(count) ? routed : UINT32_MAX;
}

static bool replay_is_clean(const evplan *plan) {
    uint16_t target;
    if (link_kit_replay(&g_replay, plan) != EVLINK_OK) return false;
    for (target = 0; target < SYSTEMS; target++) {
        if (evlink_pending(&g_replay.links, target) != 0) return false;
    }
    return true;
}

static uint64_t clean_run_steps(ctest_t *test, const evplan **plan) {
    CHECK(test, link_kit_start());
    *plan = kit_plan(0, &trio_application);
    CHECK(test, evlink_kit_run(&g_host, *plan, SCENARIO, sizeof SCENARIO / sizeof SCENARIO[0]));
    CHECK(test, replay_is_clean(kit_plan(1, &trio_application)));
    CHECK_EQ_U64(test, routed_records_delivered_once(), 14);
    return simfs_steps(link_kit_fs());
}

static void t_delivery_is_exactly_once_across_a_crash_at_every_step(ctest_t *test) {
    const evplan *plan = NULL;
    uint64_t steps = clean_run_steps(test, &plan);
    uint64_t step;
    simfs_fault_t die;
    CHECK(test, steps > 40);
    for (step = 1; step <= steps; step++) {
        bool finished;
        die = (simfs_fault_t){SIMFS_FAULT_DIE, step};
        CHECK(test, link_kit_start());
        plan = kit_plan(0, &trio_application);
        CHECK(test, simfs_fault(link_kit_fs(), &die));
        finished = evlink_kit_run(&g_host, plan, SCENARIO, sizeof SCENARIO / sizeof SCENARIO[0]);
        CHECK(test, !finished || step == steps);
        CHECK(test, simfs_revive(link_kit_fs()));
        CHECK_EQ_U64(test, evlink_kit_open(&g_host, plan), EVLINK_OK);
        CHECK_EQ_U64(test, evlink_kit_drain(&g_host), RAWFILE_OK);
        CHECK(test, replay_is_clean(kit_plan(1, &trio_application)));
        CHECK(test, routed_records_delivered_once() != UINT32_MAX);
    }
}

static void t_route_added_by_new_build_delivers_nothing_old(ctest_t *test) {
    uint64_t end;
    uint32_t count;
    CHECK(test, link_kit_start());
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, &evlink_pair_application)), EVLINK_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_MARK, 2), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, evlink_kit_drain(&g_host), RAWFILE_OK);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, &pair_marked_application)), EVLINK_OK);
    end = rawfile_synced_end(&g_host.file);
    CHECK_EQ_U64(test, evlink_kit_drain(&g_host), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_MARK, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, evlink_kit_drain(&g_host), RAWFILE_OK);
    count = evlink_kit_records(g_records, RECORDS_CAP);
    CHECK_EQ_U64(test, received_count(count), 2);
    CHECK_EQ_U64(test, g_records[count - 1].kind, BETA_MARK);
    CHECK(test, g_records[count - 1].origin.offset >= end);
    CHECK(test, replay_is_clean(kit_plan(1, &pair_marked_application)));
}

static uint32_t delivered_into(uint32_t count, uint16_t target) {
    uint32_t found = 0;
    uint32_t index;
    for (index = 0; index < count; index++) {
        found += g_records[index].type == RAWFILE_RECEIVED && g_records[index].system == target + 1u;
    }
    return found;
}

static void t_backfill_into_new_system_delivers_whole_history_once(ctest_t *test) {
    uint32_t count;
    CHECK(test, link_kit_start());
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, &evlink_pair_application)), EVLINK_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 3), RAWFILE_OK);
    CHECK_EQ_U64(test, evlink_kit_drain(&g_host), RAWFILE_OK);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, &evlink_trio_backfill_application)), EVLINK_OK);
    CHECK_EQ_U64(test, kit_deliver(&g_host, GAMMA, 2), RAWFILE_OK);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, &evlink_trio_backfill_application)), EVLINK_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, evlink_kit_drain(&g_host), RAWFILE_OK);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, &evlink_trio_backfill_application)), EVLINK_OK);
    CHECK_EQ_U64(test, evlink_kit_drain(&g_host), RAWFILE_OK);
    count = evlink_kit_records(g_records, RECORDS_CAP);
    CHECK_EQ_U64(test, delivered_into(count, GAMMA), 4);
    CHECK_EQ_U64(test, delivered_into(count, BETA), 4);
    CHECK_EQ_U64(test, routed_records_delivered_once(), 8);
    CHECK(test, replay_is_clean(kit_plan(1, &evlink_trio_backfill_application)));
}

static void converted_file(ctest_t *test) {
    kit_received received;
    CHECK(test, link_kit_start());
    CHECK_EQ_U64(test, kit_create_import(&g_host), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 3), RAWFILE_OK);
    received = kit_received_of(&g_host, 0, BETA, BETA_NOTE);
    kit_group_begin(&g_host);
    CHECK(test, kit_group_received(&g_host, &received));
    CHECK_EQ_U64(test, kit_group_commit(&g_host), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, GAMMA, GAMMA_NOTE, 1), RAWFILE_OK);
}

static void t_imported_range_is_never_delivered_nor_redelivered(ctest_t *test) {
    uint64_t imported;
    uint32_t count;
    uint32_t index;
    converted_file(test);
    CHECK_EQ_U64(test, kit_end_import(&g_host, 3), RAWFILE_OK);
    imported = rawfile_synced_end(&g_host.file);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, &evlink_trio_backfill_application)), EVLINK_OK);
    CHECK_EQ_U64(test, evlink_last_step_group(&g_host.links), 0);
    CHECK(test, !evlink_prior_outlet(&g_host.links, BETA, EV_KIND_STEP_REFUSED));
    CHECK_EQ_U64(test, evlink_pending(&g_host.links, BETA) + evlink_pending(&g_host.links, GAMMA), 0);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, evlink_kit_drain(&g_host), RAWFILE_OK);
    count = evlink_kit_records(g_records, RECORDS_CAP);
    CHECK_EQ_U64(test, delivered_into(count, BETA) + delivered_into(count, GAMMA), 3);
    for (index = 0; index < count; index++) {
        if (g_records[index].type == RAWFILE_RECEIVED && g_records[index].offset > imported) {
            CHECK(test, g_records[index].origin.offset > imported);
        }
    }
    CHECK(test, replay_is_clean(kit_plan(1, &evlink_trio_backfill_application)));
    CHECK_EQ_U64(test, evlink_import_end(&g_replay.links), imported);
}

static void t_unfinished_import_refuses_the_open(ctest_t *test) {
    uint64_t size;
    converted_file(test);
    size = link_kit_file_size();
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, &trio_application)), EVLINK_IMPORT);
    CHECK_EQ_U64(test, link_kit_file_size(), size);
    CHECK_EQ_U64(test, link_kit_replay(&g_replay, kit_plan(1, &trio_application)), EVLINK_OK);
    CHECK_EQ_U64(test, g_replay.links.import_state, 1);
    CHECK_EQ_U64(test, evlink_import_end(&g_replay.links), 0);
}

CTEST_SUITE("evlink_crash",
            {"delivery_is_exactly_once_across_a_crash_at_every_step",
             t_delivery_is_exactly_once_across_a_crash_at_every_step},
            {"route_added_by_new_build_delivers_nothing_old", t_route_added_by_new_build_delivers_nothing_old},
            {"backfill_into_new_system_delivers_whole_history_once",
             t_backfill_into_new_system_delivers_whole_history_once},
            {"imported_range_is_never_delivered_nor_redelivered", t_imported_range_is_never_delivered_nor_redelivered},
            {"unfinished_import_refuses_the_open", t_unfinished_import_refuses_the_open})
