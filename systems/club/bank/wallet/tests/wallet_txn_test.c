#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/bank/wallet/tests/wlfx.h"

enum { HOUR = 3600 };

static wlfx_run_t g_run;
static wallet_slice_t g_replayed;

static uint8_t refused_with(wallet_txn_t txn) {
    wlfx_reset(&g_run);
    if (wlfx_put_txn(&g_run, &txn) != 1 || wlfx_fact_type(&g_run, 0) != WALLET_REJECTED) return 0;
    return wlfx_reason(&g_run);
}

static wallet_txn_t payout(void) { return wlfx_txn(1, WLFX_TIME, -24580); }

static void t_a_zero_id_a_long_text_or_bytes_after_it_are_bad_field(ctest_t *t) {
    wallet_txn_t txn = payout();
    memset(txn.txn_id, 0, sizeof txn.txn_id);
    CHECK_EQ_U64(t, refused_with(txn), WALLET_REJECT_BAD_FIELD);
    txn = payout();
    txn.text_len = WALLET_TXN_TEXT_MAX + 1;
    CHECK_EQ_U64(t, refused_with(txn), WALLET_REJECT_BAD_FIELD);
    txn = payout();
    txn.text[WALLET_TXN_TEXT_MAX - 1] = 'x';
    CHECK_EQ_U64(t, refused_with(txn), WALLET_REJECT_BAD_FIELD);
}

static void t_an_amount_or_balance_beyond_the_limit_is_bad_amount(ctest_t *t) {
    wallet_txn_t txn = payout();
    txn.amount_cents = -(int64_t)WALLET_BALANCE_MAX_CENTS - 1;
    CHECK_EQ_U64(t, refused_with(txn), WALLET_REJECT_BAD_AMOUNT);
    txn = payout();
    txn.balance_after_cents = (int64_t)WALLET_BALANCE_MAX_CENTS + 1;
    CHECK_EQ_U64(t, refused_with(txn), WALLET_REJECT_BAD_AMOUNT);
}

static void t_a_creation_time_not_after_the_epoch_is_bad_time(ctest_t *t) {
    wallet_txn_t txn = payout();
    wallet_rejected_t rejected;
    txn.created_utc = 0;
    CHECK_EQ_U64(t, refused_with(txn), WALLET_REJECT_BAD_TIME);
    rejected = wlfx_rejected(&g_run);
    CHECK_EQ_MEM(t, rejected.record, sizeof rejected.record, txn.txn_id, sizeof txn.txn_id);
    CHECK_EQ_U64(t, rejected.command, WALLET_PUT_TXN);
    txn.amount_cents = (int64_t)WALLET_BALANCE_MAX_CENTS + 1;
    CHECK_EQ_U64(t, refused_with(txn), WALLET_REJECT_BAD_AMOUNT);
    txn.text_len = 30;
    CHECK_EQ_U64(t, refused_with(txn), WALLET_REJECT_BAD_FIELD);
}

static void t_a_transaction_is_set_and_byte_equal_again_gives_nothing(ctest_t *t) {
    wallet_txn_t txn = payout();
    wlfx_reset(&g_run);
    CHECK_EQ_U64(t, wlfx_put_txn(&g_run, &txn), 1);
    CHECK_EQ_U64(t, wlfx_fact_type(&g_run, 0), WALLET_TXN_SET);
    CHECK_EQ_MEM(t, g_run.facts[0].p.b, sizeof txn, &txn, sizeof txn);
    CHECK_EQ_U64(t, wlfx_put_txn(&g_run, &txn), 0);
    CHECK_EQ_U64(t, wallet_txn_count(&g_run.slice), 1);
    CHECK_EQ_I64(t, wallet_newest_txn_utc(&g_run.slice), WLFX_TIME);
}

static void t_a_corrected_transaction_is_updated_in_place(ctest_t *t) {
    wallet_txn_t txn = payout();
    wallet_txn_t other = wlfx_txn(2, WLFX_TIME + HOUR, 1500);
    wlfx_reset(&g_run);
    CHECK_EQ_U64(t, wlfx_put_txn(&g_run, &txn) + wlfx_put_txn(&g_run, &other), 2);
    txn.balance_after_cents = 7;
    CHECK_EQ_U64(t, wlfx_put_txn(&g_run, &txn), 1);
    CHECK_EQ_U64(t, wallet_txn_count(&g_run.slice), 2);
    CHECK_EQ_U64(t, g_run.slice.txn_next, 2);
    CHECK_EQ_I64(t, g_run.slice.txns[0].balance_after_cents, 7);
    CHECK(t, wlfx_replay_same(&g_run, &g_replayed));
}

static void t_the_newest_time_keeps_the_maximum(ctest_t *t) {
    wallet_txn_t newer = wlfx_txn(1, WLFX_TIME + HOUR, 100);
    wallet_txn_t older = wlfx_txn(2, WLFX_TIME - HOUR, 200);
    wlfx_reset(&g_run);
    CHECK_EQ_U64(t, wlfx_put_txn(&g_run, &newer) + wlfx_put_txn(&g_run, &older), 2);
    CHECK_EQ_I64(t, wallet_newest_txn_utc(&g_run.slice), WLFX_TIME + HOUR);
    CHECK_EQ_U64(t, wallet_txn_count(NULL), 0);
    CHECK_EQ_I64(t, wallet_newest_txn_utc(NULL), 0);
}

static unsigned put_at(unsigned number, int64_t created_utc) {
    wallet_txn_t txn = wlfx_txn(number, created_utc, (int64_t)number * 10);
    return wlfx_put_txn(&g_run, &txn);
}

static void t_between_keeps_from_and_drops_to_newest_first(ctest_t *t) {
    const wallet_txn_t *found[8];
    wlfx_reset(&g_run);
    CHECK_EQ_U64(t, put_at(1, WLFX_TIME) + put_at(2, WLFX_TIME + 2 * HOUR) + put_at(3, WLFX_TIME + HOUR), 3);
    CHECK_EQ_U64(t, put_at(4, WLFX_TIME + 3 * HOUR) + put_at(5, WLFX_TIME - 1), 2);
    CHECK_EQ_U64(t, wallet_txns_between(&g_run.slice, WLFX_TIME, WLFX_TIME + 3 * HOUR, found, 8), 3);
    CHECK_EQ_I64(t, found[0]->amount_cents, 20);
    CHECK_EQ_I64(t, found[1]->amount_cents, 30);
    CHECK_EQ_I64(t, found[2]->amount_cents, 10);
}

static void t_between_with_a_small_cap_keeps_the_newest_and_ties_go_by_id(ctest_t *t) {
    const wallet_txn_t *found[2];
    wlfx_reset(&g_run);
    CHECK_EQ_U64(t, put_at(3, WLFX_TIME) + put_at(1, WLFX_TIME) + put_at(2, WLFX_TIME - HOUR), 3);
    CHECK_EQ_U64(t, wallet_txns_between(&g_run.slice, 1, WLFX_TIME + HOUR, found, 2), 2);
    CHECK_EQ_I64(t, found[0]->amount_cents, 10);
    CHECK_EQ_I64(t, found[1]->amount_cents, 30);
    CHECK_EQ_U64(t, wallet_txns_between(&g_run.slice, WLFX_TIME + HOUR, WLFX_TIME, found, 2), 0);
    CHECK_EQ_U64(t, wallet_txns_between(&g_run.slice, 1, WLFX_TIME + HOUR, found, 0), 0);
    CHECK_EQ_U64(t, wallet_txns_between(NULL, 1, WLFX_TIME + HOUR, found, 2), 0);
    CHECK_EQ_U64(t, wallet_txns_between(&g_run.slice, 1, WLFX_TIME + HOUR, NULL, 2), 0);
}

CTEST_SUITE("wallet_txn",
    {"a_zero_id_a_long_text_or_bytes_after_it_are_bad_field", t_a_zero_id_a_long_text_or_bytes_after_it_are_bad_field},
    {"an_amount_or_balance_beyond_the_limit_is_bad_amount", t_an_amount_or_balance_beyond_the_limit_is_bad_amount},
    {"a_creation_time_not_after_the_epoch_is_bad_time", t_a_creation_time_not_after_the_epoch_is_bad_time},
    {"a_transaction_is_set_and_byte_equal_again_gives_nothing",
     t_a_transaction_is_set_and_byte_equal_again_gives_nothing},
    {"a_corrected_transaction_is_updated_in_place", t_a_corrected_transaction_is_updated_in_place},
    {"the_newest_time_keeps_the_maximum", t_the_newest_time_keeps_the_maximum},
    {"between_keeps_from_and_drops_to_newest_first", t_between_keeps_from_and_drops_to_newest_first},
    {"between_with_a_small_cap_keeps_the_newest_and_ties_go_by_id",
     t_between_with_a_small_cap_keeps_the_newest_and_ties_go_by_id})
