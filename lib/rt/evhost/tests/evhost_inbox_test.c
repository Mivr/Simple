#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evhost/tests/kit.h"

enum { FILE_CAP = 65536, WRONG_LENGTH = 64 };

typedef void (*damage_fn)(evinbox *inbox);

static evhost_config config;
static evhost_report report;
static unsigned char file_before[FILE_CAP];
static unsigned char file_after[FILE_CAP];
static uint64_t size_before;
static uint64_t steps_before;
static uint32_t seen_before;

static void open_with_one_ask(ctest_t *test) {
    kit_reset();
    config = kit_config(&pair_application);
    CHECK_EQ_I64(test, kit_open(&config, NULL), EVHOST_OK);
    CHECK_EQ_I64(test, kit_ask(1, ACT_REPLY), EVHOST_OK);
    CHECK(test, evinbox_sound(&kit_host.inboxes[FRONT]));
    CHECK(test, kit_read_file(file_before, sizeof file_before, &size_before));
    steps_before = simfs_steps(&kit_fs);
    seen_before = kit_outlet.count;
}

static void expect_stopped_untouched(ctest_t *test, evhost_rc result) {
    uint64_t size_after = 0;
    CHECK_EQ_I64(test, result, EVHOST_DAMAGED);
    CHECK(test, !evhost_is_open(&kit_host));
    CHECK(test, !kit_lock_held());
    CHECK_EQ_U64(test, simfs_steps(&kit_fs), steps_before);
    CHECK(test, kit_read_file(file_after, sizeof file_after, &size_after));
    CHECK_EQ_MEM(test, file_after, size_after, file_before, size_before);
    CHECK_EQ_U64(test, kit_outlet.count, seen_before);
    CHECK_EQ_U64(test, evinbox_count(&kit_host.inboxes[FRONT]), 0);
    CHECK_EQ_I64(test, kit_open(&config, &report), EVHOST_OK);
    CHECK_EQ_U64(test, report.torn_bytes, 0);
    CHECK_EQ_U64(test, kit_count_kind(kit_walk(), FRONT, DESK_ASK), 0);
    CHECK(test, kit_states_match());
    CHECK_EQ_I64(test, kit_drain(NULL), EVHOST_IDLE);
}

static void expect_both_stops(ctest_t *test, damage_fn damage) {
    open_with_one_ask(test);
    damage(&kit_host.inboxes[FRONT]);
    CHECK(test, !evinbox_sound(&kit_host.inboxes[FRONT]));
    expect_stopped_untouched(test, evhost_run(&kit_host, NULL));
    open_with_one_ask(test);
    damage(&kit_host.inboxes[FRONT]);
    expect_stopped_untouched(test, kit_ask(2, ACT_QUIET));
}

static void unaligned_first(evinbox *inbox) {
    inbox->first = 4;
}

static void first_past_cap(evinbox *inbox) {
    inbox->first = inbox->cap + 8u;
}

static void end_past_cap(evinbox *inbox) {
    inbox->end = inbox->cap + 8u;
}

static void unaligned_end(evinbox *inbox) {
    inbox->end -= 4u;
}

static void entries_above_max(evinbox *inbox) {
    inbox->entries = inbox->max_entries + 1u;
}

static void entries_zero_with_bytes_waiting(evinbox *inbox) {
    inbox->entries = 0;
}

static void stored_kind_zero(evinbox *inbox) {
    inbox->bytes[inbox->first] = 0;
    inbox->bytes[inbox->first + 1u] = 0;
}

static void stored_reserved_set(evinbox *inbox) {
    inbox->bytes[inbox->first + 2u] = 1;
}

static void stored_len_past_end(evinbox *inbox) {
    uint32_t length = WRONG_LENGTH;
    memcpy(inbox->bytes + inbox->first + 4u, &length, sizeof length);
}

static void t_inbox_damaged_first_stops_run_and_push_with_damaged(ctest_t *test) {
    expect_both_stops(test, unaligned_first);
    expect_both_stops(test, first_past_cap);
}

static void t_inbox_damaged_end_stops_run_and_push_with_damaged(ctest_t *test) {
    expect_both_stops(test, end_past_cap);
    expect_both_stops(test, unaligned_end);
}

static void t_inbox_entries_above_max_entries_stop_run_and_push_with_damaged(ctest_t *test) {
    expect_both_stops(test, entries_above_max);
}

static void t_inbox_entries_zero_with_bytes_waiting_stop_run_and_push(ctest_t *test) {
    expect_both_stops(test, entries_zero_with_bytes_waiting);
}

static void t_inbox_stored_kind_zero_stops_run_and_push_with_damaged(ctest_t *test) {
    expect_both_stops(test, stored_kind_zero);
}

static void t_inbox_stored_reserved_field_stops_run_and_push_with_damaged(ctest_t *test) {
    expect_both_stops(test, stored_reserved_set);
}

static void t_inbox_stored_len_past_end_stops_run_and_push_with_damaged(ctest_t *test) {
    expect_both_stops(test, stored_len_past_end);
}

static void t_inbox_damage_in_another_system_stops_the_run_uncommitted(ctest_t *test) {
    open_with_one_ask(test);
    kit_host.inboxes[BACK].entries = kit_host.inboxes[BACK].max_entries + 1u;
    expect_stopped_untouched(test, evhost_run(&kit_host, NULL));
}

static evhost_rc ask_with_tail(uint64_t value) {
    unsigned char tail[ASK_TAIL_MAX];
    memset(tail, 'q', sizeof tail);
    return kit_ask_tail(value, ACT_QUIET, tail, ASK_TAIL_MAX);
}

static void t_inbox_full_and_wrapped_inboxes_are_sound_and_run(ctest_t *test) {
    evinbox *inbox = &kit_host.inboxes[FRONT];
    kit_reset();
    CHECK_EQ_I64(test, kit_open_app(&pair_application), EVHOST_OK);
    for (uint64_t value = 1; value <= FRONT_INBOX_INPUTS; value++) CHECK_EQ_I64(test, kit_ask(value, ACT_QUIET), EVHOST_OK);
    CHECK_EQ_I64(test, kit_ask(99, ACT_QUIET), EVHOST_FULL);
    CHECK(test, evinbox_sound(inbox));
    for (uint32_t cycle = 0; cycle < 15; cycle++) {
        evinbox_take(inbox);
        CHECK_EQ_I64(test, ask_with_tail(cycle), EVHOST_OK);
    }
    CHECK(test, inbox->first > inbox->end);
    CHECK(test, evinbox_sound(inbox));
    CHECK_EQ_I64(test, kit_drain(NULL), EVHOST_IDLE);
    CHECK_EQ_U64(test, pair_front_state()->asks, FRONT_INBOX_INPUTS);
    CHECK(test, kit_states_match());
}

static void t_inbox_damage_seen_by_a_push_in_deliver_stops_the_next_run(ctest_t *test) {
    uint64_t size;
    open_with_one_ask(test);
    kit_outlet.damage_inbox = true;
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_OK);
    CHECK_EQ_I64(test, kit_outlet.pushed, EVHOST_DAMAGED);
    CHECK(test, evhost_is_open(&kit_host));
    size = kit_file_size();
    steps_before = simfs_steps(&kit_fs);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_DAMAGED);
    CHECK(test, !evhost_is_open(&kit_host));
    CHECK_EQ_U64(test, simfs_steps(&kit_fs), steps_before);
    CHECK_EQ_U64(test, kit_file_size(), size);
    CHECK_EQ_I64(test, kit_open(&config, &report), EVHOST_OK);
    CHECK_EQ_U64(test, kit_count_kind(kit_walk(), FRONT, DESK_ASK), 1);
    CHECK(test, kit_states_match());
}

CTEST_SUITE("evhost_inbox",
            {"inbox_damaged_first_stops_run_and_push_with_damaged", t_inbox_damaged_first_stops_run_and_push_with_damaged},
            {"inbox_damaged_end_stops_run_and_push_with_damaged", t_inbox_damaged_end_stops_run_and_push_with_damaged},
            {"inbox_entries_above_max_entries_stop_run_and_push_with_damaged",
             t_inbox_entries_above_max_entries_stop_run_and_push_with_damaged},
            {"inbox_entries_zero_with_bytes_waiting_stop_run_and_push",
             t_inbox_entries_zero_with_bytes_waiting_stop_run_and_push},
            {"inbox_stored_kind_zero_stops_run_and_push_with_damaged",
             t_inbox_stored_kind_zero_stops_run_and_push_with_damaged},
            {"inbox_stored_reserved_field_stops_run_and_push_with_damaged",
             t_inbox_stored_reserved_field_stops_run_and_push_with_damaged},
            {"inbox_stored_len_past_end_stops_run_and_push_with_damaged",
             t_inbox_stored_len_past_end_stops_run_and_push_with_damaged},
            {"inbox_damage_in_another_system_stops_the_run_uncommitted",
             t_inbox_damage_in_another_system_stops_the_run_uncommitted},
            {"inbox_full_and_wrapped_inboxes_are_sound_and_run", t_inbox_full_and_wrapped_inboxes_are_sound_and_run},
            {"inbox_damage_seen_by_a_push_in_deliver_stops_the_next_run",
             t_inbox_damage_seen_by_a_push_in_deliver_stops_the_next_run})
