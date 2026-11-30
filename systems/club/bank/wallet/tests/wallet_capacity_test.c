#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/bank/wallet/tests/wlfx.h"

static wlfx_run_t g_run;
static wallet_slice_t g_replayed;

static unsigned put_wallets(unsigned count) {
    wallet_balance_t balance;
    unsigned facts = 0;
    unsigned index;
    for (index = 1; index <= count; index++) {
        balance = wlfx_balance(index * 10u, (int64_t)index, WLFX_EUR, 0);
        facts += wlfx_put_balance(&g_run, &balance);
    }
    return facts;
}

static void t_the_eighth_wallet_fits_and_a_ninth_is_full(ctest_t *t) {
    wallet_balance_t ninth = wlfx_balance(5, 1, WLFX_EUR, 0);
    wallet_balance_t update = wlfx_balance(80, 77, WLFX_EUR, 0);
    wlfx_reset(&g_run);
    CHECK_EQ_U64(t, put_wallets(WALLET_WALLETS_CAP - 1), WALLET_WALLETS_CAP - 1);
    CHECK_EQ_U64(t, put_wallets(WALLET_WALLETS_CAP), 1);
    CHECK_EQ_U64(t, wlfx_fact_type(&g_run, 0), WALLET_BALANCE_SET);
    CHECK_EQ_U64(t, wlfx_put_balance(&g_run, &ninth), 1);
    CHECK_EQ_U64(t, wlfx_reason(&g_run), WALLET_REJECT_FULL);
    CHECK_EQ_U64(t, wlfx_put_balance(&g_run, &update), 1);
    CHECK_EQ_U64(t, wlfx_fact_type(&g_run, 0), WALLET_BALANCE_SET);
    CHECK_EQ_U64(t, g_run.slice.n_wallets, WALLET_WALLETS_CAP);
    CHECK_EQ_U64(t, g_run.slice.wallets[0].wallet, 10);
    CHECK(t, wlfx_replay_same(&g_run, &g_replayed));
}

static unsigned put_payees(unsigned from, unsigned last) {
    wallet_beneficiary_t beneficiary;
    unsigned facts = 0;
    unsigned number;
    for (number = from; number <= last; number++) {
        beneficiary = wlfx_beneficiary(number, number - 1u, wlfx_iban(number));
        facts += wlfx_put_beneficiary(&g_run, &beneficiary);
    }
    return facts;
}

static void t_the_last_beneficiary_slot_fits_and_the_next_new_one_is_full(ctest_t *t) {
    wallet_beneficiary_t extra = wlfx_beneficiary(WALLET_BENEFICIARIES_CAP + 1, WALLET_BENEFICIARIES_CAP, wlfx_iban(0));
    wallet_beneficiary_t first = wlfx_beneficiary(1, 0, wlfx_iban(6));
    wlfx_reset(&g_run);
    CHECK_EQ_U64(t, put_payees(1, WALLET_BENEFICIARIES_CAP - 1), WALLET_BENEFICIARIES_CAP - 1);
    CHECK_EQ_U64(t, put_payees(WALLET_BENEFICIARIES_CAP, WALLET_BENEFICIARIES_CAP), 1);
    CHECK_EQ_U64(t, wlfx_fact_type(&g_run, 0), WALLET_BENEFICIARY_SET);
    CHECK_EQ_U64(t, wlfx_put_beneficiary(&g_run, &extra), 1);
    CHECK_EQ_U64(t, wlfx_reason(&g_run), WALLET_REJECT_FULL);
    CHECK_EQ_U64(t, wlfx_rejected(&g_run).record[1], WALLET_BENEFICIARIES_CAP + 1);
    CHECK_EQ_U64(t, wlfx_put_beneficiary(&g_run, &first), 1);
    CHECK_EQ_U64(t, wlfx_fact_type(&g_run, 0), WALLET_BENEFICIARY_SET);
    CHECK_EQ_U64(t, g_run.slice.n_payees, WALLET_BENEFICIARIES_CAP);
    CHECK(t, wlfx_replay_same(&g_run, &g_replayed));
}

static void t_gone_ones_keep_their_slots_and_a_full_put_still_marks_gone(ctest_t *t) {
    wallet_beneficiary_t extra = wlfx_beneficiary(WALLET_BENEFICIARIES_CAP + 1, 120, wlfx_iban(0));
    wlfx_reset(&g_run);
    CHECK_EQ_U64(t, put_payees(1, WALLET_BENEFICIARIES_CAP), WALLET_BENEFICIARIES_CAP);
    CHECK_EQ_U64(t, wlfx_put_beneficiary(&g_run, &extra), WALLET_GONE_PER_COMMAND + 1);
    CHECK_EQ_U64(t, wlfx_fact_type(&g_run, 0), WALLET_BENEFICIARY_SET);
    CHECK_EQ_U64(t, wlfx_fact_type(&g_run, WALLET_GONE_PER_COMMAND), WALLET_REJECTED);
    CHECK_EQ_U64(t, wlfx_reason(&g_run), WALLET_REJECT_FULL);
    CHECK(t, (wlfx_payee(&g_run, 121)->flags & WALLET_BENEFICIARY_GONE) != 0);
    CHECK(t, (wlfx_payee(&g_run, 120)->flags & WALLET_BENEFICIARY_GONE) == 0);
    CHECK_EQ_U64(t, g_run.slice.n_payees, WALLET_BENEFICIARIES_CAP);
}

static unsigned put_txns(unsigned from, unsigned last) {
    wallet_txn_t txn;
    unsigned facts = 0;
    unsigned number;
    for (number = from; number <= last; number++) {
        txn = wlfx_txn(number, WLFX_TIME + (int64_t)number, (int64_t)number);
        facts += wlfx_put_txn(&g_run, &txn);
    }
    return facts;
}

static void t_the_ring_fills_then_overwrites_the_oldest(ctest_t *t) {
    const wallet_txn_t *found[3];
    wlfx_reset(&g_run);
    CHECK_EQ_U64(t, put_txns(1, WALLET_TXNS_CAP), WALLET_TXNS_CAP);
    CHECK_EQ_U64(t, wallet_txn_count(&g_run.slice), WALLET_TXNS_CAP);
    CHECK_EQ_U64(t, g_run.slice.txn_next, 0);
    CHECK_EQ_U64(t, put_txns(WALLET_TXNS_CAP + 1, WALLET_TXNS_CAP + 2), 2);
    CHECK_EQ_U64(t, wallet_txn_count(&g_run.slice), WALLET_TXNS_CAP);
    CHECK_EQ_U64(t, g_run.slice.txn_next, 2);
    CHECK_EQ_I64(t, g_run.slice.txns[0].amount_cents, WALLET_TXNS_CAP + 1);
    CHECK_EQ_U64(t, wallet_txns_between(&g_run.slice, 0, WLFX_TIME + 3, found, 3), 0);
    CHECK_EQ_U64(t, wallet_txns_between(&g_run.slice, 0, WLFX_TIME + 4, found, 3), 1);
    CHECK_EQ_I64(t, wallet_newest_txn_utc(&g_run.slice), WLFX_TIME + WALLET_TXNS_CAP + 2);
    CHECK(t, wlfx_replay_same(&g_run, &g_replayed));
}

static void t_an_overwritten_transaction_coming_back_takes_a_new_slot(ctest_t *t) {
    wallet_txn_t first = wlfx_txn(1, WLFX_TIME + 1, 1);
    wlfx_reset(&g_run);
    CHECK_EQ_U64(t, put_txns(1, WALLET_TXNS_CAP + 1), WALLET_TXNS_CAP + 1);
    CHECK_EQ_U64(t, wlfx_put_txn(&g_run, &first), 1);
    CHECK_EQ_U64(t, g_run.slice.txn_next, 2);
    CHECK_EQ_MEM(t, &g_run.slice.txns[1], sizeof first, &first, sizeof first);
    CHECK_EQ_U64(t, wlfx_put_txn(&g_run, &first), 0);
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
