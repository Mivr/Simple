#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/view_status/tests/view_status_bench.h"

static bool world(void) {
    status_account_seed wallet = {.label = "wallet-eur", .opened = "2026-10-01", .currency = STATUS_EUR};
    status_device_seed bar = {.label = "bar-1", .from = "2026-01-01", .register_kind = BOOKS_REGISTER_BAR};
    if (!status_open()) return false;
    status_set_now("2026-12-06", 36000);
    status_person(STATUS_PERSON, "Example Person");
    return status_account(&wallet) == 1 && status_device(&bar) == 1;
}

static void confirmed_paper(void) {
    status_mark_seed mark = {.month = "2026-11-01", .item = BOOKS_ITEM_PAPER_INVOICES_SCANNED, .action = BOOKS_MARK_CONFIRM,
                             .person = STATUS_PERSON, .decided_utc = 1796112000};
    status_mark(&mark);
}

static const char paper_line[] = "7 paper_invoices_scanned: done (confirmed by Example Person on 2026-12-01).\n";

static void t_a_confirmation_names_the_item_and_shows_its_line(ctest_t *test) {
    books_answered answered = status_confirm("2026-11-01", BOOKS_ITEM_PAPER_INVOICES_SCANNED, BOOKS_MARK_CONFIRM, BOOKS_OUTCOME_DONE);
    char expected[256];
    CHECK(test, world());
    confirmed_paper();
    strcpy(expected, "Confirmed paper_invoices_scanned of 2026-11.\n");
    strcat(expected, paper_line);
    CHECK_EQ_STR(test, status_says(&answered, ""), expected);
}

static void t_an_unchanged_answer_says_so_and_shows_the_line(ctest_t *test) {
    books_answered answered = status_confirm("2026-11-01", BOOKS_ITEM_PAPER_INVOICES_SCANNED, BOOKS_MARK_CONFIRM, BOOKS_OUTCOME_UNCHANGED);
    char expected[256];
    CHECK(test, world());
    confirmed_paper();
    strcpy(expected, "Unchanged.\n");
    strcat(expected, paper_line);
    CHECK_EQ_STR(test, status_says(&answered, ""), expected);
}

static void t_a_device_waiver_names_the_device_and_the_kind(ctest_t *test) {
    books_answered answered = status_confirm("2026-11-01", BOOKS_ITEM_FISCAL, BOOKS_MARK_WAIVE, BOOKS_OUTCOME_DONE);
    CHECK(test, world());
    answered.mark_subject = 1;
    answered.report = BOOKS_REPORT_PAYMENTS;
    CHECK_EQ_STR(test, status_row(status_says(&answered, "Paper roll lost"), 0),
                 "Waived fiscal of 2026-11 for bar-1 (payments report): Paper roll lost.");
    answered.report = BOOKS_REPORT_VAT;
    CHECK_EQ_STR(test, status_row(status_says(&answered, "Paper roll lost"), 0),
                 "Waived fiscal of 2026-11 for bar-1 (vat report): Paper roll lost.");
    answered.report = BOOKS_REPORT_BOTH;
    CHECK_EQ_STR(test, status_row(status_says(&answered, "Paper roll lost"), 0),
                 "Waived fiscal of 2026-11 for bar-1: Paper roll lost.");
}

static void t_an_account_waiver_names_the_account(ctest_t *test) {
    books_answered answered = status_confirm("2026-11-01", BOOKS_ITEM_STATEMENTS, BOOKS_MARK_WAIVE, BOOKS_OUTCOME_DONE);
    CHECK(test, world());
    answered.mark_subject = 1;
    CHECK_EQ_STR(test, status_row(status_says(&answered, "Bank sends it late"), 0),
                 "Waived statements of 2026-11 for wallet-eur: Bank sends it late.");
    answered.mark_subject = 9;
    CHECK_EQ_STR(test, status_row(status_says(&answered, "Bank sends it late"), 0),
                 "Waived statements of 2026-11 for account 9: Bank sends it late.");
}

static void t_a_withdrawal_names_what_it_took_back(ctest_t *test) {
    books_answered answered = status_confirm("2026-11-01", BOOKS_ITEM_PAPER_INVOICES_SCANNED, BOOKS_MARK_WITHDRAW, BOOKS_OUTCOME_DONE);
    CHECK(test, world());
    answered.what = BOOKS_MARK_CONFIRM;
    CHECK_EQ_STR(test, status_row(status_says(&answered, ""), 0), "Withdrew the confirmation of paper_invoices_scanned of 2026-11.");
    answered.what = BOOKS_MARK_WAIVE;
    CHECK_EQ_STR(test, status_row(status_says(&answered, ""), 0), "Withdrew the waiver of paper_invoices_scanned of 2026-11.");
    answered.checklist_item = BOOKS_ITEM_FISCAL;
    answered.mark_subject = 1;
    answered.report = BOOKS_REPORT_PAYMENTS;
    CHECK_EQ_STR(test, status_row(status_says(&answered, ""), 0), "Withdrew the waiver of fiscal of 2026-11 for bar-1 (payments report).");
}

typedef struct refusal_case {
    uint8_t reason;
    uint8_t item;
    const char *month;
    const char *expected;
} refusal_case;

static const refusal_case refusals[] = {
    {BOOKS_MONTHEND_REJECT_NOT_CLOSED, BOOKS_ITEM_PACKAGE_SENT, "2026-11-01",
     "Refused: 2026-11 is not closed; package_sent is confirmed after closing. Nothing changed.\n"},
    {BOOKS_MONTHEND_REJECT_CLOSED, BOOKS_ITEM_PAPER_INVOICES_SCANNED, "2026-10-01",
     "Refused: 2026-10 is closed; only package_sent can be confirmed. Nothing changed.\n"},
    {BOOKS_MONTHEND_REJECT_FULL, 7, "2026-11-01",
     "Refused: the month-end store is full (240 months, 2048 marks or 512 classes); nothing changed.\n"},
    {BOOKS_MONTHEND_REJECT_UNKNOWN, 7, "2026-11-01", "Refused: the account or device is not known; nothing changed.\n"},
    {BOOKS_MONTHEND_REJECT_BAD_MONTH, 7, "2026-11-01", "Refused: 2026-11 has not started yet; nothing changed.\n"},
    {BOOKS_MONTHEND_REJECT_NOT_MARKED, BOOKS_ITEM_FISCAL, "2026-11-01",
     "Refused: fiscal has no confirmation or waiver to withdraw; nothing changed.\n"},
    {BOOKS_MONTHEND_REJECT_BAD_FIELD, 7, "2026-11-01", "Refused: the mark is not valid (a field outside its limits); nothing changed.\n"},
    {77, 7, "2026-11-01", "Refused: the change is not valid (reason 77); nothing changed.\n"},
};

static void t_every_refusal_has_its_old_words_and_ending(ctest_t *test) {
    CHECK(test, world());
    for (size_t place = 0; place < sizeof refusals / sizeof refusals[0]; place++) {
        books_answered answered = status_confirm(refusals[place].month, refusals[place].item, BOOKS_MARK_CONFIRM, BOOKS_OUTCOME_REFUSED);
        answered.reason = refusals[place].reason;
        CHECK(test, status_error_is(&answered, "", refusals[place].expected));
    }
}

static void t_a_done_answer_is_not_an_error_and_a_refusal_is(ctest_t *test) {
    books_answered done = status_confirm("2026-11-01", BOOKS_ITEM_PAPER_INVOICES_SCANNED, BOOKS_MARK_CONFIRM, BOOKS_OUTCOME_DONE);
    books_answered refused = status_confirm("2026-11-01", BOOKS_ITEM_PAPER_INVOICES_SCANNED, BOOKS_MARK_CONFIRM, BOOKS_OUTCOME_REFUSED);
    bool is_error = true;
    CHECK(test, world());
    (void)status_text(&done, "", &is_error);
    CHECK(test, !is_error);
    (void)status_text(&refused, "", &is_error);
    CHECK(test, is_error);
}

static void t_an_item_outside_the_list_shows_no_item_line(ctest_t *test) {
    books_answered answered = status_confirm("2026-11-01", 0, BOOKS_MARK_CONFIRM, BOOKS_OUTCOME_UNCHANGED);
    CHECK(test, world());
    CHECK_EQ_STR(test, status_says(&answered, ""), "Unchanged.\n");
}

static void t_a_month_that_cannot_be_checked_shows_no_item_line(ctest_t *test) {
    books_answered answered = status_confirm("2026-11-01", BOOKS_ITEM_PAPER_INVOICES_SCANNED, BOOKS_MARK_CONFIRM, BOOKS_OUTCOME_DONE);
    CHECK(test, world());
    answered.month_day += 4;
    CHECK_EQ_STR(test, status_says(&answered, ""), "Confirmed paper_invoices_scanned of 2026-11.\n");
}

CTEST_SUITE("view_status_confirm",
            {"a_confirmation_names_the_item_and_shows_its_line", t_a_confirmation_names_the_item_and_shows_its_line},
            {"an_unchanged_answer_says_so_and_shows_the_line", t_an_unchanged_answer_says_so_and_shows_the_line},
            {"a_device_waiver_names_the_device_and_the_kind", t_a_device_waiver_names_the_device_and_the_kind},
            {"an_account_waiver_names_the_account", t_an_account_waiver_names_the_account},
            {"a_withdrawal_names_what_it_took_back", t_a_withdrawal_names_what_it_took_back},
            {"every_refusal_has_its_old_words_and_ending", t_every_refusal_has_its_old_words_and_ending},
            {"a_done_answer_is_not_an_error_and_a_refusal_is", t_a_done_answer_is_not_an_error_and_a_refusal_is},
            {"an_item_outside_the_list_shows_no_item_line", t_an_item_outside_the_list_shows_no_item_line},
            {"a_month_that_cannot_be_checked_shows_no_item_line", t_a_month_that_cannot_be_checked_shows_no_item_line})
