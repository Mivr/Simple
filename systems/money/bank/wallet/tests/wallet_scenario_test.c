#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/wallet/tests/wallet_bench.h"

static unsigned balances(int64_t eur_cents, int64_t bgn_cents) {
    bank_wallet_balance eur = bench_balance(BENCH_WALLET_EUR, eur_cents, BENCH_EUR, 1);
    bank_wallet_balance bgn = bench_balance(BENCH_WALLET_BGN, bgn_cents, BENCH_BGN, 0);
    return bench_put_balance(&eur) + bench_put_balance(&bgn);
}

static unsigned names(void) {
    return bench_put_name(2, BANK_NAME_FRIENDLY, "Ice supplier") +
           bench_put_name(2, BANK_NAME_BENEFICIARY, "Example Ice Ltd") +
           bench_put_name(4, BANK_NAME_FRIENDLY, "Sound rental");
}

static unsigned txns(unsigned from, unsigned count) {
    unsigned facts = 0;
    for (unsigned number = from; number < from + count; number++) {
        bank_wallet_txn txn = bench_txn(number, BENCH_TIME + (int64_t)number * 60, -(int64_t)number * 100);
        facts += bench_put_txn(&txn);
    }
    return facts;
}

static void t_three_pulls_with_changes_between_them_replay_to_the_same_bytes(ctest_t *test) {
    static const unsigned first_pull[] = {2, 4, 6, 8};
    static const unsigned second_pull[] = {2, 6, 8, 10};
    static const unsigned third_pull[] = {4, 6, 10};
    const wallet_payee *listed[8];
    CHECK(test, wallet_bench_open());
    CHECK_EQ_U64(test, balances(150000, 3000) + bench_pull(first_pull, 4) + names(), 2 + 4 + 3);
    CHECK_EQ_U64(test, balances(150000, 3000) + bench_pull(first_pull, 4) + names(), 0);
    CHECK_EQ_U64(test, txns(1, 5) + balances(149500, 3000), 5 + 1);
    CHECK_EQ_U64(test, bench_pull(second_pull, 4), 2);
    CHECK_EQ_U64(test, bench_pull(third_pull, 3), 3);
    CHECK_EQ_U64(test, wallet_payees(wallet_bench_book(), true, listed, 8), 3);
    CHECK(test, wallet_bench_is(wallet_payee_friendly(bench_payee(4)), "Sound rental"));
    CHECK(test, wallet_bench_is(wallet_payee_friendly(bench_payee(2)), "Ice supplier"));
    CHECK_EQ_U64(test, wallet_bench_book()->n_payees, 5);
    CHECK_EQ_U64(test, wallet_txn_count(wallet_bench_book()), 5);
    CHECK(test, bench_refold_same());
}

static void t_rejections_inside_a_run_replay_as_counts(ctest_t *test) {
    bank_wallet_balance broken = bench_balance(BENCH_WALLET_EUR, 1, BENCH_EUR, 4);
    static const unsigned pull[] = {1, 2};
    CHECK(test, wallet_bench_open());
    CHECK_EQ_U64(test, bench_pull(pull, 2) + bench_put_balance(&broken), 3);
    CHECK_EQ_U64(test, bench_put_name(3, BANK_NAME_BENEFICIARY, "Unknown Ltd"), 1);
    CHECK_EQ_U64(test, wallet_bench_book()->n_rejected, 2);
    CHECK(test, bench_refold_same());
}

CTEST_SUITE("wallet_scenario",
    {"three_pulls_with_changes_between_them_replay_to_the_same_bytes",
     t_three_pulls_with_changes_between_them_replay_to_the_same_bytes},
    {"rejections_inside_a_run_replay_as_counts", t_rejections_inside_a_run_replay_as_counts})
