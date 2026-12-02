#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/demo_kiosk/desk/desk/src/desk_glue.h"
#include "systems/demo_kiosk/desk/desk/tests/desk_bench.h"

static bool fold_every_request(bool answer) {
    for (uint32_t request = 0; request <= DESK_REQUEST_MAX; request++) {
        evtest_rc result = answer ? desk_bench_fold_answer(request, DESK_OUTCOME_REJECTED, false)
                                  : desk_bench_fold_ask(request, false);
        if (result != EVTEST_OK) return false;
    }
    return true;
}

static bool only_bits(const uint64_t *bitmap, const uint32_t *requests, uint32_t count) {
    for (uint32_t request = 0; request <= DESK_REQUEST_MAX; request++) {
        bool expected = false;
        for (uint32_t index = 0; index < count; index++) expected = expected || requests[index] == request;
        if (desk_bench_bit(bitmap, request) != expected) return false;
    }
    return true;
}

static void t_a_fresh_state_is_empty(ctest_t *test) {
    const desk_book *book;
    const desk_roster *roster;
    CHECK(test, desk_bench_open());
    book = desk_bench_book();
    roster = desk_bench_roster();
    CHECK(test, book != NULL && roster != NULL);
    if (book == NULL || roster == NULL) return;
    CHECK(test, only_bits(book->seen, NULL, 0));
    CHECK(test, only_bits(book->answered, NULL, 0));
    CHECK_EQ_U64(test, book->waiting, 0);
    for (uint32_t index = 0; index < DESK_ROSTER_SYSTEMS; index++) CHECK_EQ_U64(test, roster->presents[index], 0);
}

static void t_ask_fold_marks_the_request_seen_and_nothing_else(ctest_t *test) {
    static const uint32_t marked[] = {0, 63, 64, 255};
    const desk_book *book;
    CHECK(test, desk_bench_open());
    for (uint32_t index = 0; index < 4; index++) CHECK_EQ_I64(test, desk_bench_fold_ask(marked[index], false), EVTEST_OK);
    book = desk_bench_book();
    CHECK(test, book != NULL);
    if (book == NULL) return;
    CHECK(test, only_bits(book->seen, marked, 4));
    CHECK(test, only_bits(book->answered, NULL, 0));
    CHECK_EQ_U64(test, book->waiting, 0);
}

static void t_ask_fold_from_a_full_state_changes_nothing(ctest_t *test) {
    desk_book before;
    CHECK(test, desk_bench_open());
    CHECK(test, fold_every_request(false));
    before = *desk_bench_book();
    CHECK_EQ_I64(test, desk_bench_fold_ask(128, false), EVTEST_OK);
    CHECK_EQ_MEM(test, desk_bench_book(), sizeof before, &before, sizeof before);
    for (uint32_t word = 0; word < DESK_BITMAP_WORDS; word++) CHECK_EQ_U64(test, before.seen[word], UINT64_MAX);
}

static void t_waiting_fold_counts_up(ctest_t *test) {
    CHECK(test, desk_bench_open());
    CHECK_EQ_I64(test, desk_bench_fold_waiting(1, false), EVTEST_OK);
    CHECK_EQ_I64(test, desk_bench_fold_waiting(1, false), EVTEST_OK);
    CHECK_EQ_I64(test, desk_bench_fold_waiting(255, false), EVTEST_OK);
    CHECK_EQ_U64(test, desk_bench_book()->waiting, 3);
    CHECK(test, only_bits(desk_bench_book()->seen, NULL, 0));
    CHECK(test, only_bits(desk_bench_book()->answered, NULL, 0));
}

static void t_answer_fold_marks_answered_and_counts_down_for_outcomes_1_to_3(ctest_t *test) {
    static const uint32_t marked[] = {3, 4, 5};
    CHECK(test, desk_bench_open());
    for (uint32_t index = 0; index < 5; index++) CHECK_EQ_I64(test, desk_bench_fold_waiting(index, false), EVTEST_OK);
    for (uint32_t index = 0; index < 3; index++)
        CHECK_EQ_I64(test, desk_bench_fold_answer(marked[index], (uint16_t)(index + 1), false), EVTEST_OK);
    CHECK_EQ_U64(test, desk_bench_book()->waiting, 2);
    CHECK(test, only_bits(desk_bench_book()->answered, marked, 3));
    CHECK(test, only_bits(desk_bench_book()->seen, NULL, 0));
}

static void t_answer_fold_for_outcomes_four_and_five_keeps_waiting(ctest_t *test) {
    static const uint32_t marked[] = {6};
    CHECK(test, desk_bench_open());
    CHECK_EQ_I64(test, desk_bench_fold_waiting(1, false), EVTEST_OK);
    CHECK_EQ_I64(test, desk_bench_fold_answer(6, DESK_OUTCOME_REJECTED, false), EVTEST_OK);
    CHECK_EQ_I64(test, desk_bench_fold_answer(7, DESK_OUTCOME_DUPLICATE, false), EVTEST_OK);
    CHECK_EQ_U64(test, desk_bench_book()->waiting, 1);
    CHECK(test, only_bits(desk_bench_book()->answered, marked, 1));
}

static void t_answer_fold_from_a_full_state_changes_nothing(ctest_t *test) {
    desk_book before;
    CHECK(test, desk_bench_open());
    CHECK(test, fold_every_request(true));
    before = *desk_bench_book();
    CHECK_EQ_I64(test, desk_bench_fold_answer(200, DESK_OUTCOME_DUPLICATE, false), EVTEST_OK);
    CHECK_EQ_MEM(test, desk_bench_book(), sizeof before, &before, sizeof before);
    for (uint32_t word = 0; word < DESK_BITMAP_WORDS; word++) CHECK_EQ_U64(test, before.answered[word], UINT64_MAX);
}

static void t_a_request_can_be_seen_waiting_and_answered(ctest_t *test) {
    static const uint32_t request[] = {77};
    CHECK(test, desk_bench_open());
    CHECK_EQ_I64(test, desk_bench_fold_ask(77, false), EVTEST_OK);
    CHECK_EQ_I64(test, desk_bench_fold_waiting(77, false), EVTEST_OK);
    CHECK_EQ_I64(test, desk_bench_fold_answer(77, DESK_OUTCOME_ADDED, false), EVTEST_OK);
    CHECK(test, only_bits(desk_bench_book()->seen, request, 1));
    CHECK(test, only_bits(desk_bench_book()->answered, request, 1));
    CHECK_EQ_U64(test, desk_bench_book()->waiting, 0);
}

static void t_roster_counts_the_announcements_of_both_kinds(ctest_t *test) {
    const desk_roster *roster;
    CHECK(test, desk_bench_open());
    CHECK_EQ_I64(test, desk_bench_fold_present(1, false), EVTEST_OK);
    CHECK_EQ_I64(test, desk_bench_fold_present(2, false), EVTEST_OK);
    CHECK_EQ_I64(test, desk_bench_fold_present(2, false), EVTEST_OK);
    roster = desk_bench_roster();
    CHECK(test, roster != NULL);
    if (roster == NULL) return;
    CHECK_EQ_U64(test, roster->presents[0], 1);
    CHECK_EQ_U64(test, roster->presents[1], 2);
    CHECK_EQ_U64(test, roster->presents[2], 0);
}

static void t_roster_edges_are_system_one_and_sixteen(ctest_t *test) {
    const desk_roster *roster;
    CHECK(test, desk_bench_open());
    CHECK_EQ_I64(test, desk_bench_fold_present(1, false), EVTEST_OK);
    CHECK_EQ_I64(test, desk_bench_fold_present(16, false), EVTEST_OK);
    CHECK_EQ_I64(test, desk_bench_fold_present(0, false), EVTEST_INVALID);
    CHECK_EQ_I64(test, desk_bench_fold_present(17, false), EVTEST_INVALID);
    roster = desk_bench_roster();
    CHECK(test, roster != NULL);
    if (roster == NULL) return;
    CHECK_EQ_U64(test, roster->presents[0], 1);
    CHECK_EQ_U64(test, roster->presents[15], 1);
}

static void t_roster_from_a_full_state_counts_every_system(ctest_t *test) {
    const desk_roster *roster;
    CHECK(test, desk_bench_open());
    for (uint16_t system = 1; system <= DESK_ROSTER_SYSTEMS; system++)
        for (uint16_t times = 0; times < system; times++) CHECK_EQ_I64(test, desk_bench_fold_present(system, false), EVTEST_OK);
    roster = desk_bench_roster();
    CHECK(test, roster != NULL);
    if (roster == NULL) return;
    for (uint32_t index = 0; index < DESK_ROSTER_SYSTEMS; index++) CHECK_EQ_U64(test, roster->presents[index], index + 1);
    CHECK_EQ_U64(test, desk_bench_book()->waiting, 0);
}

static void t_selector_sizes_are_seventy_two_and_one_hundred_twenty_eight(ctest_t *test) {
    uint32_t bytes = 0;
    CHECK(test, desk_bench_open());
    CHECK(test, evtest_state(desk_bench_get(), "desk.book", &bytes) != NULL);
    CHECK_EQ_U64(test, bytes, 72);
    CHECK(test, evtest_state(desk_bench_get(), "desk.roster", &bytes) != NULL);
    CHECK_EQ_U64(test, bytes, 128);
}

static void t_answer_fold_for_outcome_six_lowers_waiting(ctest_t *test) {
    static const uint32_t marked[] = {8};
    CHECK(test, desk_bench_open());
    CHECK_EQ_I64(test, desk_bench_fold_waiting(8, false), EVTEST_OK);
    CHECK_EQ_I64(test, desk_bench_fold_waiting(9, false), EVTEST_OK);
    CHECK_EQ_I64(test, desk_bench_fold_answer(8, DESK_OUTCOME_OTHER, false), EVTEST_OK);
    CHECK_EQ_U64(test, desk_bench_book()->waiting, 1);
    CHECK(test, only_bits(desk_bench_book()->answered, marked, 1));
}

static void t_answer_fold_with_nothing_waiting_leaves_waiting_zero(ctest_t *test) {
    CHECK(test, desk_bench_open());
    for (uint16_t outcome = DESK_OUTCOME_ADDED; outcome <= DESK_OUTCOME_OTHER; outcome++)
        CHECK_EQ_I64(test, desk_bench_fold_answer(1, outcome, false), EVTEST_OK);
    CHECK_EQ_U64(test, desk_bench_book()->waiting, 0);
}

static void t_waiting_fold_saturates_at_the_top_of_its_type(ctest_t *test) {
    desk_book book = {.waiting = UINT32_MAX - 1u};
    desk_waiting event = {.request = 1};
    ev_head head = {0};
    desk_book_on_waiting(&book, &head, &event);
    CHECK_EQ_U64(test, book.waiting, UINT32_MAX);
    desk_book_on_waiting(&book, &head, &event);
    CHECK_EQ_U64(test, book.waiting, UINT32_MAX);
}

static void t_answer_fold_lowers_a_waiting_count_at_the_top_of_its_type(ctest_t *test) {
    desk_book book = {.waiting = UINT32_MAX};
    desk_answer event = {.request = 1, .outcome = DESK_OUTCOME_ADDED};
    ev_head head = {0};
    desk_book_on_answer(&book, &head, &event);
    CHECK_EQ_U64(test, book.waiting, UINT32_MAX - 1u);
}

static void t_a_duplicate_answer_leaves_the_request_open(ctest_t *test) {
    static const uint32_t seen_only[] = {9};
    desk_book before;
    CHECK(test, desk_bench_open());
    CHECK_EQ_I64(test, desk_bench_fold_ask(9, false), EVTEST_OK);
    CHECK_EQ_I64(test, desk_bench_fold_waiting(9, false), EVTEST_OK);
    before = *desk_bench_book();
    CHECK_EQ_I64(test, desk_bench_fold_answer(9, DESK_OUTCOME_DUPLICATE, false), EVTEST_OK);
    CHECK_EQ_MEM(test, desk_bench_book(), sizeof before, &before, sizeof before);
    CHECK(test, only_bits(desk_bench_book()->seen, seen_only, 1));
    CHECK(test, only_bits(desk_bench_book()->answered, NULL, 0));
    CHECK_EQ_U64(test, desk_bench_book()->waiting, 1);
}

CTEST_SUITE("desk_fold",
            {"a_fresh_state_is_empty", t_a_fresh_state_is_empty},
            {"ask_fold_marks_the_request_seen_and_nothing_else", t_ask_fold_marks_the_request_seen_and_nothing_else},
            {"ask_fold_from_a_full_state_changes_nothing", t_ask_fold_from_a_full_state_changes_nothing},
            {"waiting_fold_counts_up", t_waiting_fold_counts_up},
            {"answer_fold_marks_answered_and_counts_down_for_outcomes_1_to_3",
             t_answer_fold_marks_answered_and_counts_down_for_outcomes_1_to_3},
            {"answer_fold_for_outcomes_four_and_five_keeps_waiting",
             t_answer_fold_for_outcomes_four_and_five_keeps_waiting},
            {"answer_fold_from_a_full_state_changes_nothing",
             t_answer_fold_from_a_full_state_changes_nothing},
            {"a_request_can_be_seen_waiting_and_answered", t_a_request_can_be_seen_waiting_and_answered},
            {"roster_counts_the_announcements_of_both_kinds", t_roster_counts_the_announcements_of_both_kinds},
            {"roster_edges_are_system_one_and_sixteen", t_roster_edges_are_system_one_and_sixteen},
            {"roster_from_a_full_state_counts_every_system", t_roster_from_a_full_state_counts_every_system},
            {"selector_sizes_are_seventy_two_and_one_hundred_twenty_eight",
             t_selector_sizes_are_seventy_two_and_one_hundred_twenty_eight},
            {"answer_fold_for_outcome_six_lowers_waiting", t_answer_fold_for_outcome_six_lowers_waiting},
            {"answer_fold_with_nothing_waiting_leaves_waiting_zero",
             t_answer_fold_with_nothing_waiting_leaves_waiting_zero},
            {"waiting_fold_saturates_at_the_top_of_its_type", t_waiting_fold_saturates_at_the_top_of_its_type},
            {"answer_fold_lowers_a_waiting_count_at_the_top_of_its_type",
             t_answer_fold_lowers_a_waiting_count_at_the_top_of_its_type},
            {"a_duplicate_answer_leaves_the_request_open", t_a_duplicate_answer_leaves_the_request_open})
