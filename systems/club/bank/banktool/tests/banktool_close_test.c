#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/bank/banktool/tests/bkfx.h"

static const char ice_line[] =
    " | 40.00 EUR | Ice supplier (saved as Example Ice Ltd) | IBAN BG95EXMP12341012345678 | due 2026-12-03 | reason: "
    "Ice for Friday | by Ana Petrova 2026-11-30 14:30\n";

static char g_args[256];
static char g_expected[1024];

static bool request(const char *iban, const char *amount, const char *due) {
    bool is_error = true;
    snprintf(g_args, sizeof g_args, "{\"iban\":\"%s\",\"amount\":%s,\"reason\":\"Ice for Friday\",\"due_date\":\"%s\"}",
             iban, amount, due);
    (void)bkfx_call("request_payment", g_args, &is_error);
    return !is_error;
}

static bool story(void) {
    if (!bkfx_open(bkfx_local("2026-11-30", 14, 30))) return false;
    if (!bkfx_payee(bkfx_ice_id, bkfx_ice_iban, "Ice supplier", "Example Ice Ltd", false)) return false;
    if (!request(bkfx_ice_iban, "40", "2026-12-03") || !request(bkfx_ice_iban, "40", "2026-12-03")) return false;
    bkfx_set_now(bkfx_local("2026-11-30", 15, 0));
    bkfx_set_caller(BKFX_BORIS);
    return true;
}

static const char *expected(const char *first, const char *number, const char *state) {
    snprintf(g_expected, sizeof g_expected, "%sRequest %s | %s%s", first, number, state, ice_line);
    return g_expected;
}

static void t_mark_paid_defaults_to_today_and_shows_the_request(ctest_t *t) {
    uint32_t before;
    CHECK(t, story());
    before = bkfx_submits();
    CHECK_EQ_STR(t, bkfx_ok("mark_payment_paid", "{\"request_id\":1}"),
                 expected("Marked request 1 paid on 2026-11-30.\n", "1",
                          "paid 2026-11-30 (marked by Boris Kolev 2026-11-30 15:00)"));
    CHECK_EQ_U64(t, bkfx_submits() - before, 1);
    CHECK_EQ_U64(t, bkfx_submitted(before), PAYREQ_MARK_PAID);
    CHECK_EQ_STR(t, bkfx_ok("mark_payment_paid", "{\"request_id\":2,\"paid_date\":\"2026-11-28\"}"),
                 expected("Marked request 2 paid on 2026-11-28.\n", "2",
                          "paid 2026-11-28 (marked by Boris Kolev 2026-11-30 15:00)"));
}

static void t_a_closed_request_is_refused_without_submitting(ctest_t *t) {
    uint32_t before;
    CHECK(t, story());
    CHECK(t, strncmp(bkfx_ok("mark_payment_paid", "{\"request_id\":1}"), "Marked", 6) == 0);
    CHECK(t, strncmp(bkfx_ok("cancel_payment_request", "{\"request_id\":2}"), "Cancelled", 9) == 0);
    before = bkfx_submits();
    CHECK_EQ_STR(t, bkfx_error("mark_payment_paid", "{\"request_id\":1}"),
                 "Refused: request 1 is already paid on 2026-11-30; nothing changed.\n");
    CHECK_EQ_STR(t, bkfx_error("cancel_payment_request", "{\"request_id\":1}"),
                 "Refused: request 1 is already paid on 2026-11-30; nothing changed.\n");
    CHECK_EQ_STR(t, bkfx_error("mark_payment_paid", "{\"request_id\":2}"),
                 "Refused: request 2 is already cancelled; nothing changed.\n");
    CHECK_EQ_STR(t, bkfx_error("cancel_payment_request", "{\"request_id\":2}"),
                 "Refused: request 2 is already cancelled; nothing changed.\n");
    CHECK_EQ_U64(t, bkfx_submits(), before);
}

static void t_cancel_shows_the_cancelled_request(ctest_t *t) {
    CHECK(t, story());
    CHECK_EQ_STR(t, bkfx_ok("cancel_payment_request", "{\"request_id\":2}"),
                 expected("Cancelled request 2.\n", "2", "cancelled (by Boris Kolev 2026-11-30 15:00)"));
}

static void t_rejections_and_failures_are_reported(ctest_t *t) {
    CHECK(t, story());
    bkfx_forge_rejection(PAYREQ_MARK_PAID, PAYREQ_REJECT_BAD_DATE);
    CHECK_EQ_STR(t, bkfx_error("mark_payment_paid", "{\"request_id\":1}"),
                 "Refused: the change is not valid (reason 4); nothing changed.\n");
    bkfx_forge_rejection(PAYREQ_CANCEL, PAYREQ_REJECT_NOT_REQUESTED);
    CHECK_EQ_STR(t, bkfx_error("cancel_payment_request", "{\"request_id\":1}"),
                 "Refused: the change is not valid (reason 6); nothing changed.\n");
    bkfx_forge_rejection(0, 0);
    bkfx_fail_submit(1);
    CHECK_EQ_STR(t, bkfx_error("mark_payment_paid", "{\"request_id\":1}"),
                 "Not marked: the change could not be recorded.\n");
    bkfx_fail_submit(1);
    CHECK_EQ_STR(t, bkfx_error("cancel_payment_request", "{\"request_id\":1}"),
                 "Not cancelled: the change could not be recorded.\n");
    bkfx_forge_silence(PAYREQ_CANCEL);
    CHECK_EQ_STR(t, bkfx_error("cancel_payment_request", "{\"request_id\":1}"),
                 "Not cancelled: the change could not be recorded.\n");
    CHECK_EQ_U64(t, payreq_status(bkfx_slice(PAYREQ_SLICE), 1, NULL), PAYREQ_REQUESTED);
}

static void t_one_request_shows_what_to_enter_while_open(ctest_t *t) {
    CHECK(t, story());
    snprintf(g_expected, sizeof g_expected,
             "Request 1: open.\nRequest 1 | open%sPay it in the Viva app:\n"
             "  Beneficiary: Ice supplier (saved as Example Ice Ltd), IBAN BG95EXMP12341012345678\n"
             "  Amount: 40.00 EUR\n  Reason: Ice for Friday\n",
             ice_line);
    CHECK_EQ_STR(t, bkfx_ok("list_payment_requests", "{\"request_id\":1,\"status\":\"paid\"}"), g_expected);
    CHECK(t, strncmp(bkfx_ok("cancel_payment_request", "{\"request_id\":1}"), "Cancelled", 9) == 0);
    snprintf(g_expected, sizeof g_expected,
             "Request 1: cancelled (by Boris Kolev 2026-11-30 15:00).\nRequest 1 | cancelled (by Boris Kolev "
             "2026-11-30 15:00)%s",
             ice_line);
    CHECK_EQ_STR(t, bkfx_ok("list_payment_requests", "{\"request_id\":1}"), g_expected);
}

static void t_an_open_request_turns_overdue_after_its_due_day(ctest_t *t) {
    CHECK(t, story());
    bkfx_set_now(bkfx_local("2026-12-03", 23, 59));
    CHECK(t, strstr(bkfx_ok("list_payment_requests", "{}"), "Request 2 | open | ") != NULL);
    bkfx_set_now(bkfx_local("2026-12-04", 0, 1));
    CHECK(t, strstr(bkfx_ok("list_payment_requests", "{}"), "Request 2 | open, OVERDUE | ") != NULL);
}

static void t_lists_filter_by_status_with_counted_headers(ctest_t *t) {
    CHECK(t, story());
    CHECK(t, strncmp(bkfx_ok("mark_payment_paid", "{\"request_id\":1}"), "Marked", 6) == 0);
    CHECK_EQ_STR(t, bkfx_line(bkfx_ok("list_payment_requests", "{}"), 0), "1 open payment request.");
    CHECK_EQ_STR(t, bkfx_line(bkfx_ok("list_payment_requests", "{\"status\":\"paid\"}"), 0),
                 "1 paid payment request.");
    CHECK_EQ_STR(t, bkfx_ok("list_payment_requests", "{\"status\":\"cancelled\"}"),
                 "No cancelled payment requests.\n");
    CHECK_EQ_STR(t, bkfx_line(bkfx_ok("list_payment_requests", "{\"status\":\"all\"}"), 0), "2 payment requests.");
    CHECK_EQ_STR(t, bkfx_line(bkfx_ok("list_payment_requests", "{\"status\":\"all\"}"), 1),
                 "Request 2 | open | 40.00 EUR | Ice supplier (saved as Example Ice Ltd) | IBAN "
                 "BG95EXMP12341012345678 | due 2026-12-03 | reason: Ice for Friday | by Ana Petrova 2026-11-30 14:30");
}

static void t_a_long_list_pages_by_fifty(ctest_t *t) {
    const char *text;
    uint32_t number;
    bool added = true;
    CHECK(t, story());
    for (number = 3; number <= 60; number++) added = added && request(bkfx_ice_iban, "40", "2026-12-03");
    CHECK(t, added);
    text = bkfx_ok("list_payment_requests", "{}");
    CHECK_EQ_U64(t, bkfx_lines(text), 52);
    CHECK_EQ_STR(t, bkfx_line(text, 0), "60 open payment requests.");
    CHECK(t, strncmp(bkfx_line(text, 1), "Request 60 | ", 13) == 0);
    CHECK_EQ_STR(t, bkfx_line(text, 51), "10 more not shown; call again with offset 50.");
    text = bkfx_ok("list_payment_requests", "{\"offset\":50}");
    CHECK_EQ_U64(t, bkfx_lines(text), 11);
    CHECK(t, strncmp(bkfx_line(text, 1), "Request 10 | ", 13) == 0);
    CHECK(t, strncmp(bkfx_line(text, 10), "Request 1 | ", 12) == 0);
}

static void t_the_longest_page_fits_the_text_budget(ctest_t *t) {
    char reason[160];
    const char *text;
    uint32_t number;
    bool added = true;
    CHECK(t, bkfx_open(bkfx_local("2026-11-30", 14, 30)));
    memset(reason, 'w', 140);
    reason[140] = 0;
    snprintf(g_args, sizeof g_args, "{\"iban\":\"%s\",\"amount\":1,\"reason\":\"%s\",\"due_date\":\"2026-12-05\"}",
             bkfx_ice_iban, reason);
    for (number = 1; number <= 300; number++) {
        bool is_error = true;
        (void)bkfx_call("request_payment", g_args, &is_error);
        added = added && !is_error;
    }
    CHECK(t, added);
    text = bkfx_ok("list_payment_requests", "{\"offset\":100}");
    CHECK(t, bkfx_text_len() <= BANKTOOL_TEXT_BUDGET);
    CHECK_EQ_U64(t, bkfx_lines(text), 52);
    CHECK_EQ_STR(t, bkfx_line(text, 51), "150 more not shown; call again with offset 150.");
}

CTEST_SUITE("banktool_close",
            {"mark_paid_defaults_to_today_and_shows_the_request", t_mark_paid_defaults_to_today_and_shows_the_request},
            {"a_closed_request_is_refused_without_submitting", t_a_closed_request_is_refused_without_submitting},
            {"cancel_shows_the_cancelled_request", t_cancel_shows_the_cancelled_request},
            {"rejections_and_failures_are_reported", t_rejections_and_failures_are_reported},
            {"one_request_shows_what_to_enter_while_open", t_one_request_shows_what_to_enter_while_open},
            {"an_open_request_turns_overdue_after_its_due_day", t_an_open_request_turns_overdue_after_its_due_day},
            {"lists_filter_by_status_with_counted_headers", t_lists_filter_by_status_with_counted_headers},
            {"a_long_list_pages_by_fifty", t_a_long_list_pages_by_fifty},
            {"the_longest_page_fits_the_text_budget", t_the_longest_page_fits_the_text_budget})
