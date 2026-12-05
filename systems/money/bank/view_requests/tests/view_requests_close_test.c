#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/view_requests/tests/view_requests_bench.h"

static const char ice_line[] =
    " | 40.00 EUR | Ice supplier (saved as Example Ice Ltd) | IBAN BG95EXMP12341012345678 | due 2026-12-03 | reason: "
    "Ice for Friday | by Ana Petrova 2026-11-30 14:30\n";

static char expected_text[1024];

static const char *expected(const char *first, const char *number, const char *state) {
    (void)snprintf(expected_text, sizeof expected_text, "%sRequest %s | %s%s", first, number, state, ice_line);
    return expected_text;
}

static void t_mark_paid_shows_the_marked_request(ctest_t *test) {
    bank_answered_requests marked = rqb_done(VIEW_REQUESTS_TOOL_MARK_PAID, 1);
    bank_answered_requests earlier = rqb_done(VIEW_REQUESTS_TOOL_MARK_PAID, 2);
    CHECK(test, rqb_story_two());
    CHECK(test, rqb_person(RQB_BORIS, "Boris Kolev") && rqb_mark(1, RQB_BORIS, "2026-11-30"));
    CHECK(test, rqb_says(&marked, "", expected("Marked request 1 paid on 2026-11-30.\n", "1",
                                              "paid 2026-11-30 (marked by Boris Kolev 2026-11-30 15:00)")));
    earlier.paid_day = rqb_day("2026-11-28");
    CHECK(test, rqb_mark(2, RQB_BORIS, "2026-11-28"));
    CHECK(test, rqb_says(&earlier, "", expected("Marked request 2 paid on 2026-11-28.\n", "2",
                                               "paid 2026-11-28 (marked by Boris Kolev 2026-11-30 15:00)")));
}

static void t_cancel_shows_the_cancelled_request(ctest_t *test) {
    bank_answered_requests cancelled = rqb_done(VIEW_REQUESTS_TOOL_CANCEL, 2);
    CHECK(test, rqb_story_two());
    CHECK(test, rqb_cancel(2, RQB_BORIS));
    CHECK(test, rqb_says(&cancelled, "", expected("Cancelled request 2.\n", "2", "cancelled (by Boris Kolev 2026-11-30 15:00)")));
}

static void t_one_request_shows_what_to_enter_while_open(ctest_t *test) {
    bank_answered_requests one = rqb_list("paid", 1, 0);
    CHECK(test, rqb_story_two());
    (void)snprintf(expected_text, sizeof expected_text,
                   "Request 1: open.\nRequest 1 | open%sPay it in the Viva app:\n"
                   "  Beneficiary: Ice supplier (saved as Example Ice Ltd), IBAN BG95EXMP12341012345678\n"
                   "  Amount: 40.00 EUR\n  Reason: Ice for Friday\n",
                   ice_line);
    CHECK(test, rqb_says(&one, "", expected_text));
}

static void t_a_cancelled_request_shows_no_pay_block(ctest_t *test) {
    bank_answered_requests one = rqb_list("open", 1, 0);
    CHECK(test, rqb_story_two());
    CHECK(test, rqb_cancel(1, RQB_BORIS));
    (void)snprintf(expected_text, sizeof expected_text,
                   "Request 1: cancelled (by Boris Kolev 2026-11-30 15:00).\nRequest 1 | cancelled (by Boris Kolev "
                   "2026-11-30 15:00)%s",
                   ice_line);
    CHECK(test, rqb_says(&one, "", expected_text));
}

static void t_an_open_request_turns_overdue_after_its_due_day(ctest_t *test) {
    bank_answered_requests open = rqb_list("open", 0, 0);
    bool is_error = false;
    CHECK(test, rqb_story_two());
    rqb_set_now(rqb_local("2026-12-03", 23, 59));
    CHECK(test, strstr(rqb_text(&open, "", &is_error), "Request 2 | open | ") != NULL);
    rqb_set_now(rqb_local("2026-12-04", 0, 1));
    CHECK(test, strstr(rqb_text(&open, "", &is_error), "Request 2 | open, OVERDUE | ") != NULL);
}

static const char *list_text(const char *status) {
    bank_answered_requests answered = rqb_list(status, 0, 0);
    bool is_error = false;
    return rqb_text(&answered, "", &is_error);
}

static void t_lists_filter_by_status_with_counted_headers(ctest_t *test) {
    CHECK(test, rqb_story_two());
    CHECK(test, rqb_mark(1, RQB_BORIS, "2026-11-30"));
    CHECK_EQ_STR(test, rqb_line(list_text("open"), 0), "1 open payment request.");
    CHECK_EQ_STR(test, rqb_line(list_text("paid"), 0), "1 paid payment request.");
    CHECK_EQ_STR(test, list_text("cancelled"), "No cancelled payment requests.\n");
    CHECK_EQ_STR(test, rqb_line(list_text("all"), 0), "2 payment requests.");
    CHECK_EQ_STR(test, rqb_line(list_text("all"), 1),
                 "Request 2 | open | 40.00 EUR | Ice supplier (saved as Example Ice Ltd) | IBAN "
                 "BG95EXMP12341012345678 | due 2026-12-03 | reason: Ice for Friday | by Ana Petrova 2026-11-30 14:30");
}

static void t_a_long_list_pages_by_fifty(ctest_t *test) {
    bank_answered_requests first = rqb_list("open", 0, 0);
    bank_answered_requests second = rqb_list("open", 0, 50);
    bool is_error = false;
    const char *text;
    CHECK(test, rqb_story_two());
    for (uint32_t number = 3; number <= 60; number++) CHECK(test, rqb_request(RQB_ANA, rqb_ice_iban, 4000, "2026-12-03"));
    text = rqb_text(&first, "", &is_error);
    CHECK_EQ_U64(test, rqb_lines(text), 52);
    CHECK_EQ_STR(test, rqb_line(text, 0), "60 open payment requests.");
    CHECK(test, strncmp(rqb_line(text, 1), "Request 60 | ", 13) == 0);
    CHECK_EQ_STR(test, rqb_line(text, 51), "10 more not shown; call again with offset 50.");
    text = rqb_text(&second, "", &is_error);
    CHECK_EQ_U64(test, rqb_lines(text), 11);
    CHECK(test, strncmp(rqb_line(text, 1), "Request 10 | ", 13) == 0);
    CHECK(test, strncmp(rqb_line(text, 10), "Request 1 | ", 12) == 0);
}

static void t_the_longest_page_fits_the_text_budget(ctest_t *test) {
    bank_answered_requests page = rqb_list("open", 0, 100);
    char reason[160];
    bool is_error = false;
    const char *text;
    rqb_new made = {.person = RQB_ANA, .iban = rqb_ice_iban, .due = "2026-12-05", .reason = reason, .cents = 100};
    memset(reason, 'w', 140);
    reason[140] = 0;
    CHECK(test, rqb_story_two());
    for (uint32_t number = 3; number <= 300; number++) CHECK(test, rqb_add(&made));
    text = rqb_text(&page, "", &is_error);
    CHECK(test, rqb_text_length() <= BANK_LINES_TEXT_BUDGET);
    CHECK_EQ_U64(test, rqb_lines(text), 52);
    CHECK_EQ_STR(test, rqb_line(text, 51), "150 more not shown; call again with offset 150.");
}

static void t_an_offset_past_the_end_lists_nothing_more(ctest_t *test) {
    bank_answered_requests page = rqb_list("open", 0, 2048);
    CHECK(test, rqb_story_two());
    CHECK(test, rqb_says(&page, "", "2 open payment requests.\n"));
}

CTEST_SUITE("view_requests_close",
            {"mark_paid_shows_the_marked_request", t_mark_paid_shows_the_marked_request},
            {"cancel_shows_the_cancelled_request", t_cancel_shows_the_cancelled_request},
            {"one_request_shows_what_to_enter_while_open", t_one_request_shows_what_to_enter_while_open},
            {"a_cancelled_request_shows_no_pay_block", t_a_cancelled_request_shows_no_pay_block},
            {"an_open_request_turns_overdue_after_its_due_day", t_an_open_request_turns_overdue_after_its_due_day},
            {"lists_filter_by_status_with_counted_headers", t_lists_filter_by_status_with_counted_headers},
            {"a_long_list_pages_by_fifty", t_a_long_list_pages_by_fifty},
            {"the_longest_page_fits_the_text_budget", t_the_longest_page_fits_the_text_budget},
            {"an_offset_past_the_end_lists_nothing_more", t_an_offset_past_the_end_lists_nothing_more})
