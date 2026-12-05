#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/view_card/tests/view_card_bench.h"

static bool two_nights(void) {
    return card_open() && card_sale(1, card_local("2026-11-20", 22, 0), 100) &&
           card_receipt(1, card_local("2026-11-20", 22, 1), 100, 0) && card_sale(2, card_local("2026-11-21", 22, 0), 100) &&
           card_receipt(2, card_local("2026-11-21", 22, 1), 100, 0);
}

static void t_stored_sums_of_the_largest_nights_saturate(ctest_t *test) {
    bank_answered_card answered = card_range("2026-11-20", "2026-11-21");
    bool is_error = true;
    const char *text;
    CHECK(test, two_nights());
    card_bank()->night[0].amount_cents = INT64_MAX;
    card_bank()->night[1].amount_cents = INT64_MAX;
    card_sales()->nights[0].card_cents = INT64_MIN;
    card_sales()->nights[1].card_cents = INT64_MIN;
    text = card_text(&answered, &is_error);
    CHECK_EQ_STR(test, card_line(text, 0),
                 "Card income 2026-11-20 to 2026-11-21: 2 nights with card money, Viva 92233720368547758.07 EUR, receipts "
                 "-92233720368547758.08 EUR, difference: Viva has 92233720368547758.07 EUR more than the receipts.");
    CHECK(test, strstr(card_line(text, 1), "| Viva +92233720368547758.07 EUR") != NULL);
}

static void t_a_stored_difference_of_the_widest_sign_is_written(ctest_t *test) {
    bank_answered_card answered = card_night("2026-11-20");
    bool is_error = true;
    const char *text;
    CHECK(test, two_nights());
    card_bank()->night[0].amount_cents = INT64_MIN;
    card_sales()->nights[0].card_cents = INT64_MAX;
    text = card_text(&answered, &is_error);
    CHECK(test, strstr(text, "Viva card: -92233720368547758.08 EUR in 1 payment.\n") != NULL);
    CHECK(test, strstr(text, "Receipts paid by card: 92233720368547758.07 EUR; tips") != NULL);
    CHECK(test, strstr(text, "Difference: the receipts have 92233720368547758.07 EUR more card money than Viva.\n") != NULL);
}

static void t_stored_counts_past_the_tables_are_read_as_the_tables(ctest_t *test) {
    bank_answered_card night = card_night("2026-11-20");
    bank_answered_card range = card_range("2026-11-20", "2026-11-21");
    bank_answered_card wallet = card_wallet_query(true, NULL, NULL);
    bool is_error = true;
    core_str_t text;
    CHECK(test, two_nights() && card_story_wallet());
    card_bank()->n_nights = UINT32_MAX;
    card_bank()->n_kept = UINT32_MAX;
    card_sales()->n_nights = UINT32_MAX;
    card_sales()->n_kept = UINT32_MAX;
    card_wallet()->n_wallets = UINT32_MAX;
    card_wallet()->n_payees = UINT32_MAX;
    card_wallet()->n_txns = UINT32_MAX;
    card_wallet()->txn_next = UINT32_MAX;
    CHECK(test, card_text(&night, &is_error) != NULL && card_rendered(&text, &is_error));
    CHECK(test, card_text(&range, &is_error) != NULL && card_rendered(&text, &is_error));
    CHECK(test, card_text(&wallet, &is_error) != NULL && card_rendered(&text, &is_error));
}

static void t_a_stored_time_outside_the_calendar_is_clamped(ctest_t *test) {
    bank_answered_card answered = card_wallet_query(false, NULL, NULL);
    bool is_error = true;
    const char *text;
    CHECK(test, card_open() && card_balance(100000000001u, 1, VIEW_CARD_CURRENCY_EUR, 1));
    CHECK(test, card_txn(1, card_local("2026-11-20", 9, 0), 100, "x"));
    CHECK(test, card_txn(2, card_local("2026-11-21", 9, 0), 100, "x"));
    card_wallet()->wallets[0].changed_utc = INT64_MAX;
    card_wallet()->txns[0].created_utc = INT64_MAX / 2;
    card_wallet()->txns[1].created_utc = INT64_MIN;
    text = card_text(&answered, &is_error);
    CHECK(test, strstr(text, "; as of 2199-12-31 ") != NULL);
    CHECK(test, strstr(text, "- 2199-12-31 ") != NULL);
}

static void t_a_stored_time_below_the_calendar_is_clamped(ctest_t *test) {
    bank_answered_card answered = card_wallet_query(false, NULL, NULL);
    bool is_error = true;
    const char *text;
    CHECK(test, card_open() && card_balance(100000000001u, 1, VIEW_CARD_CURRENCY_EUR, 1));
    CHECK(test, card_txn(1, card_local("2026-11-20", 9, 0), 100, "x"));
    card_wallet()->wallets[0].changed_utc = INT64_MIN;
    card_wallet()->txns[0].created_utc = 1;
    text = card_text(&answered, &is_error);
    CHECK(test, strstr(text, "; as of 1970-01-01 02:00.\n") != NULL);
    CHECK_EQ_STR(test, card_line(text, 3), "Wallet transactions 1970-01-01 to 2026-11-30: 1.");
    CHECK(test, strncmp(card_line(text, 4), "- 1970-01-01 02:00 +1.00 EUR", 28) == 0);
}

static void t_a_stored_sale_time_outside_the_calendar_is_clamped(ctest_t *test) {
    bank_answered_card answered = card_night("2026-11-20");
    bool is_error = true;
    CHECK(test, card_open() && card_sale(1, card_local("2026-11-20", 22, 0), 100));
    card_bank()->kept[0].ins_utc = INT64_MAX;
    CHECK(test, strstr(card_text(&answered, &is_error), "\n- 2199-12-31 ") != NULL);
    card_bank()->kept[0].ins_utc = INT64_MIN;
    CHECK(test, strstr(card_text(&answered, &is_error), "\n- 1970-01-01 02:00 1.00 EUR terminal ") != NULL);
}

static void t_stored_amounts_of_the_widest_range_are_written_whole(ctest_t *test) {
    bank_answered_card answered = card_wallet_query(false, NULL, NULL);
    bool is_error = true;
    const char *text;
    CHECK(test, card_open() && card_balance(100000000001u, 1, VIEW_CARD_CURRENCY_EUR, 1));
    CHECK(test, card_txn(1, card_local("2026-11-20", 9, 0), 100, "x"));
    card_wallet()->wallets[0].amount_cents = INT64_MIN;
    card_wallet()->wallets[0].available_cents = INT64_MAX;
    card_wallet()->wallets[0].overdraft_cents = INT64_MIN;
    card_wallet()->txns[0].amount_cents = INT64_MIN;
    card_wallet()->txns[0].balance_after_cents = INT64_MAX;
    text = card_text(&answered, &is_error);
    CHECK(test, strstr(text, "balance -92233720368547758.08 EUR, available 92233720368547758.07 EUR, overdraft -92233720368547758.08 EUR;") != NULL);
    CHECK(test, strstr(text, " -92233720368547758.08 EUR | balance after 92233720368547758.07 EUR | type") != NULL);
}

static void t_stored_text_lengths_past_their_fields_are_cut(ctest_t *test) {
    bank_answered_card answered = card_wallet_query(false, NULL, NULL);
    bool is_error = true;
    CHECK(test, card_story_wallet() && card_txn(1, card_local("2026-11-20", 9, 0), 100, "abcdefghijklmnopqrst"));
    card_wallet()->payees[0].iban_len = UINT8_MAX;
    card_wallet()->payees[0].name_len = UINT8_MAX;
    card_wallet()->payees[0].friendly_len = UINT8_MAX;
    card_wallet()->txns[0].text_len = UINT8_MAX;
    (void)card_text(&answered, &is_error);
    CHECK(test, card_has_bytes("| type 2/3 | abcdefghijklmnopqrst | id ", 39));
    CHECK(test, card_text_length() < 2000);
}

static void t_a_stored_currency_past_the_table_is_named_by_its_number(ctest_t *test) {
    bank_answered_card answered = card_wallet_query(false, NULL, NULL);
    bool is_error = true;
    CHECK(test, card_open() && card_balance(100000000001u, 1, VIEW_CARD_CURRENCY_EUR, 0));
    card_wallet()->wallets[0].currency = UINT16_MAX;
    CHECK(test, strstr(card_text(&answered, &is_error), "Wallet 100000000001 (currency 65535): balance 0.01, available 0.01;") != NULL);
}

CTEST_SUITE("view_card_stored",
            {"stored_sums_of_the_largest_nights_saturate", t_stored_sums_of_the_largest_nights_saturate},
            {"a_stored_difference_of_the_widest_sign_is_written", t_a_stored_difference_of_the_widest_sign_is_written},
            {"stored_counts_past_the_tables_are_read_as_the_tables", t_stored_counts_past_the_tables_are_read_as_the_tables},
            {"a_stored_time_outside_the_calendar_is_clamped", t_a_stored_time_outside_the_calendar_is_clamped},
            {"a_stored_time_below_the_calendar_is_clamped", t_a_stored_time_below_the_calendar_is_clamped},
            {"a_stored_sale_time_outside_the_calendar_is_clamped", t_a_stored_sale_time_outside_the_calendar_is_clamped},
            {"stored_amounts_of_the_widest_range_are_written_whole", t_stored_amounts_of_the_widest_range_are_written_whole},
            {"stored_text_lengths_past_their_fields_are_cut", t_stored_text_lengths_past_their_fields_are_cut},
            {"a_stored_currency_past_the_table_is_named_by_its_number", t_a_stored_currency_past_the_table_is_named_by_its_number})
