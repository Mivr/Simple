#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/wallet/tests/wallet_bench.h"

static wallet_book once;
static wallet_book empty;

static bool twice_is_once(uint16_t kind, const void *payload, uint32_t bytes) {
    if (!wallet_bench_fold_stored(kind, payload, bytes)) return false;
    memcpy(&once, wallet_bench_book(), sizeof once);
    if (!wallet_bench_fold_stored(kind, payload, bytes)) return false;
    return memcmp(&once, wallet_bench_book(), sizeof once) == 0;
}

static bool only_counted(unsigned rejected) {
    memset(&empty, 0, sizeof empty);
    empty.n_rejected = rejected;
    return memcmp(wallet_bench_book(), &empty, sizeof empty) == 0;
}

static void t_balance_set_inserts_replaces_and_twice_is_once(ctest_t *test) {
    bank_wallet_balance balance = bench_balance(BENCH_WALLET_BGN, 300, BENCH_BGN, 0);
    bank_wallet_balance lower = bench_balance(BENCH_WALLET_EUR, 100, BENCH_EUR, 1);
    CHECK(test, wallet_bench_open());
    CHECK(test, twice_is_once(BANK_WALLET_BALANCE_SET, &balance, sizeof balance));
    CHECK(test, bench_seed_balance(&lower));
    CHECK_EQ_U64(test, wallet_bench_book()->n_wallets, 2);
    CHECK_EQ_U64(test, wallet_bench_book()->wallets[0].wallet, BENCH_WALLET_EUR);
    balance.amount_cents = 1;
    CHECK(test, bench_seed_balance(&balance));
    CHECK_EQ_I64(test, wallet_bench_book()->wallets[1].amount_cents, 1);
    CHECK_EQ_U64(test, wallet_bench_book()->n_rejected, 0);
}

static void t_beneficiary_set_keeps_ids_ascending_and_twice_is_once(ctest_t *test) {
    bank_wallet_beneficiary high = bench_beneficiary(40, 0, bench_iban(2));
    bank_wallet_beneficiary low = bench_beneficiary(3, 0, bench_iban(3));
    CHECK(test, wallet_bench_open());
    CHECK(test, twice_is_once(BANK_WALLET_BENEFICIARY_SET, &high, sizeof high));
    CHECK(test, twice_is_once(BANK_WALLET_BENEFICIARY_SET, &low, sizeof low));
    CHECK_EQ_U64(test, wallet_bench_book()->n_payees, 2);
    CHECK_EQ_U64(test, wallet_bench_book()->payees[0].account[1], 3);
    CHECK_EQ_U64(test, wallet_bench_book()->payees[1].account[1], 40);
    high.flags = BANK_BENEFICIARY_GONE | BANK_BENEFICIARY_ARCHIVED;
    CHECK(test, twice_is_once(BANK_WALLET_BENEFICIARY_SET, &high, sizeof high));
    CHECK_EQ_U64(test, wallet_bench_book()->payees[1].flags, BANK_BENEFICIARY_GONE | BANK_BENEFICIARY_ARCHIVED);
}

static void t_beneficiary_named_sets_one_text_and_twice_is_once(ctest_t *test) {
    bank_wallet_beneficiary beneficiary = bench_beneficiary(5, 0, bench_iban(5));
    bank_wallet_name name = bench_name(5, BANK_NAME_FRIENDLY, "Sound rental");
    CHECK(test, wallet_bench_open());
    CHECK(test, bench_seed_beneficiary(&beneficiary));
    name.flags = BANK_NAME_CUT;
    CHECK(test, twice_is_once(BANK_WALLET_BENEFICIARY_NAMED, &name, sizeof name));
    CHECK_EQ_U64(test, wallet_bench_book()->payees[0].friendly_len, 12);
    CHECK_EQ_U64(test, wallet_bench_book()->payees[0].name_len, 0);
    CHECK_EQ_U64(test, wallet_bench_book()->payees[0].flags, BANK_BENEFICIARY_FRIENDLY_CUT);
}

static void t_txn_set_takes_the_next_slot_and_twice_is_once(ctest_t *test) {
    bank_wallet_txn txn = bench_txn(1, BENCH_TIME, 990);
    CHECK(test, wallet_bench_open());
    CHECK(test, twice_is_once(BANK_WALLET_TXN_SET, &txn, sizeof txn));
    CHECK_EQ_U64(test, wallet_bench_book()->n_txns, 1);
    CHECK_EQ_U64(test, wallet_bench_book()->txn_next, 1);
    CHECK_EQ_I64(test, wallet_bench_book()->newest_txn_utc, BENCH_TIME);
}

static void t_rejected_counts_only(ctest_t *test) {
    bank_wallet_rejected rejected;
    memset(&rejected, 0, sizeof rejected);
    rejected.command = BANK_WALLET_COMMAND_PUT_TXN;
    rejected.reason = BANK_WALLET_REJECT_BAD_TIME;
    CHECK(test, wallet_bench_open());
    CHECK(test, wallet_bench_fold_stored(BANK_WALLET_REJECTED, &rejected, sizeof rejected));
    CHECK(test, wallet_bench_fold_stored(BANK_WALLET_REJECTED, &rejected, sizeof rejected));
    CHECK_EQ_U64(test, wallet_bench_book()->n_rejected, 2);
    CHECK_EQ_U64(test, wallet_bench_book()->n_wallets + wallet_bench_book()->n_payees + wallet_bench_book()->n_txns, 0);
}

static void t_a_malformed_balance_name_or_txn_counts_as_rejected_only(ctest_t *test) {
    bank_wallet_balance balance = bench_balance(0, 1, BENCH_EUR, 0);
    bank_wallet_name unknown = bench_name(4, BANK_NAME_BENEFICIARY, "Nobody");
    bank_wallet_txn txn = bench_txn(1, 0, 1);
    CHECK(test, wallet_bench_open());
    CHECK(test, bench_seed_balance(&balance));
    CHECK(test, bench_seed_name(&unknown));
    CHECK(test, bench_seed_txn(&txn));
    CHECK_EQ_U64(test, wallet_bench_book()->n_rejected, 3);
    CHECK(test, only_counted(3));
}

static void t_a_malformed_beneficiary_counts_as_rejected_only(ctest_t *test) {
    bank_wallet_beneficiary marker = wallet_bench_end(0);
    bank_wallet_beneficiary cut_flag = bench_beneficiary(1, 0, bench_iban(1));
    bank_wallet_beneficiary bad_iban = bench_beneficiary(1, 0, "BG96EXMP12341012345678");
    cut_flag.flags = BANK_BENEFICIARY_NAME_CUT;
    CHECK(test, wallet_bench_open());
    CHECK(test, bench_seed_beneficiary(&marker));
    CHECK(test, bench_seed_beneficiary(&cut_flag));
    CHECK(test, bench_seed_beneficiary(&bad_iban));
    CHECK_EQ_U64(test, wallet_bench_book()->n_rejected, 3);
    CHECK(test, only_counted(3));
}

static void t_the_rejected_counter_saturates(ctest_t *test) {
    bank_wallet_rejected rejected;
    memset(&rejected, 0, sizeof rejected);
    CHECK(test, wallet_bench_open());
    wallet_bench_image()->n_rejected = UINT32_MAX;
    CHECK(test, wallet_bench_preset());
    CHECK(test, wallet_bench_fold_stored(BANK_WALLET_REJECTED, &rejected, sizeof rejected));
    CHECK_EQ_U64(test, wallet_bench_book()->n_rejected, UINT32_MAX);
}

CTEST_SUITE("wallet_fold",
    {"balance_set_inserts_replaces_and_twice_is_once", t_balance_set_inserts_replaces_and_twice_is_once},
    {"beneficiary_set_keeps_ids_ascending_and_twice_is_once", t_beneficiary_set_keeps_ids_ascending_and_twice_is_once},
    {"beneficiary_named_sets_one_text_and_twice_is_once", t_beneficiary_named_sets_one_text_and_twice_is_once},
    {"txn_set_takes_the_next_slot_and_twice_is_once", t_txn_set_takes_the_next_slot_and_twice_is_once},
    {"rejected_counts_only", t_rejected_counts_only},
    {"a_malformed_balance_name_or_txn_counts_as_rejected_only",
     t_a_malformed_balance_name_or_txn_counts_as_rejected_only},
    {"a_malformed_beneficiary_counts_as_rejected_only", t_a_malformed_beneficiary_counts_as_rejected_only},
    {"the_rejected_counter_saturates", t_the_rejected_counter_saturates})
