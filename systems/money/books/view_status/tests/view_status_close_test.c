#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/view_status/tests/view_status_bench.h"

static const char closed_text[] =
    "Closed 2026-11.\n"
    "Figures stored: bank net 329.58 EUR; cash net 812.50 EUR; invoices 10840.20 EUR; receipts 25930.10 EUR; fiscal "
    "25930.10 EUR; undocumented 2344.50 EUR; shift pay 3940.00 EUR.\n"
    "Build the package with the pack program, send it, then confirm package_sent.\n";

static const char reopened_text[] =
    "Reopened 2026-11 (reopen 1): Late supplier invoice found.\n"
    "The package of 2026-11 is out of date: fix the books, close the month again and send the new package.\n";

static bool world(void) {
    status_account_seed wallet = {.label = "wallet-eur", .opened = "2026-10-01", .currency = STATUS_EUR};
    if (!status_open()) return false;
    status_set_now("2026-12-09", 64800);
    status_person(STATUS_PERSON, "Example Person");
    return status_account(&wallet) == 1;
}

static void close_row(const char *month, uint8_t closes) {
    status_close_seed seed = {.month = month, .person = STATUS_PERSON, .closes = closes, .closed_utc = 1796112000,
                              .figures = {32958, 81250, 1084020, 2593010, 2593010, 234450, 394000}};
    status_closed(&seed);
}

static books_answered close_answer(uint8_t outcome, uint8_t reason) {
    books_answered answered = status_answered(VIEW_STATUS_TOOL_CLOSE, outcome);
    answered.month_day = status_day("2026-11-01");
    answered.reason = reason;
    return answered;
}

static void t_a_close_prints_the_figures_the_month_stored(ctest_t *test) {
    books_answered answered = close_answer(BOOKS_OUTCOME_DONE, 0);
    bool is_error = true;
    CHECK(test, world());
    close_row("2026-11-01", 1);
    CHECK_EQ_STR(test, status_text(&answered, "", &is_error), closed_text);
    CHECK(test, !is_error);
}

static void t_a_close_without_a_stored_month_is_broken(ctest_t *test) {
    books_answered answered = close_answer(BOOKS_OUTCOME_DONE, 0);
    CHECK(test, world());
    CHECK(test, status_broken_reply(&answered, "", false));
}

static void t_a_close_that_is_before_the_books_says_so(ctest_t *test) {
    books_answered answered = close_answer(BOOKS_OUTCOME_REFUSED, BOOKS_MONTHEND_REJECT_BAD_MONTH);
    CHECK(test, world());
    answered.month_day = status_day("2024-01-01");
    answered.ready_day = status_day("2024-02-08");
    CHECK(test, status_error_is(&answered, "", "Refused: 2024-01 is before the books; nothing changed.\n"));
    answered.ready_day = 0;
    CHECK(test, status_error_is(&answered, "", "Refused: 2024-01 has not started yet; nothing changed.\n"));
}

static void t_a_close_before_the_eighth_names_the_day(ctest_t *test) {
    books_answered answered = close_answer(BOOKS_OUTCOME_REFUSED, BOOKS_MONTHEND_REJECT_TOO_EARLY);
    CHECK(test, world());
    answered.ready_day = status_day("2026-12-08");
    CHECK(test, status_error_is(&answered, "", "Refused: 2026-11 can be closed from 2026-12-08; nothing changed.\n"));
}

static void t_a_close_that_is_not_ready_lists_the_open_items(ctest_t *test) {
    books_answered answered = close_answer(BOOKS_OUTCOME_REFUSED, BOOKS_MONTHEND_REJECT_NOT_MARKED);
    CHECK(test, world());
    answered.not_ready = 0xFB;
    CHECK(test, status_error_is(&answered, "",
                                "Refused: 2026-11 is not ready: statements, fiscal, bank_matched, cash, shifts, "
                                "paper_invoices_scanned, undocumented_reviewed. Nothing changed.\n"));
    answered.not_ready = 0x100;
    CHECK(test, status_error_is(&answered, "", "Refused: 2026-11 is not ready. Nothing changed.\n"));
    answered.not_ready = 0x80;
    CHECK(test, status_error_is(&answered, "", "Refused: 2026-11 is not ready: undocumented_reviewed. Nothing changed.\n"));
    answered.not_ready = 0x01;
    CHECK(test, status_error_is(&answered, "", "Refused: 2026-11 is not ready: statements. Nothing changed.\n"));
}

static void t_the_other_close_refusals_have_their_words(ctest_t *test) {
    books_answered answered = close_answer(BOOKS_OUTCOME_REFUSED, BOOKS_MONTHEND_REJECT_ALREADY);
    CHECK(test, world());
    CHECK(test, status_error_is(&answered, "", "Refused: 2026-11 is already closed; nothing changed.\n"));
    answered.reason = BOOKS_MONTHEND_REJECT_FULL;
    CHECK(test, status_error_is(&answered, "",
                                "Refused: the month-end store is full (240 months, 2048 marks or 512 classes); nothing changed.\n"));
    answered.reason = BOOKS_MONTHEND_REJECT_BAD_FIELD;
    CHECK(test, status_error_is(&answered, "", "Refused: the close is not valid (a field outside its limits); nothing changed.\n"));
    answered.reason = 99;
    CHECK(test, status_error_is(&answered, "", "Refused: the change is not valid (reason 99); nothing changed.\n"));
}

static void t_a_close_answered_broken_says_what_could_not_be_computed(ctest_t *test) {
    books_answered answered = close_answer(BOOKS_OUTCOME_BROKEN, 0);
    CHECK(test, world());
    CHECK(test, status_error_is(&answered, "", "the month-end tools are not available.\n"));
    answered.month_day += 4;
    CHECK(test, status_error_is(&answered, "", "Refused: the checklist could not be computed.\n"));
}

static books_answered reopen_answer(uint8_t outcome, uint8_t reason) {
    books_answered answered = status_answered(VIEW_STATUS_TOOL_REOPEN, outcome);
    answered.month_day = status_day("2026-11-01");
    answered.reason = reason;
    answered.reopens = 1;
    return answered;
}

static void t_a_reopen_names_the_reason_and_the_count(ctest_t *test) {
    books_answered answered = reopen_answer(BOOKS_OUTCOME_DONE, 0);
    CHECK(test, world());
    CHECK_EQ_STR(test, status_says(&answered, "Late supplier invoice found"), reopened_text);
    answered.reopens = 255;
    CHECK_EQ_STR(test, status_row(status_says(&answered, "x"), 0), "Reopened 2026-11 (reopen 255): x.");
}

static void t_a_reopen_of_an_open_month_is_refused(ctest_t *test) {
    books_answered answered = reopen_answer(BOOKS_OUTCOME_REFUSED, BOOKS_MONTHEND_REJECT_NOT_CLOSED);
    CHECK(test, world());
    CHECK(test, status_error_is(&answered, "Late supplier invoice found", "Refused: 2026-11 is not closed; nothing changed.\n"));
    answered.reason = BOOKS_MONTHEND_REJECT_BAD_FIELD;
    CHECK(test, status_error_is(&answered, "", "Refused: the reopen is not valid (a field outside its limits); nothing changed.\n"));
    answered.reason = BOOKS_MONTHEND_REJECT_BAD_MONTH;
    CHECK(test, status_error_is(&answered, "", "Refused: 2026-11 has not started yet; nothing changed.\n"));
}

CTEST_SUITE("view_status_close", {"a_close_prints_the_figures_the_month_stored", t_a_close_prints_the_figures_the_month_stored},
            {"a_close_without_a_stored_month_is_broken", t_a_close_without_a_stored_month_is_broken},
            {"a_close_that_is_before_the_books_says_so", t_a_close_that_is_before_the_books_says_so},
            {"a_close_before_the_eighth_names_the_day", t_a_close_before_the_eighth_names_the_day},
            {"a_close_that_is_not_ready_lists_the_open_items", t_a_close_that_is_not_ready_lists_the_open_items},
            {"the_other_close_refusals_have_their_words", t_the_other_close_refusals_have_their_words},
            {"a_close_answered_broken_says_what_could_not_be_computed", t_a_close_answered_broken_says_what_could_not_be_computed},
            {"a_reopen_names_the_reason_and_the_count", t_a_reopen_names_the_reason_and_the_count},
            {"a_reopen_of_an_open_month_is_refused", t_a_reopen_of_an_open_month_is_refused})
