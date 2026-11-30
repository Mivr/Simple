#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/bank/wallet/tests/wlfx.h"

static wlfx_run_t g_run;
static wallet_slice_t g_replayed;

static unsigned balances(int64_t eur_cents, int64_t bgn_cents) {
    wallet_balance_t eur = wlfx_balance(WLFX_WALLET_EUR, eur_cents, WLFX_EUR, 1);
    wallet_balance_t bgn = wlfx_balance(WLFX_WALLET_BGN, bgn_cents, WLFX_BGN, 0);
    return wlfx_put_balance(&g_run, &eur) + wlfx_put_balance(&g_run, &bgn);
}

static unsigned names(void) {
    return wlfx_put_name(&g_run, 2, WALLET_NAME_FRIENDLY, "Ice supplier") +
           wlfx_put_name(&g_run, 2, WALLET_NAME_BENEFICIARY, "Example Ice Ltd") +
           wlfx_put_name(&g_run, 4, WALLET_NAME_FRIENDLY, "Sound rental");
}

static unsigned txns(unsigned from, unsigned count) {
    wallet_txn_t txn;
    unsigned facts = 0;
    unsigned number;
    for (number = from; number < from + count; number++) {
        txn = wlfx_txn(number, WLFX_TIME + (int64_t)number * 60, -(int64_t)number * 100);
        facts += wlfx_put_txn(&g_run, &txn);
    }
    return facts;
}

static void t_three_pulls_with_changes_between_them_replay_to_the_same_bytes(ctest_t *t) {
    static const unsigned first_pull[] = {2, 4, 6, 8};
    static const unsigned second_pull[] = {2, 6, 8, 10};
    static const unsigned third_pull[] = {4, 6, 10};
    const wallet_payee_t *listed[8];
    wlfx_reset(&g_run);
    CHECK_EQ_U64(t, balances(150000, 3000) + wlfx_pull(&g_run, first_pull, 4) + names(), 2 + 4 + 3);
    CHECK_EQ_U64(t, balances(150000, 3000) + wlfx_pull(&g_run, first_pull, 4) + names(), 0);
    CHECK_EQ_U64(t, txns(1, 5) + balances(149500, 3000), 5 + 1);
    CHECK_EQ_U64(t, wlfx_pull(&g_run, second_pull, 4), 2);
    CHECK_EQ_U64(t, wlfx_pull(&g_run, third_pull, 3), 3);
    CHECK_EQ_U64(t, wallet_payees(&g_run.slice, true, listed, 8), 3);
    CHECK(t, wlfx_is(wallet_payee_friendly(wlfx_payee(&g_run, 4)), "Sound rental"));
    CHECK(t, wlfx_is(wallet_payee_friendly(wlfx_payee(&g_run, 2)), "Ice supplier"));
    CHECK_EQ_U64(t, g_run.slice.n_payees, 5);
    CHECK_EQ_U64(t, wallet_txn_count(&g_run.slice), 5);
    CHECK(t, wlfx_replay_same(&g_run, &g_replayed));
}

static void t_rejections_inside_a_run_replay_as_counts(ctest_t *t) {
    wallet_balance_t broken = wlfx_balance(WLFX_WALLET_EUR, 1, WLFX_EUR, 4);
    static const unsigned pull[] = {1, 2};
    wlfx_reset(&g_run);
    CHECK_EQ_U64(t, wlfx_pull(&g_run, pull, 2) + wlfx_put_balance(&g_run, &broken), 3);
    CHECK_EQ_U64(t, wlfx_put_name(&g_run, 3, WALLET_NAME_BENEFICIARY, "Unknown Ltd"), 1);
    CHECK_EQ_U64(t, g_run.slice.n_rejected, 2);
    CHECK(t, wlfx_replay_same(&g_run, &g_replayed));
}

CTEST_SUITE("wallet_scenario",
    {"three_pulls_with_changes_between_them_replay_to_the_same_bytes",
     t_three_pulls_with_changes_between_them_replay_to_the_same_bytes},
    {"rejections_inside_a_run_replay_as_counts", t_rejections_inside_a_run_replay_as_counts})
