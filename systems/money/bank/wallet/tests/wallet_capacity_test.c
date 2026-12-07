#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/wallet/tests/wallet_bench.h"

static unsigned put_wallets(unsigned count) {
    unsigned facts = 0;
    for (unsigned index = 1; index <= count; index++) {
        bank_wallet_balance balance = bench_balance(index * 10u, (int64_t)index, BENCH_EUR, 0);
        facts += bench_put_balance(&balance);
    }
    return facts;
}

static void t_the_eighth_wallet_fits_and_a_ninth_is_full(ctest_t *test) {
    bank_wallet_balance ninth = bench_balance(5, 1, BENCH_EUR, 0);
    bank_wallet_balance update = bench_balance(80, 77, BENCH_EUR, 0);
    CHECK(test, wallet_bench_open());
    CHECK_EQ_U64(test, put_wallets(WALLET_WALLETS_CAP - 1), WALLET_WALLETS_CAP - 1);
    CHECK_EQ_U64(test, put_wallets(WALLET_WALLETS_CAP), 1);
    CHECK_EQ_U64(test, wallet_bench_kind(0), BANK_WALLET_BALANCE_SET);
    CHECK_EQ_U64(test, bench_put_balance(&ninth), 1);
    CHECK_EQ_U64(test, wallet_bench_reason(), BANK_WALLET_REJECT_FULL);
    CHECK_EQ_U64(test, bench_put_balance(&update), 1);
    CHECK_EQ_U64(test, wallet_bench_kind(0), BANK_WALLET_BALANCE_SET);
    CHECK_EQ_U64(test, wallet_bench_book()->n_wallets, WALLET_WALLETS_CAP);
    CHECK_EQ_U64(test, wallet_bench_book()->wallets[0].wallet, 10);
    CHECK(test, bench_refold_same());
}

static bool seed_payees(unsigned last) {
    for (unsigned number = 1; number <= last; number++) {
        bank_wallet_beneficiary beneficiary = bench_beneficiary(number, number - 1u, bench_iban(number));
        if (!bench_seed_beneficiary(&beneficiary)) return false;
    }
    return true;
}

static unsigned put_payees(unsigned from, unsigned last) {
    unsigned facts = 0;
    for (unsigned number = from; number <= last; number++) {
        bank_wallet_beneficiary beneficiary = bench_beneficiary(number, number - 1u, bench_iban(number));
        facts += bench_put_beneficiary(&beneficiary);
    }
    return facts;
}

static void t_the_last_beneficiary_slot_fits_and_the_next_new_one_is_full(ctest_t *test) {
    bank_wallet_beneficiary extra = bench_beneficiary(WALLET_PAYEES_CAP + 1, WALLET_PAYEES_CAP, bench_iban(0));
    bank_wallet_beneficiary first = bench_beneficiary(1, 0, bench_iban(6));
    CHECK(test, wallet_bench_open());
    CHECK(test, seed_payees(WALLET_PAYEES_CAP - 1));
    CHECK_EQ_U64(test, put_payees(WALLET_PAYEES_CAP, WALLET_PAYEES_CAP), 1);
    CHECK_EQ_U64(test, wallet_bench_kind(0), BANK_WALLET_BENEFICIARY_SET);
    CHECK_EQ_U64(test, bench_put_beneficiary(&extra), 1);
    CHECK_EQ_U64(test, wallet_bench_reason(), BANK_WALLET_REJECT_FULL);
    CHECK_EQ_U64(test, wallet_bench_rejected().record[1], WALLET_PAYEES_CAP + 1);
    CHECK_EQ_U64(test, bench_put_beneficiary(&first), 1);
    CHECK_EQ_U64(test, wallet_bench_kind(0), BANK_WALLET_BENEFICIARY_SET);
    CHECK_EQ_U64(test, wallet_bench_book()->n_payees, WALLET_PAYEES_CAP);
    CHECK(test, bench_refold_same());
}

static void t_gone_ones_keep_their_slots_and_a_full_put_still_marks_gone(ctest_t *test) {
    bank_wallet_beneficiary extra = bench_beneficiary(WALLET_PAYEES_CAP + 1, 120, bench_iban(0));
    CHECK(test, wallet_bench_open());
    CHECK(test, seed_payees(WALLET_PAYEES_CAP));
    CHECK_EQ_U64(test, bench_put_beneficiary(&extra), WALLET_GONE_PER_PUT + 1);
    CHECK_EQ_U64(test, wallet_bench_kind(0), BANK_WALLET_BENEFICIARY_SET);
    CHECK_EQ_U64(test, wallet_bench_kind(WALLET_GONE_PER_PUT), BANK_WALLET_REJECTED);
    CHECK_EQ_U64(test, wallet_bench_reason(), BANK_WALLET_REJECT_FULL);
    CHECK(test, (bench_payee(121)->flags & BANK_BENEFICIARY_GONE) != 0);
    CHECK(test, (bench_payee(120)->flags & BANK_BENEFICIARY_GONE) == 0);
    CHECK_EQ_U64(test, wallet_bench_book()->n_payees, WALLET_PAYEES_CAP);
}

static bool seed_txns(unsigned from, unsigned last) {
    for (unsigned number = from; number <= last; number++) {
        bank_wallet_txn txn = bench_txn(number, BENCH_TIME + (int64_t)number, (int64_t)number);
        if (!bench_seed_txn(&txn)) return false;
    }
    return true;
}

static unsigned put_txns(unsigned from, unsigned last) {
    unsigned facts = 0;
    for (unsigned number = from; number <= last; number++) {
        bank_wallet_txn txn = bench_txn(number, BENCH_TIME + (int64_t)number, (int64_t)number);
        facts += bench_put_txn(&txn);
    }
    return facts;
}

static void t_the_ring_fills_then_overwrites_the_oldest(ctest_t *test) {
    const bank_wallet_txn *found[3];
    wallet_range before = {0, BENCH_TIME + 3};
    wallet_range after = {0, BENCH_TIME + 4};
    CHECK(test, wallet_bench_open());
    CHECK(test, seed_txns(1, WALLET_TXNS_CAP));
    CHECK_EQ_U64(test, wallet_txn_count(wallet_bench_book()), WALLET_TXNS_CAP);
    CHECK_EQ_U64(test, wallet_bench_book()->txn_next, 0);
    CHECK_EQ_U64(test, put_txns(WALLET_TXNS_CAP + 1, WALLET_TXNS_CAP + 2), 2);
    CHECK_EQ_U64(test, wallet_txn_count(wallet_bench_book()), WALLET_TXNS_CAP);
    CHECK_EQ_U64(test, wallet_bench_book()->txn_next, 2);
    CHECK_EQ_I64(test, wallet_bench_book()->txns[0].amount_cents, WALLET_TXNS_CAP + 1);
    CHECK_EQ_U64(test, wallet_txns_between(wallet_bench_book(), &before, found, 3), 0);
    CHECK_EQ_U64(test, wallet_txns_between(wallet_bench_book(), &after, found, 3), 1);
    CHECK_EQ_I64(test, wallet_newest_txn_utc(wallet_bench_book()), BENCH_TIME + WALLET_TXNS_CAP + 2);
    CHECK(test, bench_refold_same());
}

static void t_an_overwritten_transaction_coming_back_takes_a_new_slot(ctest_t *test) {
    bank_wallet_txn first = bench_txn(1, BENCH_TIME + 1, 1);
    CHECK(test, wallet_bench_open());
    CHECK(test, seed_txns(1, WALLET_TXNS_CAP));
    CHECK_EQ_U64(test, put_txns(WALLET_TXNS_CAP + 1, WALLET_TXNS_CAP + 1), 1);
    CHECK_EQ_U64(test, bench_put_txn(&first), 1);
    CHECK_EQ_U64(test, wallet_bench_book()->txn_next, 2);
    CHECK_EQ_MEM(test, &wallet_bench_book()->txns[1], sizeof first, &first, sizeof first);
    CHECK_EQ_U64(test, bench_put_txn(&first), 0);
}

CTEST_SUITE("wallet_capacity",
    {"the_eighth_wallet_fits_and_a_ninth_is_full", t_the_eighth_wallet_fits_and_a_ninth_is_full},
    {"the_last_beneficiary_slot_fits_and_the_next_new_one_is_full",
     t_the_last_beneficiary_slot_fits_and_the_next_new_one_is_full},
    {"gone_ones_keep_their_slots_and_a_full_put_still_marks_gone",
     t_gone_ones_keep_their_slots_and_a_full_put_still_marks_gone},
    {"the_ring_fills_then_overwrites_the_oldest", t_the_ring_fills_then_overwrites_the_oldest},
    {"an_overwritten_transaction_coming_back_takes_a_new_slot",
     t_an_overwritten_transaction_coming_back_takes_a_new_slot})
