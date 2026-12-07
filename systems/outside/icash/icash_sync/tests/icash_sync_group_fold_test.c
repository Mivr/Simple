#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_sync/tests/icash_sync_bench.h"

static icash_sync_sync image;
static icash_sync_sync before;

static const icash_sync_sync *state(void) {
    return bench_sync();
}

static bool start(uint16_t operation, uint32_t offset) {
    icash_arg arg = bench_arg(BENCH_EVENING, offset);
    return bench_in_flight(operation, &arg);
}

static icash_done page(uint8_t flags, uint32_t rows, uint32_t total) {
    icash_done done = bench_done(ICASH_ANSWER_DATA, flags, rows);
    done.put = rows;
    done.total = total;
    done.last_id = 40 + rows;
    return done;
}

static bool finish_page(uint8_t flags, uint32_t rows, uint32_t total) {
    icash_done done = page(flags, rows, total);
    return bench_finish(&done, OUTCALL_OUTCOME_OK);
}

static bool list_ends(uint32_t offset, uint32_t rows, uint32_t total) {
    image = *state();
    image.operation = ICASH_SYNC_OPERATION_NONE;
    icash_sync_bench_at(BENCH_EVENING + 1);
    return bench_preset(&image) && start(ICASH_OP_GROUPS, offset) && finish_page(ICASH_DONE_END, rows, total);
}

static void t_a_first_group_page_starts_the_pull_in_the_group_phase(ctest_t *test) {
    CHECK(test, bench_reset());
    image = *state();
    image.pull_wanted = 1;
    image.pull_offset = 300;
    image.pull_phase = ICASH_SYNC_PHASE_ITEMS;
    image.skipped = 4;
    image.sort_off = 1;
    CHECK(test, bench_preset(&image) && start(ICASH_OP_GROUPS, 0));
    CHECK_EQ_U64(test, state()->pull_active, 1);
    CHECK_EQ_U64(test, state()->pull_phase, ICASH_SYNC_PHASE_GROUPS);
    CHECK_EQ_U64(test, state()->pull_wanted, 0);
    CHECK_EQ_U64(test, state()->left_s[ICASH_SYNC_COUNT_PULL], ICASH_SYNC_CATALOG_S);
    CHECK_EQ_U64(test, state()->pull_offset, 0);
    CHECK_EQ_U64(test, state()->pull_unsorted, 0);
    CHECK_EQ_U64(test, state()->skipped, 0);
}

static void t_a_complete_list_marks_the_groups_listed_and_turns_to_items(ctest_t *test) {
    CHECK(test, bench_reset());
    image = *state();
    image.sort_off = 1;
    image.groups_before_push = 1;
    CHECK(test, bench_preset(&image) && start(ICASH_OP_GROUPS, 0));
    icash_sync_bench_at(BENCH_EVENING + 1);
    CHECK(test, finish_page(ICASH_DONE_END, 20, 20));
    CHECK_EQ_U64(test, state()->groups_listed, 1);
    CHECK_EQ_U64(test, state()->groups_before_push, 0);
    CHECK_EQ_U64(test, state()->pull_active, 1);
    CHECK_EQ_U64(test, state()->pull_phase, ICASH_SYNC_PHASE_ITEMS);
    CHECK_EQ_U64(test, state()->pull_offset, 0);
    CHECK_EQ_U64(test, state()->pull_prev, 0);
    CHECK_EQ_U64(test, state()->pull_count, 0);
    CHECK_EQ_U64(test, state()->pull_unsorted, 1);
    CHECK_EQ_U64(test, state()->pulled, 0);
    CHECK_EQ_I64(test, state()->last_ok_utc, BENCH_EVENING + 1);
}

static void t_the_item_pages_keep_what_the_group_list_skipped(ctest_t *test) {
    icash_done done = page(ICASH_DONE_END, 20, 20);
    done.skipped = 2;
    CHECK(test, bench_reset() && start(ICASH_OP_GROUPS, 0) && bench_finish(&done, OUTCALL_OUTCOME_OK));
    CHECK(test, start(ICASH_OP_ITEMS, 0));
    CHECK_EQ_U64(test, state()->skipped, 2);
    CHECK_EQ_U64(test, state()->pull_phase, ICASH_SYNC_PHASE_ITEMS);
}

static void t_a_short_page_below_the_total_is_continued_at_its_end(ctest_t *test) {
    CHECK(test, bench_reset() && start(ICASH_OP_GROUPS, 0) && finish_page(ICASH_DONE_UNSORTED, 30, 50));
    CHECK_EQ_U64(test, state()->pull_phase, ICASH_SYNC_PHASE_GROUPS);
    CHECK_EQ_U64(test, state()->pull_offset, 30);
    CHECK_EQ_U64(test, state()->pull_prev, 70);
    CHECK_EQ_U64(test, state()->pull_count, 30);
    CHECK_EQ_U64(test, state()->pull_unsorted, 1);
    CHECK_EQ_U64(test, state()->groups_listed, 0);
    CHECK(test, list_ends(30, 20, 50));
    CHECK_EQ_U64(test, state()->groups_listed, 1);
    CHECK_EQ_U64(test, state()->pull_phase, ICASH_SYNC_PHASE_ITEMS);
}

static void t_a_list_without_a_valid_total_concludes_nothing(ctest_t *test) {
    CHECK(test, bench_reset());
    image = *state();
    image.groups_before_push = 1;
    CHECK(test, bench_preset(&image) && list_ends(0, 20, 0));
    CHECK_EQ_U64(test, state()->groups_listed, 0);
    CHECK_EQ_U64(test, state()->groups_before_push, 1);
    CHECK_EQ_U64(test, state()->pull_phase, ICASH_SYNC_PHASE_ITEMS);
    CHECK(test, list_ends(0, 20, 12));
    CHECK_EQ_U64(test, state()->groups_listed, 0);
}

static void t_an_empty_list_neither_lists_nor_clears_a_lost_add(ctest_t *test) {
    CHECK(test, bench_reset());
    image = *state();
    image.groups_before_push = 1;
    CHECK(test, bench_preset(&image) && list_ends(0, 0, 0));
    CHECK_EQ_U64(test, state()->groups_listed, 0);
    CHECK_EQ_U64(test, state()->groups_before_push, 1);
    CHECK_EQ_U64(test, state()->pull_phase, ICASH_SYNC_PHASE_ITEMS);
}

static void t_the_group_list_stops_after_two_hundred_rows(ctest_t *test) {
    CHECK(test, bench_reset() && start(ICASH_OP_GROUPS, 0) && finish_page(0, 100, 500));
    CHECK_EQ_U64(test, state()->pull_phase, ICASH_SYNC_PHASE_GROUPS);
    CHECK(test, start(ICASH_OP_GROUPS, 100) && finish_page(0, 100, 500));
    CHECK_EQ_U64(test, state()->pull_phase, ICASH_SYNC_PHASE_ITEMS);
    CHECK_EQ_U64(test, state()->pull_offset, 0);
    CHECK_EQ_U64(test, state()->groups_listed, 0);
    CHECK_EQ_U64(test, state()->pull_active, 1);
}

static bool fail_groups(uint8_t outcome, uint8_t answer) {
    icash_done done = bench_done(answer, 0, 0);
    if (!bench_reset() || !start(ICASH_OP_GROUPS, 0) || !finish_page(0, 100, 300)) return false;
    icash_sync_bench_at(BENCH_EVENING + 10);
    return start(ICASH_OP_GROUPS, 100) && bench_finish(&done, outcome);
}

static bool turned_to_the_items(uint8_t outcome) {
    bool turned;
    if (!fail_groups(outcome, ICASH_ANSWER_MALFORMED)) return false;
    turned = state()->pull_phase == ICASH_SYNC_PHASE_ITEMS && state()->pull_offset == 0;
    turned = turned && state()->pull_active == 1 && state()->pull_wanted == 0 && state()->groups_listed == 0;
    turned = turned && state()->left_s[ICASH_SYNC_COUNT_RETRY] == ICASH_SYNC_RETRY_BASE_S;
    return turned && state()->last_outcome == outcome && state()->last_failure_utc == BENCH_EVENING + 10;
}

static void t_an_unusable_group_list_backs_off_and_turns_to_the_items(ctest_t *test) {
    const uint8_t unusable[] = {OUTCALL_OUTCOME_REFUSED, OUTCALL_OUTCOME_BAD_ANSWER, OUTCALL_OUTCOME_TOO_LARGE};
    bool all = true;
    for (uint32_t index = 0; index < sizeof unusable; index++) all = turned_to_the_items(unusable[index]) && all;
    CHECK(test, all);
}

static void t_other_group_list_failures_ask_the_same_page_again(ctest_t *test) {
    const uint8_t again[] = {OUTCALL_OUTCOME_TIMEOUT, OUTCALL_OUTCOME_UNREACHABLE, OUTCALL_OUTCOME_UNAUTHORIZED,
                             OUTCALL_OUTCOME_LIMITED, OUTCALL_OUTCOME_UNKNOWN, OUTCALL_OUTCOME_LOST};
    bool all = true;
    for (uint32_t index = 0; index < sizeof again; index++) {
        all = fail_groups(again[index], ICASH_ANSWER_NONE) && all;
        all = all && state()->pull_phase == ICASH_SYNC_PHASE_GROUPS && state()->pull_offset == 100;
        all = all && state()->left_s[ICASH_SYNC_COUNT_RETRY] > 0;
    }
    CHECK(test, all);
    CHECK(test, fail_groups(OUTCALL_OUTCOME_REFUSED, ICASH_ANSWER_SESSION_LOST));
    CHECK_EQ_U64(test, state()->pull_phase, ICASH_SYNC_PHASE_GROUPS);
    CHECK_EQ_U64(test, state()->pull_offset, 100);
}

static void t_a_category_write_that_succeeds_wants_a_pull(ctest_t *test) {
    icash_done done = bench_done(ICASH_ANSWER_CHANGE_DONE, 0, 0);
    icash_done refused = bench_done(ICASH_ANSWER_CHANGE_REFUSED, 0, 0);
    CHECK(test, bench_reset() && start(ICASH_OP_GROUP_ADD, 0) && bench_finish(&done, OUTCALL_OUTCOME_OK));
    CHECK_EQ_U64(test, state()->pull_wanted, 1);
    CHECK_EQ_I64(test, state()->last_ok_utc, BENCH_EVENING);
    image = *state();
    image.pull_wanted = 0;
    icash_sync_bench_at(BENCH_EVENING + 1);
    CHECK(test, bench_preset(&image) && start(ICASH_OP_GROUP_UPDATE, 0));
    CHECK(test, bench_finish(&refused, OUTCALL_OUTCOME_REFUSED));
    CHECK_EQ_U64(test, state()->pull_wanted, 1);
    CHECK_EQ_U64(test, state()->last_outcome, OUTCALL_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, state()->left_s[ICASH_SYNC_COUNT_RETRY], 0);
}

static bool end_category_write(uint16_t operation, uint8_t note, uint8_t outcome) {
    icash_ended ended;
    if (!bench_reset()) return false;
    image = *state();
    image.groups_listed = 1;
    if (!bench_preset(&image) || !start(operation, 0)) return false;
    ended = icash_sync_bench_ending(note, outcome, NULL);
    icash_sync_bench_at(BENCH_EVENING + 5);
    return icash_sync_bench_ended(&ended);
}

static bool waits_for_a_list(uint8_t outcome) {
    bool waits;
    if (!end_category_write(ICASH_OP_GROUP_ADD, ICASH_NOTE_NONE, outcome)) return false;
    waits = state()->groups_before_push == 1 && state()->pull_wanted == 1 && state()->pull_before_push == 0;
    return waits && state()->left_s[ICASH_SYNC_COUNT_RETRY] == ICASH_SYNC_RETRY_BASE_S;
}

static void t_a_category_add_of_unknown_outcome_waits_for_a_list(ctest_t *test) {
    const uint8_t unknown[] = {OUTCALL_OUTCOME_TIMEOUT, OUTCALL_OUTCOME_UNREACHABLE, OUTCALL_OUTCOME_BAD_ANSWER,
                               OUTCALL_OUTCOME_TOO_LARGE, OUTCALL_OUTCOME_UNKNOWN, OUTCALL_OUTCOME_LOST};
    bool all = true;
    for (uint32_t index = 0; index < sizeof unknown; index++) all = waits_for_a_list(unknown[index]) && all;
    CHECK(test, all);
    CHECK(test, end_category_write(ICASH_OP_GROUP_ADD, ICASH_NOTE_GIVEN_UP, OUTCALL_OUTCOME_TIMEOUT));
    CHECK_EQ_U64(test, state()->groups_before_push, 1);
    CHECK(test, end_category_write(ICASH_OP_GROUP_ADD, ICASH_NOTE_NONE, OUTCALL_OUTCOME_UNAUTHORIZED));
    CHECK_EQ_U64(test, state()->groups_before_push, 0);
    CHECK(test, end_category_write(ICASH_OP_GROUP_UPDATE, ICASH_NOTE_NONE, OUTCALL_OUTCOME_TIMEOUT));
    CHECK_EQ_U64(test, state()->groups_before_push, 0);
    CHECK_EQ_U64(test, state()->pull_wanted, 0);
}

static void t_a_stale_category_write_waits_for_a_fresh_list(ctest_t *test) {
    CHECK(test, end_category_write(ICASH_OP_GROUP_UPDATE, ICASH_NOTE_STALE, OUTCALL_OUTCOME_REFUSED));
    CHECK_EQ_U64(test, state()->operation, 0);
    CHECK_EQ_U64(test, state()->groups_before_push, 1);
    CHECK_EQ_U64(test, state()->pull_wanted, 1);
    CHECK_EQ_U64(test, state()->left_s[ICASH_SYNC_COUNT_RETRY], 0);
    CHECK_EQ_I64(test, state()->last_failure_utc, 0);
    CHECK(test, end_category_write(ICASH_OP_UPDATE, ICASH_NOTE_STALE, OUTCALL_OUTCOME_REFUSED));
    CHECK_EQ_U64(test, state()->groups_before_push, 0);
    CHECK_EQ_U64(test, state()->pull_wanted, 0);
}

static bool twice_is_once(uint16_t kind, const void *bytes, uint32_t length) {
    if (bench_fold(kind, bytes, length, false) != EVTEST_OK) return false;
    before = *state();
    if (bench_fold(kind, bytes, length, false) != EVTEST_OK) return false;
    return memcmp(&before, state(), sizeof before) == 0;
}

static void t_every_new_row_applied_twice_is_once(ctest_t *test) {
    icash_arg arg = bench_arg(BENCH_EVENING, 0);
    icash_done done = page(ICASH_DONE_END, 20, 20);
    icash_started started = {.call = 1, .operation = ICASH_OP_GROUPS};
    icash_ended ended;
    memcpy(started.arg, &arg, sizeof started.arg);
    CHECK(test, bench_reset() && twice_is_once(ICASH_STARTED, &started, sizeof started));
    ended = icash_sync_bench_ending(ICASH_NOTE_NONE, OUTCALL_OUTCOME_OK, &done);
    CHECK(test, twice_is_once(ICASH_ENDED, &ended, sizeof ended));
    started.call = 2;
    started.operation = ICASH_OP_GROUP_ADD;
    CHECK(test, twice_is_once(ICASH_STARTED, &started, sizeof started));
    ended = icash_sync_bench_ending(ICASH_NOTE_NONE, OUTCALL_OUTCOME_TIMEOUT, NULL);
    CHECK(test, twice_is_once(ICASH_ENDED, &ended, sizeof ended));
}

CTEST_SUITE("icash_sync_group_fold",
            {"a_first_group_page_starts_the_pull_in_the_group_phase",
             t_a_first_group_page_starts_the_pull_in_the_group_phase},
            {"a_complete_list_marks_the_groups_listed_and_turns_to_items",
             t_a_complete_list_marks_the_groups_listed_and_turns_to_items},
            {"the_item_pages_keep_what_the_group_list_skipped", t_the_item_pages_keep_what_the_group_list_skipped},
            {"a_short_page_below_the_total_is_continued_at_its_end",
             t_a_short_page_below_the_total_is_continued_at_its_end},
            {"a_list_without_a_valid_total_concludes_nothing", t_a_list_without_a_valid_total_concludes_nothing},
            {"an_empty_list_neither_lists_nor_clears_a_lost_add", t_an_empty_list_neither_lists_nor_clears_a_lost_add},
            {"the_group_list_stops_after_two_hundred_rows", t_the_group_list_stops_after_two_hundred_rows},
            {"an_unusable_group_list_backs_off_and_turns_to_the_items",
             t_an_unusable_group_list_backs_off_and_turns_to_the_items},
            {"other_group_list_failures_ask_the_same_page_again", t_other_group_list_failures_ask_the_same_page_again},
            {"a_category_write_that_succeeds_wants_a_pull", t_a_category_write_that_succeeds_wants_a_pull},
            {"a_category_add_of_unknown_outcome_waits_for_a_list", t_a_category_add_of_unknown_outcome_waits_for_a_list},
            {"a_stale_category_write_waits_for_a_fresh_list", t_a_stale_category_write_waits_for_a_fresh_list},
            {"every_new_row_applied_twice_is_once", t_every_new_row_applied_twice_is_once})
