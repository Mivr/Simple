#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evlink/evlink.h"
#include "lib/rt/evlink/tests/link_apps.h"
#include "lib/rt/evlink/tests/link_kit.h"

static kit_host g_host;
static kit_host g_replay;

static const evplan *three_notes(ctest_t *test) {
    const evplan *plan;
    CHECK(test, link_kit_start());
    plan = kit_plan(0, &evlink_pair_application);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, plan), EVLINK_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 3), RAWFILE_OK);
    return plan;
}

static void deliver_by_hand(ctest_t *test, const kit_received *received) {
    kit_group_begin(&g_host);
    CHECK(test, kit_group_received(&g_host, received));
    CHECK_EQ_U64(test, kit_group_commit(&g_host), RAWFILE_OK);
}

static void deliver_note(ctest_t *test, uint32_t event) {
    kit_received received = kit_received_of(&g_host, event, BETA, BETA_NOTE);
    deliver_by_hand(test, &received);
}

static evlink_rc replay_pair(void) {
    return link_kit_replay(&g_replay, kit_plan(1, &evlink_pair_application));
}

static void t_model_accepts_each_routed_record_once_in_order(ctest_t *test) {
    kit_received first;
    kit_received second;
    uint64_t last;
    three_notes(test);
    first = kit_received_of(&g_host, 0, BETA, BETA_NOTE);
    second = kit_received_of(&g_host, 1, BETA, BETA_NOTE);
    kit_group_begin(&g_host);
    CHECK(test, kit_group_received(&g_host, &first));
    CHECK(test, kit_group_received(&g_host, &second));
    CHECK_EQ_U64(test, kit_group_commit(&g_host), RAWFILE_OK);
    last = rawfile_synced_end(&g_host.file);
    deliver_note(test, 2);
    CHECK_EQ_U64(test, replay_pair(), EVLINK_OK);
    CHECK_EQ_U64(test, evlink_pending(&g_replay.links, BETA), 0);
    CHECK_EQ_U64(test, evlink_pending(&g_replay.links, ALPHA), 0);
    CHECK_EQ_U64(test, evlink_last_step_group(&g_replay.links), last);
}

static void t_model_reports_a_duplicated_delivery(ctest_t *test) {
    three_notes(test);
    deliver_note(test, 0);
    deliver_note(test, 0);
    CHECK_EQ_U64(test, replay_pair(), EVLINK_MISMATCH);
}

static void t_model_reports_a_skipped_delivery(ctest_t *test) {
    three_notes(test);
    deliver_note(test, 1);
    CHECK_EQ_U64(test, replay_pair(), EVLINK_MISMATCH);
}

static void t_model_reports_a_changed_payload_byte(ctest_t *test) {
    kit_received received;
    three_notes(test);
    received = kit_received_of(&g_host, 0, BETA, BETA_NOTE);
    received.payload[received.len - 1] ^= 1u;
    deliver_by_hand(test, &received);
    CHECK_EQ_U64(test, replay_pair(), EVLINK_MISMATCH);
}

static void t_model_reports_a_kind_that_is_not_the_route_kind(ctest_t *test) {
    kit_received received;
    three_notes(test);
    received = kit_received_of(&g_host, 0, BETA, BETA_MARK);
    deliver_by_hand(test, &received);
    CHECK_EQ_U64(test, replay_pair(), EVLINK_MISMATCH);
}

static void t_model_reports_a_time_that_is_not_the_origin_time(ctest_t *test) {
    kit_received received;
    three_notes(test);
    received = kit_received_of(&g_host, 0, BETA, BETA_NOTE);
    received.time_us += 1;
    deliver_by_hand(test, &received);
    CHECK_EQ_U64(test, replay_pair(), EVLINK_MISMATCH);
}

static void t_model_reports_a_length_that_is_not_the_origin_length(ctest_t *test) {
    kit_received received;
    three_notes(test);
    received = kit_received_of(&g_host, 0, BETA, BETA_NOTE);
    received.len += 1;
    deliver_by_hand(test, &received);
    CHECK_EQ_U64(test, replay_pair(), EVLINK_MISMATCH);
}

static void t_model_reports_a_wrong_origin_system_seq_or_offset(ctest_t *test) {
    kit_received received;
    uint32_t variant;
    for (variant = 0; variant < 3; variant++) {
        three_notes(test);
        received = kit_received_of(&g_host, 0, BETA, BETA_NOTE);
        if (variant == 0) received.origin.system = 3;
        if (variant == 1) received.origin.seq += 1;
        if (variant == 2) received.origin.offset += 8;
        deliver_by_hand(test, &received);
        CHECK_EQ_U64(test, replay_pair(), EVLINK_MISMATCH);
    }
}

static void t_model_takes_an_origin_earlier_in_the_same_group(ctest_t *test) {
    kit_received received;
    three_notes(test);
    deliver_note(test, 0);
    deliver_note(test, 1);
    deliver_note(test, 2);
    kit_group_begin(&g_host);
    CHECK(test, kit_group_event(&g_host, ALPHA, ALPHA_NOTE));
    received = kit_received_of(&g_host, 3, BETA, BETA_NOTE);
    CHECK(test, kit_group_received(&g_host, &received));
    CHECK_EQ_U64(test, kit_group_commit(&g_host), RAWFILE_OK);
    CHECK_EQ_U64(test, replay_pair(), EVLINK_OK);
}

static kit_received ahead_of(uint64_t place) {
    kit_received received = kit_received_of(&g_host, 2, BETA, BETA_NOTE);
    uint64_t seq = received.origin.seq + 1u;
    received.origin.seq = seq;
    received.origin.offset = place;
    received.len = kit_event_len(seq);
    received.time_us = kit_event_time(ALPHA, seq);
    evlink_kit_payload(ALPHA, seq, received.payload, received.len);
    return received;
}

static uint32_t received_size(ctest_t *test) {
    kit_received probe = ahead_of(0);
    uint32_t size;
    kit_group_begin(&g_host);
    CHECK(test, kit_group_received(&g_host, &probe));
    size = g_host.used;
    g_host.next_seq[BETA]--;
    kit_group_begin(&g_host);
    return size;
}

static void put_ahead(ctest_t *test, bool later_group) {
    kit_received received;
    uint64_t base;
    three_notes(test);
    deliver_note(test, 0);
    deliver_note(test, 1);
    deliver_note(test, 2);
    base = rawfile_synced_end(&g_host.file);
    received = ahead_of(base + received_size(test) + (later_group ? RAWFILE_COMMIT_BYTES : 0u));
    kit_group_begin(&g_host);
    CHECK(test, kit_group_received(&g_host, &received));
    if (later_group) CHECK_EQ_U64(test, kit_group_commit(&g_host), RAWFILE_OK);
    CHECK(test, kit_group_event(&g_host, ALPHA, ALPHA_NOTE));
    CHECK_EQ_U64(test, kit_group_commit(&g_host), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_received_of(&g_host, 3, BETA, BETA_NOTE).origin.offset, received.origin.offset);
    CHECK_EQ_U64(test, replay_pair(), EVLINK_MISMATCH);
}

static void t_model_reports_an_origin_after_its_copy_in_the_same_group(ctest_t *test) {
    put_ahead(test, false);
}

static void t_model_reports_an_origin_in_a_later_group(ctest_t *test) {
    put_ahead(test, true);
}

static void t_model_counts_undelivered_records_as_pending(ctest_t *test) {
    three_notes(test);
    deliver_note(test, 0);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_MARK, 2), RAWFILE_OK);
    CHECK_EQ_U64(test, replay_pair(), EVLINK_OK);
    CHECK_EQ_U64(test, evlink_pending(&g_replay.links, BETA), 2);
}

static void t_stored_position_past_a_routed_record_is_skipped(ctest_t *test) {
    const evplan *plan = three_notes(test);
    deliver_note(test, 0);
    CHECK_EQ_U64(test, evlink_kit_walk(&g_host, plan, false), EVLINK_OK);
    g_host.links.targets[BETA].next = g_host.events[2].offset;
    CHECK_EQ_U64(test, kit_write_open(&g_host), EVLINK_OK);
    CHECK_EQ_U64(test, replay_pair(), EVLINK_SKIPPED);
}

static void t_stored_position_past_records_not_routed_is_kept(ctest_t *test) {
    const evplan *plan = three_notes(test);
    CHECK_EQ_U64(test, evlink_kit_drain(&g_host), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_MARK, 3), RAWFILE_OK);
    CHECK_EQ_U64(test, evlink_kit_walk(&g_host, plan, false), EVLINK_OK);
    g_host.links.targets[BETA].next = rawfile_synced_end(&g_host.file);
    CHECK_EQ_U64(test, kit_write_open(&g_host), EVLINK_OK);
    CHECK_EQ_U64(test, replay_pair(), EVLINK_OK);
    CHECK_EQ_U64(test, g_replay.links.targets[BETA].next, g_host.links.targets[BETA].next);
}

static void t_rewound_stored_position_does_not_rewind_the_model(ctest_t *test) {
    const evplan *plan = three_notes(test);
    deliver_note(test, 0);
    deliver_note(test, 1);
    CHECK_EQ_U64(test, evlink_kit_walk(&g_host, plan, false), EVLINK_OK);
    g_host.links.targets[BETA].next = 64;
    CHECK_EQ_U64(test, kit_write_open(&g_host), EVLINK_OK);
    CHECK_EQ_U64(test, replay_pair(), EVLINK_OK);
    deliver_note(test, 0);
    CHECK_EQ_U64(test, replay_pair(), EVLINK_MISMATCH);
}

static void t_received_into_a_target_no_open_lists_is_mismatch(ctest_t *test) {
    rawfile_record record;
    evlink_args args;
    three_notes(test);
    args = (evlink_args){kit_plan(1, &evlink_pair_application), &g_host.file, g_host.links.args.windows, KIT_WINDOW_BYTES,
                         true};
    CHECK(test, evlink_init(&g_replay.links, &args));
    memset(&record, 0, sizeof record);
    record = (rawfile_record){.type = RAWFILE_RECEIVED, .system = BETA + 1, .offset = 4096, .group = 4096};
    record.origin = (rawfile_origin){ALPHA + 1, 1, 64, 0};
    CHECK_EQ_U64(test, evlink_apply(&g_replay.links, &record), EVLINK_MISMATCH);
    record.system = 3;
    CHECK_EQ_U64(test, evlink_apply(&g_replay.links, &record), EVLINK_SYSTEMS);
}

static void t_model_routes_come_from_the_open_records(ctest_t *test) {
    const evplan *plan;
    CHECK(test, link_kit_start());
    plan = kit_plan(0, &trio_application);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, plan), EVLINK_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 2), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_deliver(&g_host, GAMMA, 2), RAWFILE_OK);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, &trio_less_application)), EVLINK_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, evlink_kit_drain(&g_host), RAWFILE_OK);
    CHECK_EQ_U64(test, link_kit_replay(&g_replay, kit_plan(1, &trio_less_application)), EVLINK_OK);
    CHECK_EQ_U64(test, g_replay.links.route_count, 2);
    CHECK_EQ_U64(test, evlink_pending(&g_replay.links, GAMMA), 0);
    CHECK_EQ_U64(test, evlink_pending(&g_replay.links, BETA), 0);
    CHECK_EQ_U64(test, link_kit_replay(&g_replay, kit_plan(1, &trio_application)), EVLINK_OK);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, &trio_less_application)), EVLINK_OK);
}

CTEST_SUITE("evlink_model",
            {"model_accepts_each_routed_record_once_in_order", t_model_accepts_each_routed_record_once_in_order},
            {"model_reports_a_duplicated_delivery", t_model_reports_a_duplicated_delivery},
            {"model_reports_a_skipped_delivery", t_model_reports_a_skipped_delivery},
            {"model_reports_a_changed_payload_byte", t_model_reports_a_changed_payload_byte},
            {"model_reports_a_kind_that_is_not_the_route_kind", t_model_reports_a_kind_that_is_not_the_route_kind},
            {"model_reports_a_time_that_is_not_the_origin_time", t_model_reports_a_time_that_is_not_the_origin_time},
            {"model_reports_a_length_that_is_not_the_origin_length",
             t_model_reports_a_length_that_is_not_the_origin_length},
            {"model_reports_a_wrong_origin_system_seq_or_offset", t_model_reports_a_wrong_origin_system_seq_or_offset},
            {"model_takes_an_origin_earlier_in_the_same_group", t_model_takes_an_origin_earlier_in_the_same_group},
            {"model_reports_an_origin_after_its_copy_in_the_same_group", t_model_reports_an_origin_after_its_copy_in_the_same_group},
            {"model_reports_an_origin_in_a_later_group", t_model_reports_an_origin_in_a_later_group},
            {"model_counts_undelivered_records_as_pending", t_model_counts_undelivered_records_as_pending},
            {"stored_position_past_a_routed_record_is_skipped", t_stored_position_past_a_routed_record_is_skipped},
            {"stored_position_past_records_not_routed_is_kept", t_stored_position_past_records_not_routed_is_kept},
            {"rewound_stored_position_does_not_rewind_the_model", t_rewound_stored_position_does_not_rewind_the_model},
            {"received_into_a_target_no_open_lists_is_mismatch", t_received_into_a_target_no_open_lists_is_mismatch},
            {"model_routes_come_from_the_open_records", t_model_routes_come_from_the_open_records})
