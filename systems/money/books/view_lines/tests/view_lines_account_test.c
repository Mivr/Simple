#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/view_lines/tests/view_lines_bench.h"

static books_answered change(uint8_t outcome, uint8_t account, uint8_t added) {
    books_answered answered = lines_answered(VIEW_LINES_TOOL_SET_ACCOUNT, outcome);
    answered.account = account;
    answered.subject = account;
    answered.added = added;
    return answered;
}

static books_answered refusal(uint8_t account, uint8_t reason, const char *day) {
    books_answered answered = change(BOOKS_OUTCOME_REFUSED, account, account == 0u ? 1u : 0u);
    answered.reason = reason;
    answered.from_day = lines_day(day);
    return answered;
}

static bool world(void) {
    lines_account_seed old = {.label = "pay-old", .iban = "LT123500010001234567", .kind = BOOKS_ACCOUNT_PAYMENT_INSTITUTION,
                              .currency = LINES_EUR, .opened = "2025-03-01"};
    lines_statement_seed statement = {.account = 1, .from = "2026-11-01", .until = "2026-11-30", .n_lines = 1};
    lines_line_seed line = {.statement = 1, .booked = "2026-11-25", .amount_cents = 500, .seq = 1};
    return lines_open() && lines_account(&old) == 1 && lines_statement(&statement) == 1 && lines_line(&line) == 1;
}

static void t_an_account_is_added_with_its_currency_and_iban(ctest_t *test) {
    lines_account_seed bank = {.label = "leva-bank", .iban = "BG80BNBG96611020345678", .kind = BOOKS_ACCOUNT_BANK,
                               .currency = LINES_BGN, .opened = "2024-01-15"};
    lines_account_seed box = {.label = "cash-box", .kind = BOOKS_ACCOUNT_OTHER, .currency = LINES_USD,
                              .opened = "2024-01-15", .closed = "2026-06-30"};
    books_answered added = change(BOOKS_OUTCOME_DONE, 2, 1);
    CHECK(test, world() && lines_account(&bank) == 2);
    CHECK_EQ_STR(test, lines_says(&added),
                 "Added account 2 leva-bank.\n"
                 "Account 2 leva-bank | bank | BGN | IBAN BG80BNBG96611020345678 | opened 2024-01-15 | no statement yet\n");
    added = change(BOOKS_OUTCOME_DONE, 3, 1);
    CHECK(test, lines_account(&box) == 3);
    CHECK_EQ_STR(test, lines_says(&added),
                 "Added account 3 cash-box.\n"
                 "Account 3 cash-box | other | USD | opened 2024-01-15 | closed 2026-06-30 | no statement yet\n");
}

static void t_a_change_keeps_what_is_not_given(ctest_t *test) {
    books_answered changed = change(BOOKS_OUTCOME_DONE, 1, 0);
    CHECK(test, world());
    memcpy(lines_book()->accounts[0].label, "pay-main", 8);
    lines_book()->accounts[0].label_len = 8;
    CHECK_EQ_STR(test, lines_says(&changed),
                 "Changed account 1.\n"
                 "Account 1 pay-main | payment institution | EUR | IBAN LT123500010001234567 | opened 2025-03-01 | "
                 "last balance 0.00 EUR on 2026-11-30\n");
}

static void t_the_same_values_again_change_nothing(ctest_t *test) {
    books_answered same = change(BOOKS_OUTCOME_UNCHANGED, 1, 0);
    bool is_error = true;
    CHECK(test, world());
    CHECK_EQ_STR(test, lines_text(&same, &is_error),
                 "Unchanged.\n"
                 "Account 1 pay-old | payment institution | EUR | IBAN LT123500010001234567 | opened 2025-03-01 | "
                 "last balance 0.00 EUR on 2026-11-30\n");
    CHECK(test, !is_error);
}

static void t_days_that_leave_lines_outside_are_refused_with_the_first_day(ctest_t *test) {
    books_answered answered = refusal(1, BOOKS_BANKBOOK_REJECT_HAS_LINES, "2026-11-01");
    CHECK(test, world());
    CHECK(test, lines_error_is(&answered, "",
                               "Refused: account 1 has lines or statements outside those days (first 2026-11-01); "
                               "nothing changed.\n"));
}

static void t_a_closed_day_before_the_opened_day_is_refused(ctest_t *test) {
    books_answered answered = refusal(1, BOOKS_BANKBOOK_REJECT_BAD_DATE, NULL);
    CHECK(test, world());
    CHECK(test, lines_error_is(&answered, "", "Refused: closed_date is before opened_date; nothing changed.\n"));
    answered = refusal(0, BOOKS_BANKBOOK_REJECT_BAD_DATE, NULL);
    CHECK(test, lines_error_is(&answered, "", "Refused: closed_date is before opened_date; nothing changed.\n"));
}

static void t_the_seventeenth_account_is_refused(ctest_t *test) {
    books_answered answered = refusal(0, BOOKS_BANKBOOK_REJECT_FULL, NULL);
    CHECK(test, world());
    CHECK(test, lines_error_is(&answered, "", "Refused: the list of accounts is full (16); nothing changed.\n"));
}

static void t_rejections_from_the_sink_are_worded(ctest_t *test) {
    CHECK(test, world());
    books_answered answered = refusal(1, BOOKS_BANKBOOK_REJECT_UNKNOWN, NULL);
    CHECK(test, lines_error_is(&answered, "", "Refused: account 1 is not known; nothing changed.\n"));
    answered = refusal(1, BOOKS_BANKBOOK_REJECT_BAD_FIELD, NULL);
    CHECK(test, lines_error_is(&answered, "", "Refused: the account is not valid (a field outside its limits); nothing changed.\n"));
    answered = refusal(1, BOOKS_BANKBOOK_REJECT_FIXED, NULL);
    CHECK(test, lines_error_is(&answered, "",
                               "Refused: kind, currency and IBAN cannot change; add a new account instead. Nothing changed.\n"));
    answered = refusal(1, 99, NULL);
    CHECK(test, lines_error_is(&answered, "", "Refused: the change is not valid (reason 99); nothing changed.\n"));
}

static void t_a_change_that_is_not_in_the_book_is_worded(ctest_t *test) {
    books_answered changed = change(BOOKS_OUTCOME_DONE, 1, 0);
    books_answered added = change(BOOKS_OUTCOME_DONE, 5, 1);
    bool is_error = false;
    CHECK(test, world());
    changed.account = 9;
    CHECK_EQ_STR(test, lines_text(&changed, &is_error), "Not changed: the change could not be recorded.\n");
    CHECK(test, is_error);
    CHECK_EQ_STR(test, lines_text(&added, &is_error), "Not added: the change could not be recorded.\n");
    CHECK(test, is_error);
}

static void t_a_label_that_is_taken_names_its_owner(ctest_t *test) {
    books_answered answered = refusal(0, BOOKS_BANKBOOK_REJECT_BAD_FIELD, NULL);
    CHECK(test, world());
    answered.refusal = VIEW_LINES_REFUSAL_LABEL_TAKEN;
    answered.subject = 1;
    CHECK(test, lines_error_is(&answered, "pay-old", "Refused: pay-old is already used by account 1; nothing changed.\n"));
}

static void t_a_label_with_a_semicolon_changes_the_ending(ctest_t *test) {
    books_answered answered = refusal(1, BOOKS_BANKBOOK_REJECT_NOT_ACTIVE, "2026-11-30");
    CHECK(test, world());
    CHECK(test, lines_error_is(&answered, "", "Refused: pay-old was not active on 2026-11-30; nothing changed.\n"));
    memcpy(lines_book()->accounts[0].label, "pay;old", 7);
    CHECK(test, lines_error_is(&answered, "", "Refused: pay;old was not active on 2026-11-30. Nothing changed.\n"));
}

static bool second_currency_world(void) {
    lines_account_seed leva = {.label = "leva-main", .kind = BOOKS_ACCOUNT_BANK, .currency = LINES_BGN, .opened = "2026-01-01"};
    lines_account_seed dollars = {.label = "usd", .kind = BOOKS_ACCOUNT_BANK, .currency = LINES_USD, .opened = "2026-01-01"};
    return world() && lines_account(&leva) == 2 && lines_account(&dollars) == 3;
}

static bool closing_statements(void) {
    lines_statement_seed first = {.account = 2, .from = "2026-11-01", .until = "2026-11-30", .closing_cents = -48075};
    lines_statement_seed second = {.account = 3, .from = "2026-11-01", .until = "2026-11-30", .closing_cents = 1200};
    return lines_statement(&first) == 2 && lines_statement(&second) == 3;
}

static const char *account_row(uint8_t account) {
    books_answered answered = change(BOOKS_OUTCOME_UNCHANGED, account, 0);
    return lines_row(lines_says(&answered), 1);
}

static void t_balances_in_other_currencies_show_their_euro_value(ctest_t *test) {
    CHECK(test, second_currency_world() && closing_statements());
    CHECK_EQ_STR(test, account_row(2),
                 "Account 2 leva-main | bank | BGN | opened 2026-01-01 | last balance -480.75 BGN (-245.80 EUR) on 2026-11-30");
    CHECK_EQ_STR(test, account_row(3),
                 "Account 3 usd | bank | USD | opened 2026-01-01 | last balance 12.00 USD (no euro value) on 2026-11-30");
}

CTEST_SUITE("view_lines_account",
            {"an_account_is_added_with_its_currency_and_iban", t_an_account_is_added_with_its_currency_and_iban},
            {"a_change_keeps_what_is_not_given", t_a_change_keeps_what_is_not_given},
            {"the_same_values_again_change_nothing", t_the_same_values_again_change_nothing},
            {"days_that_leave_lines_outside_are_refused_with_the_first_day",
             t_days_that_leave_lines_outside_are_refused_with_the_first_day},
            {"a_closed_day_before_the_opened_day_is_refused", t_a_closed_day_before_the_opened_day_is_refused},
            {"the_seventeenth_account_is_refused", t_the_seventeenth_account_is_refused},
            {"rejections_from_the_sink_are_worded", t_rejections_from_the_sink_are_worded},
            {"a_change_that_is_not_in_the_book_is_worded", t_a_change_that_is_not_in_the_book_is_worded},
            {"a_label_that_is_taken_names_its_owner", t_a_label_that_is_taken_names_its_owner},
            {"a_label_with_a_semicolon_changes_the_ending", t_a_label_with_a_semicolon_changes_the_ending},
            {"balances_in_other_currencies_show_their_euro_value",
             t_balances_in_other_currencies_show_their_euro_value})
