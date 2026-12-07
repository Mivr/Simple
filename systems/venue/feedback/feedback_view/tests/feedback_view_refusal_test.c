#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/feedback/feedback_view/tests/feedback_view_bench.h"

static const char line_one[] =
    "R-1 feature idea since 2026-11-27 NEW: Export sales by weekday | by Mira Dobreva on 2026-11-27 | no comments\n";

static const char *expected_head(uint8_t reason) {
    static char text[256];
    switch (reason) {
    case FEEDBACK_REJECT_FULL:
        return "Refused: the list of requests is full (1024 requests); nothing was added. Tell the operator.\n";
    case FEEDBACK_REJECT_COMMENTS_FULL:
        return "Refused: there is no room for more comments (4096 in all); the comment was not added. Tell the operator.\n";
    case FEEDBACK_REJECT_CHANGES_FULL:
        return "Refused: there is no room for more status changes and edits (4096 in all); nothing was changed. Tell the operator.\n";
    case FEEDBACK_REJECT_NOT_AUTHOR:
        return "Refused: only the author of R-1, Mira Dobreva, can edit or withdraw it; you can comment on it instead.\n";
    case FEEDBACK_REJECT_CLOSED:
        return "Refused: R-1 is idea; it can be edited or withdrawn only while it is open.\n";
    case FEEDBACK_REJECT_WITHDRAWN:
        return "Refused: R-1 was withdrawn by its author, Mira Dobreva; only the author can reopen it.\n";
    case FEEDBACK_REJECT_SAME_STATUS:
        return "Refused: R-1 is already idea.\n";
    case FEEDBACK_REJECT_BAD_DUPLICATE:
        return "Refused: R-0 is itself a duplicate of R-0; name R-0 as duplicate_of instead.\n";
    default:
        (void)snprintf(text, sizeof text,
                       "Refused: the server refused the command (reason %u); nothing was changed. This is a fault of the server: "
                       "report it with report_bug.\n",
                       (unsigned)reason);
        return text;
    }
}

static bool refusal_reads_as(uint16_t tool, uint8_t reason) {
    feedback_answered answered = feedback_view_bench_refused(tool, reason, 1);
    const char *expected = view_bench_join(expected_head(reason), line_one);
    if (reason > FEEDBACK_REJECT_BAD_DUPLICATE) return view_bench_direct_says(&answered, expected, true);
    return view_bench_fails(&answered, expected);
}

static void t_every_refusal_reason_has_its_text_and_the_line(ctest_t *test) {
    CHECK(test, view_bench_standard());
    CHECK_EQ_U64(test, view_bench_feature(VB_MIRA, VB_NOW - 2 * VB_DAY, "Export sales by weekday"), 1);
    for (uint32_t reason = 1; reason <= UINT8_MAX; reason++) {
        if (reason == FEEDBACK_REJECT_NOBODY) continue;
        CHECK(test, refusal_reads_as(FEEDBACK_TOOL_SET_REQUEST_STATUS, (uint8_t)reason));
    }
}

static void t_the_refusal_of_every_tool_reads_the_same(ctest_t *test) {
    CHECK(test, view_bench_standard());
    CHECK_EQ_U64(test, view_bench_feature(VB_MIRA, VB_NOW - 2 * VB_DAY, "Export sales by weekday"), 1);
    for (uint16_t tool = FEEDBACK_TOOL_REQUEST_FEATURE; tool < FEEDBACK_TOOL_COUNT; tool++) {
        if (tool == FEEDBACK_TOOL_LIST_REQUESTS || tool == FEEDBACK_TOOL_GET_REQUEST) continue;
        CHECK(test, refusal_reads_as(tool, FEEDBACK_REJECT_NOT_AUTHOR));
    }
}

static void t_a_refusal_for_a_request_the_book_lacks_is_a_fault_no_line(ctest_t *test) {
    static const uint8_t reasons[] = {FEEDBACK_REJECT_NOT_AUTHOR, FEEDBACK_REJECT_CLOSED, FEEDBACK_REJECT_WITHDRAWN,
                                      FEEDBACK_REJECT_SAME_STATUS};
    char expected[256];
    CHECK(test, view_bench_standard());
    for (size_t place = 0; place < sizeof reasons; place++) {
        feedback_answered answered = feedback_view_bench_refused(FEEDBACK_TOOL_EDIT_REQUEST, reasons[place], 9);
        (void)snprintf(expected, sizeof expected,
                       "Refused: the server refused the command (reason %u); nothing was changed. This is a fault of the server: "
                       "report it with report_bug.\n",
                       (unsigned)reasons[place]);
        CHECK(test, view_bench_fails(&answered, expected));
    }
}

static void t_a_full_list_names_no_request_line_for_request_zero(ctest_t *test) {
    feedback_answered answered = feedback_view_bench_refused(FEEDBACK_TOOL_REPORT_BUG, FEEDBACK_REJECT_FULL, 0);
    CHECK(test, view_bench_standard());
    CHECK(test, view_bench_fails(&answered, expected_head(FEEDBACK_REJECT_FULL)));
}

static void t_a_refusal_with_the_internal_failure_text_shows_it_as_given(ctest_t *test) {
    feedback_answered answered = feedback_view_bench_refused(FEEDBACK_TOOL_EDIT_REQUEST, 0, 1);
    view_bench_reply reply = {.is_error = true, .text = "the change could not be understood\n"};
    CHECK(test, view_bench_standard());
    CHECK(test, feedback_view_bench_reply_is(&answered, "the change could not be understood", &reply));
    CHECK(test, feedback_view_bench_reply_is(&answered, "the change could not be understood\n", &reply));
}

CTEST_SUITE("feedback_view_refusal",
            {"every_refusal_reason_has_its_text_and_the_line", t_every_refusal_reason_has_its_text_and_the_line},
            {"the_refusal_of_every_tool_reads_the_same", t_the_refusal_of_every_tool_reads_the_same},
            {"a_refusal_for_a_request_the_book_lacks_is_a_fault_no_line",
             t_a_refusal_for_a_request_the_book_lacks_is_a_fault_no_line},
            {"a_full_list_names_no_request_line_for_request_zero", t_a_full_list_names_no_request_line_for_request_zero},
            {"a_refusal_with_the_internal_failure_text_shows_it_as_given",
             t_a_refusal_with_the_internal_failure_text_shows_it_as_given})
