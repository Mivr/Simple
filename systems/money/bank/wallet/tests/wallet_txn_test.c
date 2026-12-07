#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/wallet/tests/wallet_bench.h"

static uint8_t refused_with(bank_wallet_txn txn) {
    if (bench_put_txn(&txn) != 1 || wallet_bench_kind(0) != BANK_WALLET_REJECTED) return 0;
    return wallet_bench_reason();
}

static bank_wallet_txn payout(void) {
    return bench_txn(1, BENCH_TIME, -24580);
}

static void t_a_zero_id_a_long_text_or_bytes_after_it_are_bad_field(ctest_t *test) {
    bank_wallet_txn txn = payout();
    CHECK(test, wallet_bench_open());
    memset(txn.txn_id, 0, sizeof txn.txn_id);
    CHECK_EQ_U64(test, refused_with(txn), BANK_WALLET_REJECT_BAD_FIELD);
    txn = payout();
    txn.text_len = BANK_TXN_TEXT_MAX + 1;
    CHECK_EQ_U64(test, refused_with(txn), BANK_WALLET_REJECT_BAD_FIELD);
    txn = payout();
    txn.text[BANK_TXN_TEXT_MAX - 1] = 'x';
    CHECK_EQ_U64(test, refused_with(txn), BANK_WALLET_REJECT_BAD_FIELD);
}

static void t_an_amount_or_balance_beyond_the_limit_is_bad_amount(ctest_t *test) {
    bank_wallet_txn txn = payout();
    CHECK(test, wallet_bench_open());
    txn.amount_cents = -(int64_t)BANK_BALANCE_MAX_CENTS - 1;
    CHECK_EQ_U64(test, refused_with(txn), BANK_WALLET_REJECT_BAD_AMOUNT);
    txn = payout();
    txn.balance_after_cents = (int64_t)BANK_BALANCE_MAX_CENTS + 1;
    CHECK_EQ_U64(test, refused_with(txn), BANK_WALLET_REJECT_BAD_AMOUNT);
}

static void t_a_creation_time_not_after_the_epoch_is_bad_time(ctest_t *test) {
    bank_wallet_txn txn = payout();
    bank_wallet_rejected rejected;
    CHECK(test, wallet_bench_open());
    txn.created_utc = 0;
    CHECK_EQ_U64(test, refused_with(txn), BANK_WALLET_REJECT_BAD_TIME);
    rejected = wallet_bench_rejected();
    CHECK_EQ_MEM(test, rejected.record, sizeof rejected.record, txn.txn_id, sizeof txn.txn_id);
    CHECK_EQ_U64(test, rejected.command, BANK_WALLET_COMMAND_PUT_TXN);
    txn.amount_cents = (int64_t)BANK_BALANCE_MAX_CENTS + 1;
    CHECK_EQ_U64(test, refused_with(txn), BANK_WALLET_REJECT_BAD_AMOUNT);
    txn.text_len = 30;
    CHECK_EQ_U64(test, refused_with(txn), BANK_WALLET_REJECT_BAD_FIELD);
}

static void t_a_transaction_is_set_and_byte_equal_again_gives_nothing(ctest_t *test) {
    bank_wallet_txn txn = payout();
    CHECK(test, wallet_bench_open());
    CHECK_EQ_U64(test, bench_put_txn(&txn), 1);
    CHECK_EQ_U64(test, wallet_bench_kind(0), BANK_WALLET_TXN_SET);
    CHECK_EQ_MEM(test, wallet_bench_payload(0), sizeof txn, &txn, sizeof txn);
    CHECK_EQ_U64(test, bench_put_txn(&txn), 0);
    CHECK_EQ_U64(test, wallet_txn_count(wallet_bench_book()), 1);
    CHECK_EQ_I64(test, wallet_newest_txn_utc(wallet_bench_book()), BENCH_TIME);
}

static void t_a_corrected_transaction_is_updated_in_place(ctest_t *test) {
    bank_wallet_txn txn = payout();
    bank_wallet_txn other = bench_txn(2, BENCH_TIME + BENCH_HOUR, 1500);
    CHECK(test, wallet_bench_open());
    CHECK_EQ_U64(test, bench_put_txn(&txn) + bench_put_txn(&other), 2);
    txn.balance_after_cents = 7;
    CHECK_EQ_U64(test, bench_put_txn(&txn), 1);
    CHECK_EQ_U64(test, wallet_txn_count(wallet_bench_book()), 2);
    CHECK_EQ_U64(test, wallet_bench_book()->txn_next, 2);
    CHECK_EQ_I64(test, wallet_bench_book()->txns[0].balance_after_cents, 7);
    CHECK(test, bench_refold_same());
}

static void t_the_newest_time_keeps_the_maximum(ctest_t *test) {
    bank_wallet_txn newer = bench_txn(1, BENCH_TIME + BENCH_HOUR, 100);
    bank_wallet_txn older = bench_txn(2, BENCH_TIME - BENCH_HOUR, 200);
    CHECK(test, wallet_bench_open());
    CHECK_EQ_U64(test, bench_put_txn(&newer) + bench_put_txn(&older), 2);
    CHECK_EQ_I64(test, wallet_newest_txn_utc(wallet_bench_book()), BENCH_TIME + BENCH_HOUR);
    CHECK_EQ_U64(test, wallet_txn_count(NULL), 0);
    CHECK_EQ_I64(test, wallet_newest_txn_utc(NULL), 0);
}

static unsigned put_at(unsigned number, int64_t created_utc) {
    bank_wallet_txn txn = bench_txn(number, created_utc, (int64_t)number * 10);
    return bench_put_txn(&txn);
}

static void t_between_keeps_from_and_drops_to_newest_first(ctest_t *test) {
    const bank_wallet_txn *found[8];
    wallet_range range = {BENCH_TIME, BENCH_TIME + 3 * BENCH_HOUR};
    CHECK(test, wallet_bench_open());
    CHECK_EQ_U64(test, put_at(1, BENCH_TIME) + put_at(2, BENCH_TIME + 2 * BENCH_HOUR) + put_at(3, BENCH_TIME + BENCH_HOUR), 3);
    CHECK_EQ_U64(test, put_at(4, BENCH_TIME + 3 * BENCH_HOUR) + put_at(5, BENCH_TIME - 1), 2);
    CHECK_EQ_U64(test, wallet_txns_between(wallet_bench_book(), &range, found, 8), 3);
    CHECK_EQ_I64(test, found[0]->amount_cents, 20);
    CHECK_EQ_I64(test, found[1]->amount_cents, 30);
    CHECK_EQ_I64(test, found[2]->amount_cents, 10);
}

static void t_between_with_a_small_cap_keeps_the_newest_and_ties_go_by_id(ctest_t *test) {
    const bank_wallet_txn *found[2];
    wallet_range range = {1, BENCH_TIME + BENCH_HOUR};
    wallet_range backwards = {BENCH_TIME + BENCH_HOUR, BENCH_TIME};
    CHECK(test, wallet_bench_open());
    CHECK_EQ_U64(test, put_at(3, BENCH_TIME) + put_at(1, BENCH_TIME) + put_at(2, BENCH_TIME - BENCH_HOUR), 3);
    CHECK_EQ_U64(test, wallet_txns_between(wallet_bench_book(), &range, found, 2), 2);
    CHECK_EQ_I64(test, found[0]->amount_cents, 10);
    CHECK_EQ_I64(test, found[1]->amount_cents, 30);
    CHECK_EQ_U64(test, wallet_txns_between(wallet_bench_book(), &backwards, found, 2), 0);
    CHECK_EQ_U64(test, wallet_txns_between(wallet_bench_book(), &range, found, 0), 0);
    CHECK_EQ_U64(test, wallet_txns_between(NULL, &range, found, 2), 0);
    CHECK_EQ_U64(test, wallet_txns_between(wallet_bench_book(), &range, NULL, 2), 0);
    CHECK_EQ_U64(test, wallet_txns_between(wallet_bench_book(), NULL, found, 2), 0);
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
