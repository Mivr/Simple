#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/view_lines/tests/view_lines_bench.h"

enum { KIND_CARD_SETTLEMENT = 1, KIND_FEE = 2, KIND_TRANSFER_IN = 3, KIND_OWN_TRANSFER = 5 };

static bool bank_line(uint16_t statement, const char *booked, int64_t cents, uint8_t kind) {
    lines_line_seed seed = {.statement = statement, .booked = booked, .amount_cents = cents, .seq = 1, .kind = kind};
    return lines_line(&seed) != 0u;
}

static bool cash(lines_entry_seed seed) {
    return lines_entry(&seed) != 0u;
}

static bool small_cash(void) {
    lines_entry_seed shop = {.night = "2026-11-05", .direction = LEDGER_SHARED_OUT, .amount_cents = 1500,
                                .category = LEDGER_SHARED_CATEGORY_OPERATIONS, .counterparty = "Shop"};
    lines_entry_seed till = {.night = "2026-11-06", .direction = LEDGER_SHARED_IN, .amount_cents = 2500,
                                .category = LEDGER_SHARED_CATEGORY_OPERATIONS, .counterparty = NULL};
    lines_entry_seed kiosk = {.night = "2026-11-07", .direction = LEDGER_SHARED_OUT, .amount_cents = 900,
                                .category = LEDGER_SHARED_CATEGORY_SUPPLIES, .counterparty = "Kiosk"};
    if (!cash(shop) || !cash(till) || !cash(kiosk)) return false;
    lines_ledger()->entries[2].flags = LEDGER_SHARED_FLAG_VOIDED;
    return true;
}

static bool small_accounts(void) {
    lines_account_seed main_account = {.label = "bank-main", .kind = BOOKS_ACCOUNT_BANK, .currency = LINES_EUR,
                                       .opened = "2025-01-01"};
    lines_account_seed wallet = {.label = "wallet-eur", .kind = BOOKS_ACCOUNT_ACQUIRER_WALLET, .currency = LINES_EUR,
                                 .opened = "2025-01-01"};
    lines_account_seed leva = {.label = "bank-leva", .kind = BOOKS_ACCOUNT_BANK, .currency = LINES_BGN,
                               .opened = "2025-01-01"};
    return lines_account(&main_account) == 1 && lines_account(&wallet) == 2 && lines_account(&leva) == 3;
}

static bool small_statements(void) {
    lines_statement_seed november = {.account = 1, .from = "2026-11-01", .until = "2026-11-30"};
    lines_statement_seed wallet_november = {.account = 2, .from = "2026-11-01", .until = "2026-11-30"};
    return lines_statement(&november) == 1 && lines_statement(&wallet_november) == 2;
}

static bool small_lines(void) {
    return bank_line(1, "2026-11-03", -2000, KIND_FEE) && bank_line(1, "2026-11-04", 3000, KIND_TRANSFER_IN) &&
           bank_line(2, "2026-11-05", -1000, KIND_FEE) && bank_line(1, "2026-10-20", -700, KIND_FEE);
}

static bool small_books(void) {
    uint32_t first[1] = {1};
    uint32_t fourth[1] = {4};
    if (!lines_open() || !small_accounts() || !small_statements()) return false;
    if (!small_lines() || !small_cash()) return false;
    return lines_match(first, 1, true) == 1 && lines_match(fourth, 1, true) == 2;
}

static books_answered window(uint8_t source, uint8_t status, const char *from, const char *until) {
    return lines_listing(source, status, from, until);
}

static books_answered november_of(uint8_t source, uint8_t status) {
    books_answered answered = window(source, status, "2026-11-01", "2026-11-30");
    answered.month_day = lines_day("2026-11-01");
    answered.month_given = 1;
    return answered;
}

static void t_bank_lines_of_a_month_with_every_status(ctest_t *test) {
    books_answered answered = november_of(BOOKS_FROM_BANK, BOOKS_STATUS_ALL);
    CHECK(test, small_books());
    CHECK_EQ_STR(test, lines_says(&answered),
                 "Bank lines 2026-11: 3 lines, in 30.00 EUR, out -30.00 EUR; unmatched 2, 40.00 EUR.\n"
                 "Line 1 | 2026-11-03 | bank-main | -20.00 EUR | fee | matched (match 1)\n"
                 "Line 2 | 2026-11-04 | bank-main | 30.00 EUR | transfer_in | unmatched\n"
                 "Line 3 | 2026-11-05 | wallet-eur | -10.00 EUR | fee | unmatched\n");
}

static void t_bank_lines_of_an_account_with_a_status(ctest_t *test) {
    books_answered answered = november_of(BOOKS_FROM_BANK, BOOKS_STATUS_MATCHED);
    CHECK(test, small_books());
    answered.account = 1;
    CHECK_EQ_STR(test, lines_says(&answered),
                 "Bank lines 2026-11 of bank-main: 2 lines, in 30.00 EUR, out -20.00 EUR; unmatched 1, 30.00 EUR.\n"
                 "Line 1 | 2026-11-03 | bank-main | -20.00 EUR | fee | matched (match 1)\n");
    answered = november_of(BOOKS_FROM_BANK, BOOKS_STATUS_UNMATCHED);
    answered.account = 3;
    CHECK_EQ_STR(test, lines_says(&answered),
                 "Bank lines 2026-11 of bank-leva: 0 lines, in 0.00 EUR, out 0.00 EUR; unmatched 0, 0.00 EUR.\n"
                 "No unmatched lines.\n");
}

static void t_a_range_of_days_with_an_offset(ctest_t *test) {
    books_answered answered = window(BOOKS_FROM_BANK, BOOKS_STATUS_UNMATCHED, "2026-10-15", "2026-11-04");
    CHECK(test, small_books());
    answered.offset = 1;
    CHECK_EQ_STR(test, lines_says(&answered),
                 "Bank lines 2026-10-15 to 2026-11-04: 3 lines, in 30.00 EUR, out -27.00 EUR; unmatched 1, 30.00 EUR.\n"
                 "No unmatched lines.\n");
    answered.offset = 0;
    answered.status = BOOKS_STATUS_MATCHED;
    CHECK_EQ_STR(test, lines_row(lines_says(&answered), 1),
                 "Line 4 | 2026-10-20 | bank-main | -7.00 EUR | fee | matched (match 2)");
}

static void t_cash_entries_with_voided_ones_counted_as_matched(ctest_t *test) {
    books_answered answered = november_of(BOOKS_FROM_CASH, BOOKS_STATUS_ALL);
    CHECK(test, small_books());
    CHECK_EQ_STR(test, lines_says(&answered),
                 "Cash entries 2026-11: 2 entries, in 25.00 EUR, out -15.00 EUR; unexplained 2, 40.00 EUR.\n"
                 "Cash 1 | night 2026-11-05 | out 15.00 EUR | operations | Shop | unmatched\n"
                 "Cash 2 | night 2026-11-06 | in 25.00 EUR | operations | (none) | unmatched\n"
                 "Cash 3 | night 2026-11-07 | out 9.00 EUR | supplies | Kiosk | voided\n");
    answered.status = BOOKS_STATUS_MATCHED;
    CHECK_EQ_STR(test, lines_row(lines_says(&answered), 1), "Cash 3 | night 2026-11-07 | out 9.00 EUR | supplies | Kiosk | voided");
    answered.status = BOOKS_STATUS_UNMATCHED;
    answered.offset = 5;
    CHECK_EQ_STR(test, lines_row(lines_says(&answered), 1), "No unmatched entries.");
}

static void t_a_matched_cash_entry_shows_its_match(ctest_t *test) {
    books_answered answered = november_of(BOOKS_FROM_CASH, BOOKS_STATUS_MATCHED);
    CHECK(test, small_books());
    CHECK(test, lines_match_cash(1, true) == 3);
    CHECK_EQ_STR(test, lines_row(lines_says(&answered), 1),
                 "Cash 1 | night 2026-11-05 | out 15.00 EUR | operations | Shop | matched (match 3)");
}

static void t_a_part_matched_line_shows_what_is_left(ctest_t *test) {
    books_answered answered = november_of(BOOKS_FROM_BANK, BOOKS_STATUS_UNMATCHED);
    uint32_t second[1] = {2};
    CHECK(test, small_books());
    CHECK(test, lines_match(second, 1, false) == 3);
    CHECK_EQ_STR(test, lines_row(lines_says(&answered), 1),
                 "Line 2 | 2026-11-04 | bank-main | 30.00 EUR | transfer_in | in unbalanced match 3");
    lines_matches()->matches[2].flags = RECON_MATCH_BALANCED;
    lines_matches()->line_unbalanced[1] = 0;
    lines_matches()->line_allocated[1] = 1000;
    CHECK_EQ_STR(test, lines_row(lines_says(&answered), 1),
                 "Line 2 | 2026-11-04 | bank-main | 30.00 EUR | transfer_in | partly matched 10.00 of 30.00 EUR (match 3)");
}

static void t_a_voided_line_names_its_reason(ctest_t *test) {
    books_answered answered = november_of(BOOKS_FROM_BANK, BOOKS_STATUS_MATCHED);
    CHECK(test, small_books());
    lines_book()->lines[1].line.void_reason = 3;
    CHECK_EQ_STR(test, lines_row(lines_says(&answered), 2), "Line 2 | 2026-11-04 | bank-main | 30.00 EUR | transfer_in | voided (other)");
    lines_book()->lines[1].line.void_reason = 9;
    CHECK_EQ_STR(test, lines_row(lines_says(&answered), 2), "Line 2 | 2026-11-04 | bank-main | 30.00 EUR | transfer_in | voided (reason 9)");
}

static void t_a_nightly_sum_and_its_texts_are_shown(ctest_t *test) {
    books_answered answered = november_of(BOOKS_FROM_BANK, BOOKS_STATUS_UNMATCHED);
    lines_line_seed seed = {.statement = 2, .booked = "2026-11-08", .amount_cents = 120000, .seq = 2, .kind = KIND_CARD_SETTLEMENT,
                            .name = "Example Venue", .reference = "Payout 7", .party_account = "BG80BNBG96611020345678"};
    CHECK(test, small_books() && lines_line(&seed) == 5);
    lines_book()->lines[4].line.flags = BOOKS_LINE_AGGREGATE;
    lines_book()->lines[4].line.rows = 12;
    lines_book()->lines[4].line.value_day = lines_day("2026-11-07");
    CHECK_EQ_STR(test, lines_row(lines_says(&answered), 3),
                 "Line 5 | 2026-11-08 | wallet-eur | 1200.00 EUR | card_settlement | Example Venue | Payout 7 | "
                 "BG80BNBG96611020345678 | unmatched | sum of 12 rows | night 2026-11-07");
}

static void t_the_lines_come_in_date_order(ctest_t *test) {
    books_answered answered = november_of(BOOKS_FROM_BANK, BOOKS_STATUS_ALL);
    CHECK(test, small_books() && bank_line(1, "2026-11-01", 100, KIND_FEE) && bank_line(2, "2026-11-04", 100, KIND_FEE));
    CHECK_EQ_STR(test, lines_row(lines_says(&answered), 1), "Line 5 | 2026-11-01 | bank-main | 1.00 EUR | fee | unmatched");
    CHECK_EQ_STR(test, lines_row(lines_says(&answered), 3), "Line 2 | 2026-11-04 | bank-main | 30.00 EUR | transfer_in | unmatched");
    CHECK_EQ_STR(test, lines_row(lines_says(&answered), 4), "Line 6 | 2026-11-04 | wallet-eur | 1.00 EUR | fee | unmatched");
    CHECK_EQ_STR(test, lines_row(lines_says(&answered), 5), "Line 3 | 2026-11-05 | wallet-eur | -10.00 EUR | fee | unmatched");
}

static void t_two_transfers_that_cancel_are_not_in_transit(ctest_t *test) {
    books_answered answered = november_of(BOOKS_FROM_BANK, BOOKS_STATUS_MATCHED);
    int32_t month = lines_day("2026-11-01");
    CHECK(test, small_books() && bank_line(1, "2026-11-10", -5000, KIND_OWN_TRANSFER) && bank_line(2, "2026-11-11", 5000, KIND_OWN_TRANSFER));
    CHECK(test, lines_transfer(5, 5000, month) == 3);
    CHECK_EQ_STR(test, lines_row(lines_says(&answered), 2), "Line 5 | 2026-11-10 | bank-main | -50.00 EUR | own_transfer | in transit (match 3)");
    CHECK(test, lines_transfer(6, -5000, month) == 4);
    CHECK_EQ_STR(test, lines_row(lines_says(&answered), 2), "Line 5 | 2026-11-10 | bank-main | -50.00 EUR | own_transfer | matched (match 3)");
}

CTEST_SUITE("view_lines_lines",
            {"bank_lines_of_a_month_with_every_status", t_bank_lines_of_a_month_with_every_status},
            {"bank_lines_of_an_account_with_a_status", t_bank_lines_of_an_account_with_a_status},
            {"a_range_of_days_with_an_offset", t_a_range_of_days_with_an_offset},
            {"cash_entries_with_voided_ones_counted_as_matched", t_cash_entries_with_voided_ones_counted_as_matched},
            {"a_matched_cash_entry_shows_its_match", t_a_matched_cash_entry_shows_its_match},
            {"a_part_matched_line_shows_what_is_left", t_a_part_matched_line_shows_what_is_left},
            {"a_voided_line_names_its_reason", t_a_voided_line_names_its_reason},
            {"a_nightly_sum_and_its_texts_are_shown", t_a_nightly_sum_and_its_texts_are_shown},
            {"the_lines_come_in_date_order", t_the_lines_come_in_date_order},
            {"two_transfers_that_cancel_are_not_in_transit", t_two_transfers_that_cancel_are_not_in_transit})
