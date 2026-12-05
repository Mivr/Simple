#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/view_lines/tests/view_lines_bench.h"

static bool world(void) {
    lines_account_seed wallet = {.label = "wallet", .kind = BOOKS_ACCOUNT_ACQUIRER_WALLET, .currency = LINES_EUR,
                                 .opened = "2025-06-01"};
    lines_account_seed leva = {.label = "leva", .kind = BOOKS_ACCOUNT_BANK, .currency = LINES_BGN, .opened = "2025-06-01"};
    lines_statement_seed first = {.account = 1, .from = "2026-11-01", .until = "2026-11-30", .closing_cents = 1000, .n_lines = 3};
    lines_statement_seed second = {.account = 2, .from = "2026-11-01", .until = "2026-11-30"};
    return lines_open() && lines_account(&wallet) == 1 && lines_account(&leva) == 2 && lines_statement(&first) == 1 &&
           lines_statement(&second) == 2;
}

static bool put_line(uint16_t statement, const char *booked, int64_t cents, uint16_t seq) {
    lines_line_seed seed = {.statement = statement, .booked = booked, .amount_cents = cents, .seq = seq};
    return lines_line(&seed) != 0u;
}

static void t_lines_are_recorded_held_and_refused_in_one_call(ctest_t *test) {
    books_answered_batch answered = lines_batch_answered(1, 3, BOOKS_OUTCOME_DONE);
    books_line_result results[3] = {lines_result(BOOKS_LINE_RECORDED, "2026-11-04", 500, 0),
                                    lines_result(BOOKS_LINE_HELD, "2026-11-03", 400, 0),
                                    lines_result(BOOKS_LINE_REFUSED, "2026-12-02", 100, BOOKS_BANKBOOK_REJECT_BAD_DATE)};
    bool is_error = true;
    CHECK(test, world() && put_line(1, "2026-11-03", 400, 1) && put_line(1, "2026-11-04", 500, 2));
    CHECK_EQ_STR(test, lines_batch_text(&answered, results, &is_error),
                 "Statement 1 of wallet: 1 recorded, 1 already held, 1 refused.\n"
                 "- line 2 (2026-12-02 1.00 EUR): a date is outside its limits (the days of the statement, at most 400 "
                 "days, value_date within 7 days)\n"
                 "Statement 1 is not complete yet: 2 of 3 lines, sum 9.00 EUR, expected 10.00 EUR.\n");
    CHECK(test, !is_error);
}

static void t_a_complete_statement_says_so(ctest_t *test) {
    books_answered_batch answered = lines_batch_answered(1, 1, BOOKS_OUTCOME_DONE);
    books_line_result result = lines_result(BOOKS_LINE_RECORDED, "2026-11-30", 100, 0);
    bool is_error = true;
    CHECK(test, world() && put_line(1, "2026-11-03", 400, 1) && put_line(1, "2026-11-04", 500, 2));
    CHECK(test, put_line(1, "2026-11-30", 100, 3));
    CHECK_EQ_STR(test, lines_batch_text(&answered, &result, &is_error),
                 "Statement 1 of wallet: 1 recorded, 0 already held, 0 refused.\n"
                 "Statement 1 is complete: 3 lines, 10.00 EUR from 0.00 EUR to 10.00 EUR.\n");
}

static void t_nothing_recorded_or_held_is_an_error(ctest_t *test) {
    books_answered_batch answered = lines_batch_answered(2, 1, BOOKS_OUTCOME_REFUSED);
    books_line_result result = lines_result(BOOKS_LINE_REFUSED, "2026-11-05", -48075, BOOKS_BANKBOOK_REJECT_VOIDED);
    bool is_error = false;
    CHECK(test, world());
    lines_book()->statements[1].void_reason = 1;
    CHECK_EQ_STR(test, lines_batch_text(&answered, &result, &is_error),
                 "Statement 2 of leva: 0 recorded, 0 already held, 1 refused.\n"
                 "- line 0 (2026-11-05 -480.75 BGN (-245.80 EUR)): statement 2 is voided\n"
                 "Statement 2 is not complete yet: 0 of 0 lines, sum 0.00 BGN, expected 0.00 BGN.\n");
    CHECK(test, is_error);
    result.reason = BOOKS_BANKBOOK_REJECT_CLOSED;
    CHECK_EQ_STR(test, lines_row(lines_batch_text(&answered, &result, &is_error), 1),
                 "- line 0 (2026-11-05 -480.75 BGN (-245.80 EUR)): 2026-11 is closed; reopen it first");
}

static void t_rejections_and_failures_of_a_line_are_worded(ctest_t *test) {
    books_answered_batch answered = lines_batch_answered(1, 1, BOOKS_OUTCOME_REFUSED);
    books_line_result result = lines_result(BOOKS_LINE_REFUSED, "2026-11-04", 500, BOOKS_BANKBOOK_REJECT_NOT_ACTIVE);
    bool is_error = false;
    CHECK(test, world());
    CHECK_EQ_STR(test, lines_row(lines_batch_text(&answered, &result, &is_error), 1),
                 "- line 0 (2026-11-04 5.00 EUR): wallet was not active on 2026-11-04");
    result.reason = BOOKS_BANKBOOK_REJECT_CHANGED;
    CHECK_EQ_STR(test, lines_row(lines_batch_text(&answered, &result, &is_error), 1),
                 "- line 0 (2026-11-04 5.00 EUR): a line with this bank_ref is held with other content");
    result.reason = BOOKS_BANKBOOK_REJECT_FULL;
    CHECK_EQ_STR(test, lines_row(lines_batch_text(&answered, &result, &is_error), 1),
                 "- line 0 (2026-11-04 5.00 EUR): the list of bank lines is full (16384)");
    result.reason = BOOKS_BANKBOOK_REJECT_TEXTS_FULL;
    CHECK_EQ_STR(test, lines_row(lines_batch_text(&answered, &result, &is_error), 1),
                 "- line 0 (2026-11-04 5.00 EUR): the text store of the bank books is full");
    result.reason = 0;
    CHECK_EQ_STR(test, lines_row(lines_batch_text(&answered, &result, &is_error), 1),
                 "- line 0 (2026-11-04 5.00 EUR): could not be recorded");
}

static void t_texts_stop_at_the_first_part_not_recorded(ctest_t *test) {
    books_answered_batch answered = lines_batch_answered(1, 1, BOOKS_OUTCOME_DONE);
    books_line_result result = lines_result(BOOKS_LINE_RECORDED, "2026-11-04", 500, 0);
    bool is_error = true;
    CHECK(test, world());
    result.stopped_field = 1;
    result.stopped_reason = BOOKS_BANKBOOK_REJECT_TEXT_ORDER;
    CHECK_EQ_STR(test, lines_row(lines_batch_text(&answered, &result, &is_error), 1),
                 "- line 0: its name was not recorded completely (a text part came out of order).");
    result.stopped_field = 2;
    result.stopped_reason = 0;
    CHECK_EQ_STR(test, lines_row(lines_batch_text(&answered, &result, &is_error), 1),
                 "- line 0: its reference was not recorded completely (could not be recorded).");
    result.stopped_field = 3;
    CHECK_EQ_STR(test, lines_row(lines_batch_text(&answered, &result, &is_error), 1),
                 "- line 0: its party account was not recorded completely (could not be recorded).");
    CHECK(test, !is_error);
}

static void t_a_statement_not_in_the_book_has_no_label(ctest_t *test) {
    books_answered_batch answered = lines_batch_answered(9, 1, BOOKS_OUTCOME_DONE);
    books_line_result result = lines_result(BOOKS_LINE_RECORDED, "2026-11-04", 500, 0);
    bool is_error = true;
    CHECK(test, world());
    CHECK_EQ_STR(test, lines_batch_text(&answered, &result, &is_error),
                 "Statement 9 of account 0: 1 recorded, 0 already held, 0 refused.\n");
}

static bool direct_broken(const books_answered_batch *answered, const lines_direct *given) {
    static lines_capture capture;
    core_str_t text;
    bool is_error = false;
    lines_direct_batch(answered, given, &capture);
    if (capture.commits != 1u || capture.reserved_kind != BOOKS_CALL_REPLY) return false;
    if (!lines_render_payload(capture.bytes, capture.reserved_bytes, &text, &is_error)) return false;
    return is_error && strcmp(lines_not_available, text.ptr) == 0;
}

static void t_a_batch_with_a_wrong_count_is_not_available(ctest_t *test) {
    books_answered_batch answered = lines_batch_answered(1, 2, BOOKS_OUTCOME_DONE);
    books_line_result results[2] = {lines_result(BOOKS_LINE_RECORDED, "2026-11-04", 500, 0)};
    lines_direct given = {.tail = (const unsigned char *)results, .tail_bytes = sizeof results[0]};
    CHECK(test, world());
    CHECK(test, direct_broken(&answered, &given));
    answered.line_count = 0;
    given.tail_bytes = 0;
    CHECK(test, direct_broken(&answered, &given));
    answered = lines_batch_answered(1, 1, BOOKS_OUTCOME_BROKEN);
    given.tail_bytes = sizeof results[0];
    CHECK(test, direct_broken(&answered, &given));
    answered = lines_batch_answered(1, 1, BOOKS_OUTCOME_READ);
    CHECK(test, direct_broken(&answered, &given));
}

CTEST_SUITE("view_lines_batch",
            {"lines_are_recorded_held_and_refused_in_one_call", t_lines_are_recorded_held_and_refused_in_one_call},
            {"a_complete_statement_says_so", t_a_complete_statement_says_so},
            {"nothing_recorded_or_held_is_an_error", t_nothing_recorded_or_held_is_an_error},
            {"rejections_and_failures_of_a_line_are_worded", t_rejections_and_failures_of_a_line_are_worded},
            {"texts_stop_at_the_first_part_not_recorded", t_texts_stop_at_the_first_part_not_recorded},
            {"a_statement_not_in_the_book_has_no_label", t_a_statement_not_in_the_book_has_no_label},
            {"a_batch_with_a_wrong_count_is_not_available", t_a_batch_with_a_wrong_count_is_not_available})
