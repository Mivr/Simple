#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/view_card/tests/view_card_bench.h"

static const char wallet_example[] =
    "Viva wallet: 2 wallets, 2 saved beneficiaries.\n"
    "Wallet 100000000001 (primary, EUR): balance 4210.35 EUR, available 4210.35 EUR; as of 2026-11-30 14:05.\n"
    "Wallet 100000000002 (currency 975): balance 0.00, available 0.00; as of 2026-11-30 14:05.\n"
    "Saved beneficiaries:\n"
    "- beneficiary_id 3b1f0c2e-8a47-4d55-b0c1-2e3f4a5b6c7d | Ice supplier | Example Ice Ltd | IBAN "
    "BG95EXMP12341012345678\n"
    "- beneficiary_id 9d2e4f60-1a2b-4c3d-8e9f-0a1b2c3d4e5f | Sound rental | Example Audio Ltd | IBAN "
    "BG73TEST56781098765432\n"
    "Wallet transactions: not available yet (Viva has not issued the credentials to read them).\n";

static bool starts_with(const char *text, const char *prefix) {
    return strncmp(text, prefix, strlen(prefix)) == 0;
}

static bool example_story(void) {
    if (!card_open() || !card_balance(100000000001u, 421035, VIEW_CARD_CURRENCY_EUR, 1)) return false;
    if (!card_balance(100000000002u, 0, 975, 0)) return false;
    return card_payee(card_ice_id, card_ice_iban, "Ice supplier", "Example Ice Ltd") &&
           card_payee(card_sound_id, card_sound_iban, "Sound rental", "Example Audio Ltd");
}

static void t_nothing_read_says_so(ctest_t *test) {
    bank_answered_card answered = card_wallet_query(false, NULL, NULL);
    CHECK(test, card_open());
    CHECK(test, card_says(&answered, "Viva wallet: not read from Viva yet; see get_sync_status.\n"));
}

static void t_the_wallet_example_is_exact(ctest_t *test) {
    bank_answered_card answered = card_wallet_query(false, NULL, NULL);
    CHECK(test, example_story());
    CHECK(test, card_says(&answered, wallet_example));
}

static void t_archived_beneficiaries_only_when_asked_and_gone_never(ctest_t *test) {
    bank_answered_card plain = card_wallet_query(false, NULL, NULL);
    bank_answered_card archived = card_wallet_query(true, NULL, NULL);
    bool is_error = true;
    const char *text;
    CHECK(test, card_story_wallet());
    CHECK(test, card_says(&plain,
                          "Viva wallet: 1 wallet, 1 saved beneficiary.\n"
                          "Wallet 100000000001 (EUR): balance -12.50 EUR, available 487.50 EUR, overdraft 500.00 EUR; as of "
                          "2026-11-30 14:05.\n"
                          "Saved beneficiaries:\n"
                          "- beneficiary_id 3b1f0c2e-8a47-4d55-b0c1-2e3f4a5b6c7d | Ice supplier | Example Ice Ltd | IBAN "
                          "BG95EXMP12341012345678\n"
                          "Wallet transactions: not available yet (Viva has not issued the credentials to read them).\n"));
    text = card_text(&archived, &is_error);
    CHECK_EQ_STR(test, card_line(text, 0), "Viva wallet: 1 wallet, 2 saved beneficiaries.");
    CHECK_EQ_STR(test, card_line(text, 4),
                 "- beneficiary_id 9d2e4f60-1a2b-4c3d-8e9f-0a1b2c3d4e5f | Sound rental | Example Audio Ltd | IBAN "
                 "BG73TEST56781098765432 | archived");
    CHECK(test, strstr(text, "Bar stools") == NULL);
}

static void t_a_book_with_no_saved_beneficiary_says_none(ctest_t *test) {
    bank_answered_card answered = card_wallet_query(false, NULL, NULL);
    CHECK(test, card_open());
    CHECK(test, card_balance(100000000001u, 5, VIEW_CARD_CURRENCY_EUR, 0));
    CHECK(test, card_says(&answered,
                          "Viva wallet: 1 wallet, 0 saved beneficiaries.\n"
                          "Wallet 100000000001 (EUR): balance 0.05 EUR, available 0.05 EUR; as of 2026-11-30 14:05.\n"
                          "Saved beneficiaries: none.\n"
                          "Wallet transactions: not available yet (Viva has not issued the credentials to read them).\n"));
}

static void t_a_book_of_beneficiaries_only_shows_dashes_for_missing_names(ctest_t *test) {
    bank_answered_card answered = card_wallet_query(false, NULL, NULL);
    CHECK(test, card_open());
    CHECK(test, card_payee(card_ice_id, card_ice_iban, "", ""));
    CHECK(test, card_says(&answered,
                          "Viva wallet: 0 wallets, 1 saved beneficiary.\n"
                          "Saved beneficiaries:\n"
                          "- beneficiary_id 3b1f0c2e-8a47-4d55-b0c1-2e3f4a5b6c7d | - | - | IBAN BG95EXMP12341012345678\n"
                          "Wallet transactions: not available yet (Viva has not issued the credentials to read them).\n"));
}

static void t_a_name_equal_to_the_friendly_name_is_shown_once(ctest_t *test) {
    bank_answered_card answered = card_wallet_query(false, NULL, NULL);
    bool is_error = true;
    const char *text;
    CHECK(test, card_open());
    CHECK(test, card_payee(card_ice_id, card_ice_iban, "Example Ice Ltd", "Example Ice Ltd"));
    text = card_text(&answered, &is_error);
    CHECK_EQ_STR(test, card_line(text, 1), "Saved beneficiaries:");
    CHECK_EQ_STR(test, card_line(text, 2),
                 "- beneficiary_id 3b1f0c2e-8a47-4d55-b0c1-2e3f4a5b6c7d | Example Ice Ltd | Example Ice Ltd | IBAN "
                 "BG95EXMP12341012345678");
}

static bool three_transactions(void) {
    return card_txn(1, card_local("2026-11-20", 9, 0), 250000, "Payout") &&
           card_txn(2, card_local("2026-11-25", 23, 30), -1250, "") &&
           card_txn(3, card_local("2026-11-29", 10, 0), -1250, "Card fees");
}

static void t_wallet_transactions_are_listed_newest_first_by_local_day(ctest_t *test) {
    bank_answered_card answered = card_wallet_query(false, NULL, NULL);
    bool is_error = true;
    const char *text;
    CHECK(test, card_story_wallet() && three_transactions());
    text = card_text(&answered, &is_error);
    CHECK_EQ_STR(test, card_line(text, 4), "Wallet transactions 2026-11-20 to 2026-11-30: 3.");
    CHECK(test, starts_with(card_line(text, 5), "- 2026-11-29 10:00 -12.50 EUR | balance after 1000.00 EUR | type 2/3 | Card fees | id "));
    CHECK(test, starts_with(card_line(text, 6), "- 2026-11-25 23:30 -12.50 EUR | balance after 1000.00 EUR | type 2/3 | - | id "));
    CHECK(test, starts_with(card_line(text, 7), "- 2026-11-20 09:00 +2500.00 EUR | "));
}

static void t_dates_choose_the_days_of_the_transactions(ctest_t *test) {
    bank_answered_card one_day = card_wallet_query(false, "2026-11-25", "2026-11-25");
    bank_answered_card from_21 = card_wallet_query(false, "2026-11-21", NULL);
    bank_answered_card until_24 = card_wallet_query(false, NULL, "2026-11-24");
    bool is_error = true;
    CHECK(test, card_story_wallet() && three_transactions());
    CHECK_EQ_STR(test, card_line(card_text(&one_day, &is_error), 4), "Wallet transactions 2026-11-25 to 2026-11-25: 1.");
    CHECK_EQ_STR(test, card_line(card_text(&from_21, &is_error), 4), "Wallet transactions 2026-11-21 to 2026-11-30: 2.");
    CHECK_EQ_STR(test, card_line(card_text(&until_24, &is_error), 4), "Wallet transactions 2026-11-20 to 2026-11-24: 1.");
}

static void t_no_transaction_in_the_dates_names_the_last_day(ctest_t *test) {
    bank_answered_card answered = card_wallet_query(false, NULL, "2026-11-10");
    bool is_error = true;
    CHECK(test, card_story_wallet() && three_transactions());
    CHECK_EQ_STR(test, card_line(card_text(&answered, &is_error), 4), "Wallet transactions 2026-11-10 to 2026-11-10: 0.");
}

static void t_money_of_another_currency_has_no_unit(ctest_t *test) {
    bank_answered_card answered = card_wallet_query(false, NULL, NULL);
    bank_wallet_txn txn;
    bool is_error = true;
    CHECK(test, card_open() && card_balance(100000000002u, 700, 975, 0));
    memset(&txn, 0, sizeof txn);
    txn.txn_id[0] = 9;
    txn.created_utc = card_local("2026-11-29", 10, 0);
    txn.amount_cents = -50;
    txn.balance_after_cents = 650;
    txn.wallet = 100000000002u;
    CHECK(test, card_put_txn(&txn));
    CHECK_EQ_STR(test, card_line(card_text(&answered, &is_error), 4),
                 "- 2026-11-29 10:00 -0.50 | balance after 6.50 | type 0/0 | - | id 09000000-0000-0000-0000-000000000000");
}

CTEST_SUITE("view_card_wallet",
            {"nothing_read_says_so", t_nothing_read_says_so},
            {"the_wallet_example_is_exact", t_the_wallet_example_is_exact},
            {"archived_beneficiaries_only_when_asked_and_gone_never", t_archived_beneficiaries_only_when_asked_and_gone_never},
            {"a_book_with_no_saved_beneficiary_says_none", t_a_book_with_no_saved_beneficiary_says_none},
            {"a_name_equal_to_the_friendly_name_is_shown_once", t_a_name_equal_to_the_friendly_name_is_shown_once},
            {"a_book_of_beneficiaries_only_shows_dashes_for_missing_names", t_a_book_of_beneficiaries_only_shows_dashes_for_missing_names},
            {"wallet_transactions_are_listed_newest_first_by_local_day", t_wallet_transactions_are_listed_newest_first_by_local_day},
            {"dates_choose_the_days_of_the_transactions", t_dates_choose_the_days_of_the_transactions},
            {"no_transaction_in_the_dates_names_the_last_day", t_no_transaction_in_the_dates_names_the_last_day},
            {"money_of_another_currency_has_no_unit", t_money_of_another_currency_has_no_unit})
