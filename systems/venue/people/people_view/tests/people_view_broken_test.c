#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/people/people_view/tests/people_view_bench.h"

static view_bench_book book;

static const char *const unrecorded = "the change could not be recorded";
static const char *const unavailable = "the list of people is not available";

static bool broken_is(uint16_t tool, uint8_t outcome, const char *tail, const char *text) {
    people_answered answered = people_view_bench_answered(tool, outcome, 1);
    view_bench_reply reply = {.is_error = true, .text = text};
    answered.reason = 1;
    return view_bench_stored_reply_is(&answered, tail, &reply);
}

static void t_an_unknown_outcome_is_broken(ctest_t *test) {
    CHECK(test, view_bench_seed_pair());
    CHECK(test, broken_is(PEOPLE_TOOL_UPDATE, 0, "", unrecorded));
    CHECK(test, broken_is(PEOPLE_TOOL_LIST, 0, "", unavailable));
    for (uint32_t outcome = PEOPLE_OUTCOME_BAD_ARGUMENTS + 1u; outcome <= UINT8_MAX; outcome++) {
        CHECK(test, broken_is(PEOPLE_TOOL_REMOVE, (uint8_t)outcome, "", unrecorded));
    }
}

static void t_an_unknown_tool_is_broken(ctest_t *test) {
    CHECK(test, view_bench_seed_pair());
    CHECK(test, broken_is(PEOPLE_TOOL_COUNT, PEOPLE_OUTCOME_CHANGED, "", unrecorded));
    CHECK(test, broken_is(CALL_TOOL_MAX, PEOPLE_OUTCOME_READ, "", unrecorded));
    CHECK(test, broken_is(PEOPLE_TOOL_COUNT, PEOPLE_OUTCOME_BAD_ARGUMENTS, "person is required", unrecorded));
}

static void t_an_outcome_the_tool_cannot_give_is_broken(ctest_t *test) {
    CHECK(test, view_bench_seed_pair());
    CHECK(test, broken_is(PEOPLE_TOOL_LIST, PEOPLE_OUTCOME_CHANGED, "", unavailable));
    CHECK(test, broken_is(PEOPLE_TOOL_LIST, PEOPLE_OUTCOME_UNCHANGED, "", unavailable));
    CHECK(test, broken_is(PEOPLE_TOOL_LIST, PEOPLE_OUTCOME_REFUSED, "", unavailable));
    CHECK(test, broken_is(PEOPLE_TOOL_ADD, PEOPLE_OUTCOME_READ, "", unrecorded));
    CHECK(test, broken_is(PEOPLE_TOOL_UPDATE, PEOPLE_OUTCOME_READ, "", unrecorded));
    CHECK(test, broken_is(PEOPLE_TOOL_REMOVE, PEOPLE_OUTCOME_READ, "", unrecorded));
}

static void t_an_add_that_changed_nothing_is_not_recorded(ctest_t *test) {
    CHECK(test, view_bench_seed_pair());
    CHECK(test, broken_is(PEOPLE_TOOL_ADD, PEOPLE_OUTCOME_UNCHANGED, "", unrecorded));
}

static void t_an_add_without_a_person_is_not_recorded(ctest_t *test) {
    people_answered answered = people_view_bench_answered(PEOPLE_TOOL_ADD, PEOPLE_OUTCOME_CHANGED, 0);
    view_bench_reply reply = {.is_error = true, .text = unrecorded};
    CHECK(test, view_bench_seed_pair());
    CHECK(test, view_bench_stored_reply_is(&answered, "", &reply));
}

static void t_a_refusal_with_reason_zero_says_its_own_text(ctest_t *test) {
    people_answered answered = people_view_bench_answered(PEOPLE_TOOL_ADD, PEOPLE_OUTCOME_REFUSED, 0);
    view_bench_reply reply = {.is_error = true, .text = "the change could not be recorded here"};
    CHECK(test, view_bench_seed_pair());
    CHECK(test, view_bench_reply_is(&answered, "the change could not be recorded here", &reply));
}

static void t_a_refusal_with_reason_zero_and_no_text_is_broken(ctest_t *test) {
    people_answered answered = people_view_bench_answered(PEOPLE_TOOL_REMOVE, PEOPLE_OUTCOME_REFUSED, 1);
    view_bench_reply reply = {.is_error = true, .text = unrecorded};
    CHECK(test, view_bench_seed_pair());
    CHECK(test, view_bench_reply_is(&answered, "", &reply));
}

static bool direct_is_broken(uint8_t outcome, const char *tail, uint16_t text_bytes) {
    people_answered answered = people_view_bench_answered(PEOPLE_TOOL_UPDATE, outcome, 1);
    view_bench_reply reply = {.is_error = true, .text = unrecorded};
    answered.text_bytes = text_bytes;
    view_bench_direct(&answered, tail, (uint32_t)strlen(tail), &book);
    if (book.reserved_kind != PEOPLE_CALL_REPLY || book.commits != 1u) return false;
    return view_bench_payload_sized(book.bytes, book.reserved_bytes, &reply, core_str_from_cstr(unrecorded));
}

static void t_a_text_length_unlike_the_tail_is_broken_for_every_outcome(ctest_t *test) {
    CHECK(test, view_bench_seed_pair());
    CHECK(test, direct_is_broken(PEOPLE_OUTCOME_BAD_ARGUMENTS, "person is required", 17));
    CHECK(test, direct_is_broken(PEOPLE_OUTCOME_BAD_ARGUMENTS, "person is required", 19));
    CHECK(test, direct_is_broken(PEOPLE_OUTCOME_BAD_ARGUMENTS, "", 1));
    CHECK(test, direct_is_broken(PEOPLE_OUTCOME_CHANGED, "abc", 2));
    CHECK(test, direct_is_broken(PEOPLE_OUTCOME_UNCHANGED, "", 3));
    CHECK(test, direct_is_broken(PEOPLE_OUTCOME_REFUSED, "abc", 0));
}

static void t_a_stored_count_past_the_array_lists_only_the_array(ctest_t *test) {
    people_answered answered = people_view_bench_answered(PEOPLE_TOOL_LIST, PEOPLE_OUTCOME_READ, 0);
    core_str_t text;
    bool is_error = true;
    answered.include_removed = 1;
    CHECK(test, people_view_bench_open());
    view_bench_people(PEOPLE_CAP);
    view_bench_stored_count(UINT32_MAX);
    CHECK_EQ_I64(test, view_bench_publish(), EVTEST_OK);
    CHECK_EQ_I64(test, people_view_bench_deliver(&answered, "", false), EVTEST_OK);
    CHECK(test, view_bench_rendered(&text, &is_error));
    CHECK(test, strncmp(text.ptr, "People: 128 (128 active, 0 removed).\n", 37) == 0);
    CHECK(test, strstr(text.ptr, "person 129") == NULL);
}

static void t_a_stored_count_below_the_records_hides_the_rest(ctest_t *test) {
    people_answered answered = people_view_bench_answered(PEOPLE_TOOL_LIST, PEOPLE_OUTCOME_READ, 0);
    view_bench_reply reply = {.is_error = false, .text = "Active people: 1.\nperson 1: P1; no email; active\n"};
    CHECK(test, people_view_bench_open());
    view_bench_people(3);
    view_bench_stored_count(1);
    CHECK_EQ_I64(test, view_bench_publish(), EVTEST_OK);
    CHECK(test, view_bench_reply_is(&answered, "", &reply));
}

CTEST_SUITE("people_view_broken",
            {"an_unknown_outcome_is_broken", t_an_unknown_outcome_is_broken},
            {"an_unknown_tool_is_broken", t_an_unknown_tool_is_broken},
            {"an_outcome_the_tool_cannot_give_is_broken", t_an_outcome_the_tool_cannot_give_is_broken},
            {"an_add_that_changed_nothing_is_not_recorded", t_an_add_that_changed_nothing_is_not_recorded},
            {"an_add_without_a_person_is_not_recorded", t_an_add_without_a_person_is_not_recorded},
            {"a_refusal_with_reason_zero_says_its_own_text", t_a_refusal_with_reason_zero_says_its_own_text},
            {"a_refusal_with_reason_zero_and_no_text_is_broken", t_a_refusal_with_reason_zero_and_no_text_is_broken},
            {"a_text_length_unlike_the_tail_is_broken_for_every_outcome",
             t_a_text_length_unlike_the_tail_is_broken_for_every_outcome},
            {"a_stored_count_past_the_array_lists_only_the_array", t_a_stored_count_past_the_array_lists_only_the_array},
            {"a_stored_count_below_the_records_hides_the_rest", t_a_stored_count_below_the_records_hides_the_rest})
