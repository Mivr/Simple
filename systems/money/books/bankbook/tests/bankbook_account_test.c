#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/bankbook/tests/bankbook_bench.h"

static books_set_account main_bank(void) {
    return bench_account("main-bank", BENCH_EUR, bench_day("2026-01-01"));
}

static uint8_t put(const books_set_account *request) {
    return bench_put_account(request);
}

static uint8_t fresh_put(const books_set_account *request) {
    if (!bankbook_bench_open()) return BENCH_ODD;
    return put(request);
}

static void t_a_new_account_gets_the_next_id(ctest_t *test) {
    books_set_account first = main_bank();
    books_set_account second = bench_account("cards-wallet", BENCH_EUR, bench_day("2026-03-01"));
    second.kind = BOOKS_ACCOUNT_ACQUIRER_WALLET;
    second.iban_len = 0;
    memset(second.iban, 0, sizeof second.iban);
    CHECK_EQ_U64(test, fresh_put(&first), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, put(&second), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, bench_book()->n_accounts, 2);
    CHECK_EQ_U64(test, bankbook_account(bench_book(), 2)->account, 2);
    CHECK_EQ_U64(test, bankbook_account(bench_book(), 2)->kind, BOOKS_ACCOUNT_ACQUIRER_WALLET);
    CHECK_EQ_U64(test, bankbook_account(bench_book(), 1)->opened_day, bench_day("2026-01-01"));
}

static void t_the_label_and_the_closed_day_can_change(ctest_t *test) {
    books_set_account request = main_bank();
    CHECK_EQ_U64(test, fresh_put(&request), BENCH_ACCEPTED);
    request.account = 1;
    bench_label(&request, "old-bank");
    request.closed_day = bench_day("2026-12-31");
    CHECK_EQ_U64(test, put(&request), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, put(&request), BENCH_NOTHING);
    CHECK_EQ_U64(test, bankbook_account(bench_book(), 1)->closed_day, bench_day("2026-12-31"));
    CHECK_EQ_U64(test, bankbook_account_by_label(bench_book(), core_str_from_cstr("old-bank")), 1);
    CHECK_EQ_U64(test, bankbook_account_by_label(bench_book(), core_str_from_cstr("main-bank")), 0);
    CHECK_EQ_U64(test, bench_book()->n_accounts, 1);
}

static void t_a_change_names_only_the_given_fields(ctest_t *test) {
    books_set_account request = main_bank();
    books_set_account change = bankbook_bench_change(1, BOOKS_ACCOUNT_GIVEN_CLOSED);
    CHECK_EQ_U64(test, fresh_put(&request), BENCH_ACCEPTED);
    change.closed_day = bench_day("2026-11-30");
    bench_label(&change, "ignored-bank");
    change.opened_day = bench_day("2026-05-01");
    CHECK_EQ_U64(test, put(&change), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, bankbook_account(bench_book(), 1)->closed_day, bench_day("2026-11-30"));
    CHECK_EQ_U64(test, bankbook_account(bench_book(), 1)->opened_day, bench_day("2026-01-01"));
    CHECK_EQ_U64(test, bankbook_account_by_label(bench_book(), core_str_from_cstr("main-bank")), 1);
    change.given = BOOKS_ACCOUNT_GIVEN_CLOSED;
    change.closed_day = 0;
    CHECK_EQ_U64(test, put(&change), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, bankbook_account(bench_book(), 1)->closed_day, 0);
    change.given = 0;
    CHECK_EQ_U64(test, put(&change), BENCH_NOTHING);
}

static void t_kind_currency_and_iban_are_fixed(ctest_t *test) {
    books_set_account request = main_bank();
    books_set_account changed;
    CHECK_EQ_U64(test, fresh_put(&request), BENCH_ACCEPTED);
    request.account = 1;
    changed = request;
    changed.kind = BOOKS_ACCOUNT_OTHER;
    CHECK_EQ_U64(test, put(&changed), BOOKS_BANKBOOK_REJECT_FIXED);
    changed = request;
    changed.currency = BENCH_BGN;
    CHECK_EQ_U64(test, put(&changed), BOOKS_BANKBOOK_REJECT_FIXED);
    changed = request;
    changed.iban[5] = 'Z';
    CHECK_EQ_U64(test, put(&changed), BOOKS_BANKBOOK_REJECT_FIXED);
    changed = request;
    changed.iban_len = 0;
    memset(changed.iban, 0, sizeof changed.iban);
    CHECK_EQ_U64(test, put(&changed), BENCH_NOTHING);
    CHECK_EQ_U64(test, bankbook_account(bench_book(), 1)->iban_len, 24);
    CHECK_EQ_U64(test, bench_book()->n_rejected, 3);
}

static void t_a_closed_day_before_a_held_line_is_refused(ctest_t *test) {
    books_set_account request = main_bank();
    CHECK(test, bankbook_bench_open());
    CHECK(test, bench_october());
    request.account = 1;
    request.closed_day = bench_day("2026-10-15");
    CHECK_EQ_U64(test, put(&request), BOOKS_BANKBOOK_REJECT_HAS_LINES);
    CHECK_EQ_U64(test, bankbook_bench_answered().from_day, bench_day("2026-10-16"));
    request.closed_day = bench_day("2026-10-31");
    CHECK_EQ_U64(test, put(&request), BENCH_ACCEPTED);
    request.opened_day = bench_day("2026-10-02");
    CHECK_EQ_U64(test, put(&request), BOOKS_BANKBOOK_REJECT_HAS_LINES);
}

static void t_a_closed_day_before_a_held_statement_is_refused(ctest_t *test) {
    books_set_account request = main_bank();
    books_submit_statement empty = bench_statement(1, bench_day("2026-11-01"), bench_day("2026-11-30"), (bench_balance){122500, 122500});
    CHECK(test, bankbook_bench_open());
    CHECK(test, bench_october());
    CHECK_EQ_U64(test, bench_put_statement(&empty), BENCH_ACCEPTED);
    request.account = 1;
    request.closed_day = bench_day("2026-11-29");
    CHECK_EQ_U64(test, put(&request), BOOKS_BANKBOOK_REJECT_HAS_LINES);
    CHECK_EQ_U64(test, bankbook_bench_answered().from_day, bench_day("2026-11-30"));
    request.closed_day = bench_day("2026-11-30");
    CHECK_EQ_U64(test, put(&request), BENCH_ACCEPTED);
}

static uint8_t put_broken(void (*spoil)(books_set_account *)) {
    books_set_account request = main_bank();
    spoil(&request);
    return put(&request);
}

static void kind_five(books_set_account *request) {
    request->kind = 5;
}

static void no_currency(books_set_account *request) {
    request->currency = 0;
}

static void currency_too_big(books_set_account *request) {
    request->currency = 1000;
}

static void label_starts_with_a_digit(books_set_account *request) {
    request->label[0] = '1';
}

static void label_has_a_capital(books_set_account *request) {
    request->label[4] = 'B';
}

static void label_has_bytes_past_its_length(books_set_account *request) {
    request->label[12] = 'x';
}

static void label_is_empty(books_set_account *request) {
    request->label_len = 0;
}

static void iban_has_a_small_letter(books_set_account *request) {
    request->iban[3] = 'a';
}

static void iban_is_short(books_set_account *request) {
    request->iban_len = 14;
}

static void reserved_byte(books_set_account *request) {
    request->reserved = 1;
}

static void reserved_tail(books_set_account *request) {
    request->reserved2[1] = 1;
}

static void t_bad_fields_are_refused(ctest_t *test) {
    void (*const spoils[])(books_set_account *) = {
        kind_five,        no_currency,         currency_too_big, label_starts_with_a_digit,
        label_has_a_capital, label_has_bytes_past_its_length, label_is_empty, iban_has_a_small_letter,
        iban_is_short,
    };
    CHECK(test, bankbook_bench_open());
    for (size_t index = 0; index < sizeof spoils / sizeof spoils[0]; index++) {
        CHECK_EQ_U64(test, put_broken(spoils[index]), BOOKS_BANKBOOK_REJECT_BAD_FIELD);
    }
    CHECK_EQ_U64(test, bench_book()->n_accounts, 0);
    CHECK_EQ_U64(test, bench_book()->n_rejected, sizeof spoils / sizeof spoils[0]);
}

static void t_reserved_bytes_are_refused_by_the_wire_and_the_handler(ctest_t *test) {
    CHECK(test, bankbook_bench_open());
    CHECK_EQ_U64(test, put_broken(reserved_byte), BENCH_ODD);
    CHECK_EQ_U64(test, put_broken(reserved_tail), BENCH_ODD);
    CHECK(test, bankbook_bench_open_direct());
    CHECK_EQ_U64(test, put_broken(reserved_byte), BOOKS_BANKBOOK_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, put_broken(reserved_tail), BOOKS_BANKBOOK_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, bench_book()->n_accounts, 0);
}

static void t_bad_days_are_refused(ctest_t *test) {
    books_set_account request = main_bank();
    request.opened_day = BOOKS_DAY_MIN - 1;
    CHECK_EQ_U64(test, fresh_put(&request), BOOKS_BANKBOOK_REJECT_BAD_DATE);
    request = main_bank();
    request.closed_day = request.opened_day - 1;
    CHECK_EQ_U64(test, put(&request), BOOKS_BANKBOOK_REJECT_BAD_DATE);
    request.closed_day = BOOKS_DAY_MAX + 1;
    CHECK_EQ_U64(test, put(&request), BOOKS_BANKBOOK_REJECT_BAD_DATE);
    request.closed_day = request.opened_day;
    CHECK_EQ_U64(test, put(&request), BENCH_ACCEPTED);
}

static void check_unknown_account_refused(ctest_t *test) {
    books_bankbook_rejected rejected = bankbook_bench_rejected();
    books_answered answered = bankbook_bench_answered();
    CHECK_EQ_U64(test, rejected.subject, 3);
    CHECK_EQ_U64(test, rejected.request, BOOKS_REQUEST_SET_ACCOUNT);
    CHECK_EQ_U64(test, rejected.day, 0);
    CHECK_EQ_U64(test, answered.subject, 3);
    CHECK_EQ_U64(test, answered.added, 0);
}

static void t_an_unknown_account_and_a_taken_label_are_refused(ctest_t *test) {
    books_set_account request = main_bank();
    books_set_account other = bench_account("other-bank", BENCH_EUR, bench_day("2026-01-01"));
    CHECK_EQ_U64(test, fresh_put(&request), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, put(&request), BOOKS_BANKBOOK_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, put(&other), BENCH_ACCEPTED);
    other.account = 2;
    bench_label(&other, "main-bank");
    CHECK_EQ_U64(test, put(&other), BOOKS_BANKBOOK_REJECT_BAD_FIELD);
    request.account = 3;
    CHECK_EQ_U64(test, put(&request), BOOKS_BANKBOOK_REJECT_UNKNOWN);
    check_unknown_account_refused(test);
}

static void t_the_answer_names_the_call_and_the_account(ctest_t *test) {
    books_set_account request = main_bank();
    books_answered answered;
    request.call.ticket.conn = 77;
    request.call.starts = 123456;
    CHECK_EQ_U64(test, fresh_put(&request), BENCH_ACCEPTED);
    answered = bankbook_bench_answered();
    CHECK_EQ_U64(test, answered.call.ticket.conn, 77);
    CHECK_EQ_U64(test, answered.call.starts, 123456);
    CHECK_EQ_U64(test, answered.outcome, BOOKS_OUTCOME_DONE);
    CHECK_EQ_U64(test, answered.account, 1);
    CHECK_EQ_U64(test, answered.subject, 1);
    CHECK_EQ_U64(test, answered.added, 1);
    CHECK_EQ_U64(test, bankbook_bench_kind(0), BOOKS_BANKBOOK_ACCOUNT_SET);
    CHECK_EQ_U64(test, bankbook_bench_kind(1), BOOKS_ANSWERED_LINES);
    CHECK(test, bankbook_bench_caused_by_the_request());
}

CTEST_SUITE("bankbook_account",
    {"a_new_account_gets_the_next_id", t_a_new_account_gets_the_next_id},
    {"the_label_and_the_closed_day_can_change", t_the_label_and_the_closed_day_can_change},
    {"a_change_names_only_the_given_fields", t_a_change_names_only_the_given_fields},
    {"kind_currency_and_iban_are_fixed", t_kind_currency_and_iban_are_fixed},
    {"a_closed_day_before_a_held_line_is_refused", t_a_closed_day_before_a_held_line_is_refused},
    {"a_closed_day_before_a_held_statement_is_refused", t_a_closed_day_before_a_held_statement_is_refused},
    {"bad_fields_are_refused", t_bad_fields_are_refused},
    {"reserved_bytes_are_refused_by_the_wire_and_the_handler",
     t_reserved_bytes_are_refused_by_the_wire_and_the_handler},
    {"bad_days_are_refused", t_bad_days_are_refused},
    {"an_unknown_account_and_a_taken_label_are_refused", t_an_unknown_account_and_a_taken_label_are_refused},
    {"the_answer_names_the_call_and_the_account", t_the_answer_names_the_call_and_the_account})
