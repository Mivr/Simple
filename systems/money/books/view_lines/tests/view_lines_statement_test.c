#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/view_lines/tests/view_lines_bench.h"

static bool world(void) {
    lines_account_seed old = {.label = "pay-old", .kind = BOOKS_ACCOUNT_PAYMENT_INSTITUTION, .currency = LINES_EUR,
                              .opened = "2025-03-01"};
    lines_account_seed leva = {.label = "leva", .kind = BOOKS_ACCOUNT_BANK, .currency = LINES_BGN, .opened = "2026-01-01"};
    return lines_open() && lines_account(&old) == 1 && lines_account(&leva) == 2;
}

static books_answered submit(uint8_t outcome, uint8_t account, uint16_t statement, uint8_t added) {
    books_answered answered = lines_answered(VIEW_LINES_TOOL_SUBMIT_STATEMENT, outcome);
    answered.account = account;
    answered.subject = statement;
    answered.added = added;
    return answered;
}

static books_answered refused(uint8_t reason, const char *day) {
    books_answered answered = submit(BOOKS_OUTCOME_REFUSED, 1, 0, 1);
    answered.reason = reason;
    answered.from_day = lines_day(day);
    return answered;
}

static bool says_error(uint8_t reason, const char *day, const char *expected) {
    books_answered answered = refused(reason, day);
    return lines_error_is(&answered, "", expected);
}

static void t_a_typed_and_a_parsed_statement_are_recorded(ctest_t *test) {
    lines_statement_seed typed = {.account = 1, .from = "2026-11-01", .until = "2026-11-30", .closing_cents = 1250, .n_lines = 1};
    lines_statement_seed parsed = {.account = 1, .from = "2026-10-01", .until = "2026-10-31", .opening_cents = -350};
    books_answered answered = submit(BOOKS_OUTCOME_DONE, 1, 1, 1);
    CHECK(test, world() && lines_statement(&typed) == 1);
    CHECK_EQ_STR(test, lines_says(&answered),
                 "Recorded statement 1 of pay-old, 2026-11-01 to 2026-11-30: 1 line expected, 0.00 EUR to 12.50 EUR.\n");
    CHECK(test, lines_statement(&parsed) == 2);
    answered = submit(BOOKS_OUTCOME_DONE, 1, 2, 1);
    CHECK_EQ_STR(test, lines_says(&answered),
                 "Recorded statement 2 of pay-old, 2026-10-01 to 2026-10-31: 0 lines expected, -3.50 EUR to 0.00 EUR.\n");
}

static void t_a_source_file_and_a_foreign_currency_are_kept(ctest_t *test) {
    lines_statement_seed given = {.account = 2, .from = "2026-11-01", .until = "2026-11-30", .opening_cents = 48075,
                                  .closing_cents = 10000000000, .n_lines = 40};
    books_answered answered = submit(BOOKS_OUTCOME_DONE, 2, 1, 1);
    CHECK(test, world() && lines_statement(&given) == 1);
    CHECK_EQ_STR(test, lines_says(&answered),
                 "Recorded statement 1 of leva, 2026-11-01 to 2026-11-30: 40 lines expected, 480.75 BGN (245.80 EUR) "
                 "to 100000000.00 BGN (51129188.12 EUR).\n");
}

static void t_a_retry_names_the_statement_already_held(ctest_t *test) {
    lines_statement_seed typed = {.account = 1, .from = "2026-11-01", .until = "2026-11-30", .closing_cents = 1250, .n_lines = 1};
    books_answered answered = submit(BOOKS_OUTCOME_UNCHANGED, 1, 1, 1);
    bool is_error = true;
    CHECK(test, world() && lines_statement(&typed) == 1);
    CHECK_EQ_STR(test, lines_text(&answered, &is_error), "Already recorded as statement 1.\n");
    CHECK(test, !is_error);
}

static void t_a_file_is_attached_and_attached_again(ctest_t *test) {
    lines_statement_seed typed = {.account = 1, .from = "2026-11-01", .until = "2026-11-30", .file = 4};
    books_answered attached = submit(BOOKS_OUTCOME_DONE, 1, 1, 0);
    books_answered again = submit(BOOKS_OUTCOME_UNCHANGED, 1, 1, 0);
    CHECK(test, world() && lines_statement(&typed) == 1);
    CHECK_EQ_STR(test, lines_says(&attached), "Attached file 4 to statement 1.\n");
    CHECK_EQ_STR(test, lines_says(&again), "Unchanged: statement 1 already has file 4.\n");
}

static bool not_recorded(uint8_t outcome, uint16_t statement, uint8_t added) {
    books_answered answered = submit(outcome, 1, statement, added);
    bool is_error = false;
    const char *text = lines_text(&answered, &is_error);
    return is_error && strcmp(text, "Not recorded: the change could not be recorded.\n") == 0;
}

static void t_a_statement_that_is_not_held_could_not_be_recorded(ctest_t *test) {
    CHECK(test, world());
    CHECK(test, not_recorded(BOOKS_OUTCOME_DONE, 7, 1));
    CHECK(test, not_recorded(BOOKS_OUTCOME_UNCHANGED, 0, 1));
    CHECK(test, not_recorded(BOOKS_OUTCOME_UNCHANGED, 7, 0));
}

static void t_days_the_account_was_not_active_are_refused(ctest_t *test) {
    CHECK(test, world());
    CHECK(test, says_error(BOOKS_BANKBOOK_REJECT_NOT_ACTIVE, "2025-02-20", "Refused: pay-old was not active on 2025-02-20; nothing changed.\n"));
}

static void t_a_closed_month_in_the_range_is_named(ctest_t *test) {
    CHECK(test, world());
    CHECK(test, says_error(BOOKS_BANKBOOK_REJECT_CLOSED, "2026-10-01", "Refused: 2026-10 is closed; reopen it first. Nothing changed.\n"));
}

static void t_rejections_from_the_sink_are_worded(ctest_t *test) {
    CHECK(test, world());
    CHECK(test, says_error(BOOKS_BANKBOOK_REJECT_BAD_DATE, NULL,
                           "Refused: the days are not valid (to_date before from_date, or more than 400 days); nothing changed.\n"));
    CHECK(test, says_error(BOOKS_BANKBOOK_REJECT_BAD_AMOUNT, NULL, "Refused: a balance is above 100000000 in size; nothing changed.\n"));
    CHECK(test, says_error(BOOKS_BANKBOOK_REJECT_UNKNOWN, NULL, "Refused: the account or statement is not known; nothing changed.\n"));
    CHECK(test, says_error(BOOKS_BANKBOOK_REJECT_FULL, NULL, "Refused: the list of statements is full (1024); nothing changed.\n"));
    CHECK(test, says_error(BOOKS_BANKBOOK_REJECT_BAD_FIELD, NULL,
                           "Refused: the statement is not valid (a field outside its limits); nothing changed.\n"));
}

static void t_a_changed_statement_names_its_number(ctest_t *test) {
    books_answered answered = refused(BOOKS_BANKBOOK_REJECT_CHANGED, NULL);
    CHECK(test, world());
    answered.subject = 1;
    CHECK(test, lines_error_is(&answered, "", "Refused: statement 1 differs; only file_id can be set. Nothing changed.\n"));
}

CTEST_SUITE("view_lines_statement",
            {"a_typed_and_a_parsed_statement_are_recorded", t_a_typed_and_a_parsed_statement_are_recorded},
            {"a_source_file_and_a_foreign_currency_are_kept", t_a_source_file_and_a_foreign_currency_are_kept},
            {"a_retry_names_the_statement_already_held", t_a_retry_names_the_statement_already_held},
            {"a_file_is_attached_and_attached_again", t_a_file_is_attached_and_attached_again},
            {"a_statement_that_is_not_held_could_not_be_recorded", t_a_statement_that_is_not_held_could_not_be_recorded},
            {"days_the_account_was_not_active_are_refused", t_days_the_account_was_not_active_are_refused},
            {"a_closed_month_in_the_range_is_named", t_a_closed_month_in_the_range_is_named},
            {"rejections_from_the_sink_are_worded", t_rejections_from_the_sink_are_worded},
            {"a_changed_statement_names_its_number", t_a_changed_statement_names_its_number})
