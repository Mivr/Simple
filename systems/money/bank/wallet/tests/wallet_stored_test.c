#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/wallet/tests/wallet_bench.h"

static wallet_book before;

static void fill_payees(wallet_book *image, unsigned count) {
    for (unsigned number = 1; number <= count; number++) {
        bank_wallet_beneficiary beneficiary = bench_beneficiary(number, 0, bench_iban(number));
        memcpy(image->payees[number - 1u].account, beneficiary.account, BANK_ID_BYTES);
        memcpy(image->payees[number - 1u].iban, beneficiary.iban, BANK_IBAN_MAX);
        image->payees[number - 1u].iban_len = beneficiary.iban_len;
        image->payees[number - 1u].currency = beneficiary.currency;
    }
}

static void t_put_balance_on_a_stored_count_past_the_limit_is_refused_full(ctest_t *test) {
    bank_wallet_balance balance = bench_balance(BENCH_WALLET_EUR, 1, BENCH_EUR, 0);
    CHECK(test, wallet_bench_open());
    wallet_bench_image()->n_wallets = UINT32_MAX;
    CHECK(test, wallet_bench_preset());
    CHECK_EQ_U64(test, bench_put_balance(&balance), 1);
    CHECK(test, wallet_bench_only_rejected(BANK_WALLET_COMMAND_PUT_BALANCE, BANK_WALLET_REJECT_FULL));
    wallet_bench_image()->n_wallets = WALLET_WALLETS_CAP;
    CHECK(test, wallet_bench_preset());
    CHECK_EQ_U64(test, bench_put_balance(&balance), 1);
    CHECK(test, wallet_bench_only_rejected(BANK_WALLET_COMMAND_PUT_BALANCE, BANK_WALLET_REJECT_FULL));
}

static void t_put_beneficiary_on_a_stored_count_past_the_limit_is_refused_full(ctest_t *test) {
    bank_wallet_beneficiary beneficiary = bench_beneficiary(9, 0, bench_iban(1));
    CHECK(test, wallet_bench_open());
    wallet_bench_image()->n_payees = UINT32_MAX;
    CHECK(test, wallet_bench_preset());
    CHECK_EQ_U64(test, bench_put_beneficiary(&beneficiary), 1);
    CHECK(test, wallet_bench_only_rejected(BANK_WALLET_COMMAND_PUT_BENEFICIARY, BANK_WALLET_REJECT_FULL));
    CHECK_EQ_U64(test, bench_put_beneficiary(&beneficiary), 1);
    CHECK_EQ_U64(test, wallet_bench_book()->n_rejected, 2);
}

static void t_stored_fold_outside_the_array_changes_nothing_in_a_full_state(ctest_t *test) {
    bank_wallet_beneficiary beneficiary = bench_beneficiary(900, 0, bench_iban(1));
    bank_wallet_balance balance = bench_balance(5, 1, BENCH_EUR, 0);
    bank_wallet_name name = bench_name(900, BANK_NAME_FRIENDLY, "Nobody");
    CHECK(test, wallet_bench_open());
    fill_payees(wallet_bench_image(), WALLET_PAYEES_CAP);
    wallet_bench_image()->n_payees = WALLET_PAYEES_CAP;
    wallet_bench_image()->n_wallets = WALLET_WALLETS_CAP;
    CHECK(test, wallet_bench_preset());
    memcpy(&before, wallet_bench_book(), sizeof before);
    CHECK(test, bench_seed_beneficiary(&beneficiary));
    CHECK(test, bench_seed_balance(&balance));
    CHECK(test, bench_seed_name(&name));
    before.n_rejected = 3;
    CHECK_EQ_MEM(test, wallet_bench_book(), sizeof before, &before, sizeof before);
}

static void t_a_stored_ring_position_past_the_ring_writes_slot_zero(ctest_t *test) {
    bank_wallet_txn txn = bench_txn(1, BENCH_TIME, 5);
    CHECK(test, wallet_bench_open());
    wallet_bench_image()->txn_next = UINT32_MAX;
    wallet_bench_image()->n_txns = UINT32_MAX;
    CHECK(test, wallet_bench_preset());
    CHECK_EQ_U64(test, wallet_txn_count(wallet_bench_book()), WALLET_TXNS_CAP);
    CHECK_EQ_U64(test, bench_put_txn(&txn), 1);
    CHECK_EQ_MEM(test, &wallet_bench_book()->txns[0], sizeof txn, &txn, sizeof txn);
    CHECK_EQ_U64(test, wallet_bench_book()->txn_next, 1);
    CHECK_EQ_U64(test, wallet_bench_book()->n_txns, WALLET_TXNS_CAP);
}

static void t_stored_counts_past_the_arrays_are_read_as_the_arrays(ctest_t *test) {
    static const bank_wallet_balance *listed[WALLET_WALLETS_CAP + 4];
    static const wallet_payee *payees[WALLET_PAYEES_CAP + 4];
    static const bank_wallet_txn *txns[8];
    wallet_range range = {INT64_MIN, INT64_MAX};
    CHECK(test, wallet_bench_open());
    wallet_bench_image()->n_wallets = UINT32_MAX;
    wallet_bench_image()->n_payees = UINT32_MAX;
    wallet_bench_image()->n_txns = UINT32_MAX;
    CHECK(test, wallet_bench_preset());
    CHECK_EQ_U64(test, wallet_balances(wallet_bench_book(), listed, WALLET_WALLETS_CAP + 4), WALLET_WALLETS_CAP);
    CHECK_EQ_U64(test, wallet_payees(wallet_bench_book(), true, payees, WALLET_PAYEES_CAP + 4), WALLET_PAYEES_CAP);
    CHECK_EQ_U64(test, wallet_txns_between(wallet_bench_book(), &range, txns, 8), 8);
    CHECK(test, wallet_primary(wallet_bench_book(), BENCH_EUR) == NULL);
}

static void t_extreme_amounts_and_times_are_compared_not_computed(ctest_t *test) {
    bank_wallet_balance balance = bench_balance(BENCH_WALLET_EUR, INT64_MIN, BENCH_EUR, 0);
    bank_wallet_txn txn = bench_txn(1, INT64_MAX, 0);
    bank_wallet_txn top = bench_txn(2, INT64_MAX, BANK_BALANCE_MAX_CENTS);
    CHECK(test, wallet_bench_open());
    txn.amount_cents = INT64_MAX;
    top.balance_after_cents = 0;
    CHECK_EQ_U64(test, bench_put_balance(&balance), 1);
    CHECK(test, wallet_bench_only_rejected(BANK_WALLET_COMMAND_PUT_BALANCE, BANK_WALLET_REJECT_BAD_AMOUNT));
    balance.amount_cents = 0;
    balance.available_cents = 0;
    balance.changed_utc = INT64_MAX;
    CHECK_EQ_U64(test, bench_put_balance(&balance), 1);
    CHECK(test, wallet_bench_only_kind(BANK_WALLET_BALANCE_SET));
    CHECK_EQ_U64(test, bench_put_txn(&txn), 1);
    CHECK(test, wallet_bench_only_rejected(BANK_WALLET_COMMAND_PUT_TXN, BANK_WALLET_REJECT_BAD_AMOUNT));
    CHECK_EQ_U64(test, bench_put_txn(&top), 1);
    CHECK_EQ_I64(test, wallet_newest_txn_utc(wallet_bench_book()), INT64_MAX);
}

static void t_a_stored_newest_time_at_the_top_is_kept(ctest_t *test) {
    bank_wallet_txn txn = bench_txn(1, BENCH_TIME, 5);
    CHECK(test, wallet_bench_open());
    wallet_bench_image()->newest_txn_utc = INT64_MAX;
    CHECK(test, wallet_bench_preset());
    CHECK_EQ_U64(test, bench_put_txn(&txn), 1);
    CHECK_EQ_I64(test, wallet_newest_txn_utc(wallet_bench_book()), INT64_MAX);
    wallet_bench_image()->newest_txn_utc = INT64_MIN;
    CHECK(test, wallet_bench_preset());
    CHECK(test, bench_seed_txn(&txn));
    CHECK_EQ_I64(test, wallet_newest_txn_utc(wallet_bench_book()), BENCH_TIME);
}

static void t_stored_text_lengths_past_the_fields_are_read_as_the_fields(ctest_t *test) {
    bank_wallet_name name = bench_name(1, BANK_NAME_FRIENDLY, "Sound rental");
    CHECK(test, wallet_bench_open());
    fill_payees(wallet_bench_image(), 1);
    wallet_bench_image()->payees[0].name_len = UINT8_MAX;
    wallet_bench_image()->payees[0].friendly_len = UINT8_MAX;
    wallet_bench_image()->payees[0].iban_len = UINT8_MAX;
    wallet_bench_image()->n_payees = 1;
    CHECK(test, wallet_bench_preset());
    CHECK_EQ_U64(test, wallet_payee_name(bench_payee(1)).len, BANK_NAME_MAX);
    CHECK_EQ_U64(test, wallet_payee_friendly(bench_payee(1)).len, BANK_NAME_MAX);
    CHECK_EQ_U64(test, wallet_payee_iban(bench_payee(1)).len, BANK_IBAN_MAX);
    CHECK_EQ_U64(test, bench_put_name_of(&name), 1);
    CHECK(test, wallet_payee_by_iban(wallet_bench_book(), core_str_from_cstr(bench_iban(1))) == NULL);
}

CTEST_SUITE("wallet_stored",
    {"put_balance_on_a_stored_count_past_the_limit_is_refused_full",
     t_put_balance_on_a_stored_count_past_the_limit_is_refused_full},
    {"put_beneficiary_on_a_stored_count_past_the_limit_is_refused_full",
     t_put_beneficiary_on_a_stored_count_past_the_limit_is_refused_full},
    {"stored_fold_outside_the_array_changes_nothing_in_a_full_state",
     t_stored_fold_outside_the_array_changes_nothing_in_a_full_state},
    {"a_stored_ring_position_past_the_ring_writes_slot_zero", t_a_stored_ring_position_past_the_ring_writes_slot_zero},
    {"stored_counts_past_the_arrays_are_read_as_the_arrays", t_stored_counts_past_the_arrays_are_read_as_the_arrays},
    {"extreme_amounts_and_times_are_compared_not_computed", t_extreme_amounts_and_times_are_compared_not_computed},
    {"a_stored_newest_time_at_the_top_is_kept", t_a_stored_newest_time_at_the_top_is_kept},
    {"stored_text_lengths_past_the_fields_are_read_as_the_fields",
     t_stored_text_lengths_past_the_fields_are_read_as_the_fields})
