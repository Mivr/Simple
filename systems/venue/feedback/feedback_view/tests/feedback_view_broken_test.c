#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/feedback/feedback_view/tests/feedback_view_bench.h"

static const char not_stored[] = "the server could not store the change; nothing was changed\n";
static const char not_available[] = "the requests are not available\n";

static bool seeded(void) {
    return view_bench_standard_pair();
}

static bool direct(const feedback_answered *answered, const char *text) {
    return view_bench_direct_says(answered, text, true);
}

static void t_a_text_length_unlike_the_tail_is_broken_whatever_the_outcome(ctest_t *test) {
    static view_bench_direct_run run;
    feedback_answered answered = feedback_view_bench_answered(FEEDBACK_TOOL_EDIT_REQUEST, FEEDBACK_OUTCOME_BAD_ARGUMENTS, 1);
    view_bench_reply reply = {.is_error = true, .text = not_stored};
    CHECK(test, seeded());
    run.reads = 2;
    answered.text_bytes = 3;
    CHECK(test, view_bench_direct_is(&answered, "", 0, &run) && feedback_view_bench_direct_reply(&run, &reply));
    answered.call.ticket.tool = FEEDBACK_TOOL_GET_REQUEST;
    reply.text = not_available;
    CHECK(test, view_bench_direct_is(&answered, "ab", 2, &run) && feedback_view_bench_direct_reply(&run, &reply));
    answered.text_bytes = 2;
    CHECK(test, view_bench_direct_is(&answered, "abcd", 4, &run) && feedback_view_bench_direct_reply(&run, &reply));
    answered.text_bytes = 0;
    CHECK(test, view_bench_direct_is(&answered, "abcd", 4, &run) && feedback_view_bench_direct_reply(&run, &reply));
}

static void t_a_tool_above_the_last_is_broken(ctest_t *test) {
    feedback_answered answered = feedback_view_bench_answered(FEEDBACK_TOOL_COUNT, FEEDBACK_OUTCOME_CHANGED, 1);
    CHECK(test, seeded());
    CHECK(test, direct(&answered, not_stored));
    answered.call.ticket.tool = UINT16_MAX;
    CHECK(test, direct(&answered, not_stored));
}

static bool outcomes_broken(uint16_t tool) {
    bool reading = tool == FEEDBACK_TOOL_LIST_REQUESTS || tool == FEEDBACK_TOOL_GET_REQUEST;
    const char *text = reading ? not_available : not_stored;
    feedback_answered answered = feedback_view_bench_answered(tool, reading ? FEEDBACK_OUTCOME_CHANGED : FEEDBACK_OUTCOME_READ, 1);
    bool holds = direct(&answered, text);
    answered.outcome = 0;
    holds = holds && direct(&answered, text);
    answered.outcome = FEEDBACK_OUTCOME_BAD_ARGUMENTS + 1u;
    return holds && direct(&answered, text);
}

static void t_an_outcome_the_tool_cannot_give_is_broken(ctest_t *test) {
    CHECK(test, seeded());
    for (uint16_t tool = 0; tool < FEEDBACK_TOOL_COUNT; tool++) CHECK(test, outcomes_broken(tool));
}

static void t_a_refusal_with_no_reason_and_no_text_is_broken(ctest_t *test) {
    feedback_answered answered = feedback_view_bench_refused(FEEDBACK_TOOL_COMMENT_ON_REQUEST, 0, 1);
    CHECK(test, seeded());
    CHECK(test, direct(&answered, not_stored));
}

static void t_a_change_for_a_request_the_book_lacks_is_broken(ctest_t *test) {
    CHECK(test, seeded());
    for (uint16_t tool = 0; tool < FEEDBACK_TOOL_COUNT; tool++) {
        feedback_answered answered = feedback_view_bench_answered(tool, FEEDBACK_OUTCOME_CHANGED, 3);
        if (tool == FEEDBACK_TOOL_LIST_REQUESTS || tool == FEEDBACK_TOOL_GET_REQUEST) continue;
        CHECK(test, direct(&answered, not_stored));
        answered.request = 0;
        CHECK(test, direct(&answered, not_stored));
    }
}

static void t_an_edit_with_no_edit_in_the_history_is_broken(ctest_t *test) {
    feedback_answered answered = feedback_view_bench_answered(FEEDBACK_TOOL_EDIT_REQUEST, FEEDBACK_OUTCOME_CHANGED, 1);
    CHECK(test, seeded());
    CHECK(test, direct(&answered, not_stored));
}

static void t_a_get_of_a_request_the_book_lacks_is_broken(ctest_t *test) {
    feedback_answered answered = view_bench_get(3, 0);
    CHECK(test, seeded());
    CHECK(test, direct(&answered, not_available));
    answered.request = 0;
    CHECK(test, direct(&answered, not_available));
}

static void t_a_list_shape_no_tool_gives_is_broken(ctest_t *test) {
    feedback_answered answered = view_bench_list(FEEDBACK_WORD_WITHDRAWN + 1u, 0, 0);
    CHECK(test, seeded());
    CHECK(test, direct(&answered, not_available));
    answered = view_bench_list(FEEDBACK_WORD_ANY, FEEDBACK_KIND_BUG + 1u, 0);
    CHECK(test, direct(&answered, not_available));
    answered = view_bench_list(FEEDBACK_WORD_ANY, 0, 0);
    answered.mine = 2;
    CHECK(test, direct(&answered, not_available));
    answered.mine = 1;
    answered.call.ticket.person = 0;
    CHECK(test, direct(&answered, not_available));
}

static void t_a_missing_selector_is_broken(ctest_t *test) {
    static view_bench_direct_run run;
    feedback_answered answered = view_bench_get(1, 0);
    view_bench_reply reply = {.is_error = true, .text = not_available};
    CHECK(test, seeded());
    run.reads = 1;
    CHECK(test, view_bench_direct_is(&answered, "", 0, &run) && feedback_view_bench_direct_reply(&run, &reply));
    run.reads = 0;
    CHECK(test, view_bench_direct_is(&answered, "", 0, &run) && feedback_view_bench_direct_reply(&run, &reply));
}

static bool shows_clean(const feedback_answered *answered) {
    static view_bench_direct_run run;
    core_str_t text;
    bool is_error = true;
    run.reads = 2;
    return view_bench_direct_is(answered, "", 0, &run) && view_bench_direct_text(&run, &text, &is_error) && !is_error && text.len > 0;
}

static void t_stored_counts_past_the_arrays_change_nothing_shown(ctest_t *test) {
    feedback_answered list = view_bench_list(FEEDBACK_WORD_ANY, 0, 0);
    feedback_answered get = view_bench_get(2, 0);
    CHECK(test, seeded());
    view_bench_book_mut()->n_requests = UINT32_MAX;
    view_bench_book_mut()->n_comments = UINT32_MAX;
    view_bench_book_mut()->n_changes = UINT32_MAX;
    feedback_view_bench_stored_people_count(UINT32_MAX);
    CHECK(test, shows_clean(&list));
    CHECK(test, shows_clean(&get));
    get.request = FEEDBACK_CAP;
    CHECK(test, shows_clean(&get));
}

static void t_stored_extreme_times_and_ids_show_clean_dates(ctest_t *test) {
    feedback_answered get = view_bench_get(1, 0);
    feedback_answered list = view_bench_list(FEEDBACK_WORD_ANY, 0, 0);
    CHECK(test, seeded());
    view_bench_book_mut()->request[0].created_utc = INT64_MIN;
    view_bench_book_mut()->request[0].changed_utc = INT64_MAX;
    view_bench_book_mut()->request[0].edited_utc = INT64_MIN + 1;
    view_bench_book_mut()->request[0].commented_utc = INT64_MAX - 1;
    view_bench_book_mut()->request[0].author = UINT32_MAX;
    view_bench_book_mut()->request[0].changed_by = UINT32_MAX;
    view_bench_book_mut()->request[0].duplicate_of = UINT32_MAX;
    view_bench_book_mut()->request[0].status = FEEDBACK_STATUS_DUPLICATE;
    view_bench_book_mut()->request[0].n_comments = UINT16_MAX;
    CHECK(test, shows_clean(&get));
    CHECK(test, shows_clean(&list));
    view_bench_book_mut()->request[0].status = UINT8_MAX;
    view_bench_book_mut()->request[0].prev_status = UINT8_MAX;
    view_bench_book_mut()->request[0].kind = UINT8_MAX;
    CHECK(test, shows_clean(&get));
    CHECK(test, shows_clean(&list));
}

CTEST_SUITE("feedback_view_broken",
            {"a_text_length_unlike_the_tail_is_broken_whatever_the_outcome",
             t_a_text_length_unlike_the_tail_is_broken_whatever_the_outcome},
            {"a_tool_above_the_last_is_broken", t_a_tool_above_the_last_is_broken},
            {"an_outcome_the_tool_cannot_give_is_broken", t_an_outcome_the_tool_cannot_give_is_broken},
            {"a_refusal_with_no_reason_and_no_text_is_broken", t_a_refusal_with_no_reason_and_no_text_is_broken},
            {"a_change_for_a_request_the_book_lacks_is_broken", t_a_change_for_a_request_the_book_lacks_is_broken},
            {"an_edit_with_no_edit_in_the_history_is_broken", t_an_edit_with_no_edit_in_the_history_is_broken},
            {"a_get_of_a_request_the_book_lacks_is_broken", t_a_get_of_a_request_the_book_lacks_is_broken},
            {"a_list_shape_no_tool_gives_is_broken", t_a_list_shape_no_tool_gives_is_broken},
            {"a_missing_selector_is_broken", t_a_missing_selector_is_broken},
            {"stored_counts_past_the_arrays_change_nothing_shown", t_stored_counts_past_the_arrays_change_nothing_shown},
            {"stored_extreme_times_and_ids_show_clean_dates", t_stored_extreme_times_and_ids_show_clean_dates})
