#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/venue/feedback/feedback_view/tests/feedback_view_bench.h"

static const char guest_count_line[] =
    "R-1 feature idea since 2026-11-29 NEW: Show tonight's guest count | by Mira Dobreva on 2026-11-29 | no comments\n";

static void t_a_feature_is_added_and_answered_with_its_line(ctest_t *test) {
    feedback_answered answered = feedback_view_bench_answered(FEEDBACK_TOOL_REQUEST_FEATURE, FEEDBACK_OUTCOME_CHANGED, 1);
    CHECK(test, view_bench_standard());
    CHECK_EQ_U64(test, view_bench_feature(VB_MIRA, VB_NOW, "Show tonight's guest count"), 1);
    CHECK(test, view_bench_says(&answered, view_bench_join("Added R-1.\n", guest_count_line)));
}

static void t_a_bug_is_reported_in_the_words_of_a_bug(ctest_t *test) {
    feedback_answered answered = feedback_view_bench_answered(FEEDBACK_TOOL_REPORT_BUG, FEEDBACK_OUTCOME_CHANGED, 1);
    CHECK(test, view_bench_standard());
    CHECK_EQ_U64(test, view_bench_bug(VB_TEO, VB_NOW, "Calendar shows last week's party as upcoming"), 1);
    CHECK(test, view_bench_says(&answered,
                                "Added R-1.\nR-1 bug reported since 2026-11-29 NEW: Calendar shows last week's party as upcoming | "
                                "by Teo Lazarov on 2026-11-29 | no comments\n"));
}

static void t_a_caller_without_a_person_is_refused_and_nothing_is_submitted(ctest_t *test) {
    feedback_answered answered = feedback_view_bench_refused(FEEDBACK_TOOL_REQUEST_FEATURE, FEEDBACK_REJECT_NOBODY, 0);
    CHECK(test, view_bench_standard());
    CHECK(test, view_bench_fails(&answered, "Refused: you are not signed in as a person; nothing was changed.\n"));
    answered = feedback_view_bench_refused(FEEDBACK_TOOL_COMMENT_ON_REQUEST, FEEDBACK_REJECT_NOBODY, 0);
    CHECK(test, view_bench_fails(&answered, "Refused: you are not signed in as a person; nothing was changed.\n"));
}

static void t_a_failed_part_answers_not_fully_stored_with_an_incomplete_line(ctest_t *test) {
    feedback_answered answered = feedback_view_bench_answered(FEEDBACK_TOOL_REQUEST_FEATURE, FEEDBACK_OUTCOME_CHANGED, 1);
    view_bench_new request = {.author = VB_MIRA, .kind = FEEDBACK_KIND_FEATURE, .missing = FEEDBACK_MISSING_TITLE, .when = VB_NOW};
    CHECK(test, view_bench_standard());
    CHECK_EQ_U64(test, feedback_view_bench_request(&request), 1);
    answered.missing = FEEDBACK_MISSING_TITLE;
    CHECK(test, view_bench_fails(&answered,
                                 "Added R-1, but its text was not fully stored; call edit_request with id R-1 and the same title and "
                                 "body to send it again.\nR-1 feature idea since 2026-11-29 NEW INCOMPLETE: (title not fully "
                                 "received) | by Mira Dobreva on 2026-11-29 | no comments\n"));
}

static void t_a_failed_record_submit_changes_nothing(ctest_t *test) {
    feedback_answered answered = feedback_view_bench_refused(FEEDBACK_TOOL_REQUEST_FEATURE, 0, 0);
    CHECK(test, view_bench_standard());
    CHECK(test, view_bench_fails(&answered, "the server could not store the change; nothing was changed\n"));
}

static void t_a_full_list_refuses_a_new_request(ctest_t *test) {
    feedback_answered answered = feedback_view_bench_refused(FEEDBACK_TOOL_REQUEST_FEATURE, FEEDBACK_REJECT_FULL, 0);
    CHECK(test, view_bench_standard());
    CHECK(test, view_bench_fails(&answered,
                                 "Refused: the list of requests is full (1024 requests); nothing was added. Tell the operator.\n"));
}

static void t_an_added_request_not_in_the_book_is_not_recorded(ctest_t *test) {
    feedback_answered answered = feedback_view_bench_answered(FEEDBACK_TOOL_REQUEST_FEATURE, FEEDBACK_OUTCOME_CHANGED, 7);
    CHECK(test, view_bench_standard());
    CHECK(test, view_bench_fails(&answered, "the server could not store the change; nothing was changed\n"));
}

CTEST_SUITE("feedback_view_add",
            {"a_feature_is_added_and_answered_with_its_line", t_a_feature_is_added_and_answered_with_its_line},
            {"a_bug_is_reported_in_the_words_of_a_bug", t_a_bug_is_reported_in_the_words_of_a_bug},
            {"a_caller_without_a_person_is_refused_and_nothing_is_submitted",
             t_a_caller_without_a_person_is_refused_and_nothing_is_submitted},
            {"a_failed_part_answers_not_fully_stored_with_an_incomplete_line",
             t_a_failed_part_answers_not_fully_stored_with_an_incomplete_line},
            {"a_failed_record_submit_changes_nothing", t_a_failed_record_submit_changes_nothing},
            {"a_full_list_refuses_a_new_request", t_a_full_list_refuses_a_new_request},
            {"an_added_request_not_in_the_book_is_not_recorded", t_an_added_request_not_in_the_book_is_not_recorded})
