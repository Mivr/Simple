#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evlink/evlink.h"
#include "lib/rt/evlink/tests/link_apps.h"
#include "lib/rt/evlink/tests/link_kit.h"

enum { RECORDS_CAP = 128, NO_KIND = 0xFFFF };

static kit_host g_host;
static kit_record g_records[RECORDS_CAP];

static const evplan *trio_file(ctest_t *test) {
    const evplan *plan;
    CHECK(test, link_kit_start());
    plan = kit_plan(0, &trio_application);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, plan), EVLINK_OK);
    return plan;
}

static void expect_peek(ctest_t *test, uint16_t target, uint32_t event, uint16_t kind) {
    evlink_delivery delivery;
    CHECK_EQ_U64(test, evlink_peek(&g_host.links, target, &delivery), EVLINK_OK);
    CHECK_EQ_U64(test, delivery.target, target);
    CHECK_EQ_U64(test, delivery.kind, kind);
    CHECK_EQ_U64(test, delivery.record.offset, g_host.events[event].offset);
    CHECK_EQ_U64(test, delivery.record.system, g_host.events[event].system);
    CHECK_EQ_U64(test, delivery.record.head.seq, g_host.events[event].seq);
    evlink_take(&g_host.links, target);
}

static void expect_end(ctest_t *test, uint16_t target) {
    evlink_delivery delivery;
    CHECK_EQ_U64(test, evlink_peek(&g_host.links, target, &delivery), EVLINK_END);
    CHECK_EQ_U64(test, g_host.links.targets[target].next, rawfile_synced_end(&g_host.file));
}

static void t_peek_and_take_follow_file_order_across_routes(ctest_t *test) {
    trio_file(test);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, GAMMA, GAMMA_NOTE, 2), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 1), RAWFILE_OK);
    expect_peek(test, BETA, 0, BETA_NOTE);
    expect_peek(test, BETA, 1, BETA_NOTE);
    expect_peek(test, BETA, 2, BETA_NOTE);
    expect_peek(test, BETA, 3, BETA_NOTE);
    expect_end(test, BETA);
}

static void t_many_to_one_routes_deliver_into_one_kind(ctest_t *test) {
    uint16_t kind = NO_KIND;
    trio_file(test);
    CHECK_EQ_U64(test, kit_emit(&g_host, GAMMA, GAMMA_NOTE, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 1), RAWFILE_OK);
    expect_peek(test, BETA, 0, BETA_NOTE);
    expect_peek(test, BETA, 1, BETA_NOTE);
    expect_end(test, BETA);
    CHECK_EQ_U64(test, evlink_kit_records(g_records, RECORDS_CAP), 3);
    CHECK(test, !evlink_routed(&g_host.links, NULL, BETA, &kind));
}

static void t_two_routes_out_of_one_system_deliver_to_both(ctest_t *test) {
    trio_file(test);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 2), RAWFILE_OK);
    expect_peek(test, GAMMA, 0, GAMMA_NOTE);
    expect_peek(test, BETA, 0, BETA_NOTE);
    expect_peek(test, GAMMA, 1, GAMMA_NOTE);
    expect_peek(test, BETA, 1, BETA_NOTE);
    expect_end(test, GAMMA);
    expect_end(test, BETA);
    expect_end(test, ALPHA);
}

static void t_received_record_is_never_forwarded(ctest_t *test) {
    trio_file(test);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_deliver(&g_host, GAMMA, 8), RAWFILE_OK);
    CHECK_EQ_U64(test, g_host.delivered, 1);
    expect_peek(test, BETA, 0, BETA_NOTE);
    expect_end(test, BETA);
}

static void t_routed_refusal_reaches_its_origin_system(ctest_t *test) {
    trio_file(test);
    CHECK_EQ_U64(test, kit_refuse(&g_host, BETA, ALPHA + 1), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_refuse(&g_host, BETA, GAMMA + 1), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_refuse(&g_host, ALPHA, ALPHA + 1), RAWFILE_OK);
    expect_peek(test, ALPHA, 0, EV_KIND_STEP_REFUSED);
    expect_end(test, ALPHA);
    expect_peek(test, GAMMA, 1, EV_KIND_STEP_REFUSED);
    expect_end(test, GAMMA);
    expect_end(test, BETA);
    CHECK_EQ_U64(test, kit_deliver(&g_host, ALPHA, 8), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_deliver(&g_host, ALPHA, 8), RAWFILE_OK);
    CHECK_EQ_U64(test, g_host.delivered, 0);
}

static void t_position_after_received_moves_past_origin(ctest_t *test) {
    const evplan *plan = trio_file(test);
    const kit_event *second;
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 3), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_deliver(&g_host, BETA, 2), RAWFILE_OK);
    second = &g_host.events[1];
    CHECK_EQ_U64(test, evlink_kit_walk(&g_host, plan, false), EVLINK_OK);
    CHECK_EQ_U64(test, g_host.links.targets[BETA].next, second->offset + 48u + ((second->len + 7u) & ~7u));
    CHECK_EQ_U64(test, kit_write_open(&g_host), EVLINK_OK);
    expect_peek(test, BETA, 2, BETA_NOTE);
    expect_end(test, BETA);
}

static void t_peek_reads_only_the_synced_part_and_continues(ctest_t *test) {
    trio_file(test);
    expect_end(test, BETA);
    kit_group_begin(&g_host);
    CHECK(test, kit_group_event(&g_host, ALPHA, ALPHA_NOTE));
    expect_end(test, BETA);
    CHECK_EQ_U64(test, kit_group_commit(&g_host), RAWFILE_OK);
    expect_peek(test, BETA, 0, BETA_NOTE);
    expect_end(test, BETA);
}

static void t_pending_counts_routed_records_after_position(ctest_t *test) {
    evlink_delivery delivery;
    trio_file(test);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 5), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_MARK, 3), RAWFILE_OK);
    CHECK_EQ_U64(test, evlink_pending(&g_host.links, BETA), 5);
    CHECK_EQ_U64(test, kit_deliver(&g_host, BETA, 2), RAWFILE_OK);
    CHECK_EQ_U64(test, evlink_peek(&g_host.links, BETA, &delivery), EVLINK_OK);
    CHECK_EQ_U64(test, evlink_pending(&g_host.links, BETA), 3);
    expect_peek(test, BETA, 2, BETA_NOTE);
    CHECK_EQ_U64(test, evlink_pending(&g_host.links, BETA), 2);
    CHECK_EQ_U64(test, evlink_pending(&g_host.links, ALPHA), 0);
    CHECK_EQ_U64(test, evlink_pending(&g_host.links, EV_MAX_SYSTEMS), 0);
    CHECK_EQ_U64(test, evlink_pending(NULL, BETA), 0);
}

static void t_routed_maps_kind_and_respects_since(ctest_t *test) {
    rawfile_record record;
    uint16_t kind = NO_KIND;
    trio_file(test);
    memset(&record, 0, sizeof record);
    record = (rawfile_record){.type = RAWFILE_EVENT, .system = ALPHA + 1, .offset = 64};
    record.head.kind = ALPHA_NOTE;
    CHECK(test, evlink_routed(&g_host.links, &record, GAMMA, &kind));
    CHECK_EQ_U64(test, kind, GAMMA_NOTE);
    CHECK(test, !evlink_routed(&g_host.links, &record, ALPHA, &kind));
    g_host.links.routes[1].since = 72;
    CHECK(test, !evlink_routed(&g_host.links, &record, GAMMA, &kind));
    record.offset = 72;
    CHECK(test, evlink_routed(&g_host.links, &record, GAMMA, &kind));
    record.type = RAWFILE_RECEIVED;
    CHECK(test, !evlink_routed(&g_host.links, &record, GAMMA, &kind));
    record.type = RAWFILE_EVENT;
    record.head.kind = ALPHA_MARK;
    CHECK(test, !evlink_routed(&g_host.links, &record, GAMMA, &kind));
    CHECK(test, !evlink_routed(&g_host.links, &record, EV_MAX_SYSTEMS, &kind));
    CHECK(test, !evlink_routed(&g_host.links, &record, GAMMA, NULL));
}

static void t_peek_reports_a_damaged_record_and_bad_targets(ctest_t *test) {
    evlink_delivery delivery;
    trio_file(test);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 1), RAWFILE_OK);
    CHECK(test, kit_flip_file_byte(g_host.events[0].offset + 50));
    CHECK_EQ_U64(test, evlink_peek(&g_host.links, BETA, &delivery), EVLINK_CORRUPT);
    CHECK_EQ_U64(test, evlink_peek(&g_host.links, EV_MAX_SYSTEMS, &delivery), EVLINK_ARG);
    CHECK_EQ_U64(test, evlink_peek(&g_host.links, BETA, NULL), EVLINK_ARG);
    CHECK_EQ_U64(test, evlink_peek(NULL, BETA, &delivery), EVLINK_ARG);
    rawfile_close(&g_host.file);
    g_host.links.targets[GAMMA].ready = false;
    CHECK_EQ_U64(test, evlink_peek(&g_host.links, GAMMA, &delivery), EVLINK_IO);
}

static void t_peek_before_begin_is_arg_and_take_without_peek_does_nothing(ctest_t *test) {
    const evplan *plan = trio_file(test);
    evlink_delivery delivery;
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, evlink_kit_walk(&g_host, plan, false), EVLINK_OK);
    g_host.links.targets[GAMMA].known = false;
    CHECK_EQ_U64(test, evlink_peek(&g_host.links, GAMMA, &delivery), EVLINK_ARG);
    evlink_take(&g_host.links, BETA);
    CHECK_EQ_U64(test, g_host.links.targets[BETA].next, 64);
    evlink_take(NULL, BETA);
    evlink_take(&g_host.links, EV_MAX_SYSTEMS);
    expect_peek(test, BETA, 0, BETA_NOTE);
}

CTEST_SUITE("evlink_cursor",
            {"peek_and_take_follow_file_order_across_routes", t_peek_and_take_follow_file_order_across_routes},
            {"many_to_one_routes_deliver_into_one_kind", t_many_to_one_routes_deliver_into_one_kind},
            {"two_routes_out_of_one_system_deliver_to_both", t_two_routes_out_of_one_system_deliver_to_both},
            {"received_record_is_never_forwarded", t_received_record_is_never_forwarded},
            {"routed_refusal_reaches_its_origin_system", t_routed_refusal_reaches_its_origin_system},
            {"position_after_received_moves_past_origin", t_position_after_received_moves_past_origin},
            {"peek_reads_only_the_synced_part_and_continues", t_peek_reads_only_the_synced_part_and_continues},
            {"pending_counts_routed_records_after_position", t_pending_counts_routed_records_after_position},
            {"routed_maps_kind_and_respects_since", t_routed_maps_kind_and_respects_since},
            {"peek_reports_a_damaged_record_and_bad_targets", t_peek_reports_a_damaged_record_and_bad_targets},
            {"peek_before_begin_is_arg_and_take_without_peek_does_nothing",
             t_peek_before_begin_is_arg_and_take_without_peek_does_nothing})
