#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/outside/shared/outside_money/tests/outside_money_bench.h"

enum { HOUR = 3600, DAY = 86400 };

static outside_money_money image;

static const outside_money_money *state(void) {
    return outside_money_bench_state();
}

static bool sale_at(unsigned number, int64_t ins_utc) {
    bank_cardpay_sale sale = outside_money_bench_sale(number, ins_utc);
    return outside_money_bench_sale_set(&sale);
}

static bool balance(uint64_t wallet, uint16_t currency, uint8_t primary) {
    bank_wallet_balance made = outside_money_bench_balance(wallet, currency, primary);
    return outside_money_bench_balance_set(&made);
}

static bool txn_at(unsigned number, int64_t created_utc) {
    bank_wallet_txn made = outside_money_bench_txn(number, created_utc);
    return outside_money_bench_txn_set(&made);
}

static void t_newest_marks_as_before(ctest_t *test) {
    CHECK(test, outside_money_bench_open());
    CHECK(test, sale_at(1, BENCH_NOW + 5 * DAY) && sale_at(2, BENCH_NOW) && sale_at(3, BENCH_NOW + 2 * DAY));
    CHECK_EQ_I64(test, outside_money_card_newest_utc(state()), BENCH_NOW + 5 * DAY);
    CHECK_EQ_U64(test, state()->card.n_nights, 3);
    CHECK(test, outside_money_bench_card_mark(BENCH_NOW) && outside_money_bench_card_mark(BENCH_NOW - 100));
    CHECK_EQ_I64(test, outside_money_card_taken_up_to(state()), BENCH_NOW);
    CHECK(test, outside_money_bench_card_mark(BENCH_NOW + 5));
    CHECK_EQ_I64(test, outside_money_card_taken_up_to(state()), BENCH_NOW + 5);
    CHECK(test, txn_at(1, BENCH_NOW + HOUR) && txn_at(2, BENCH_NOW - HOUR));
    CHECK_EQ_I64(test, outside_money_wallet_newest_txn_utc(state()), BENCH_NOW + HOUR);
    CHECK_EQ_U64(test, state()->card.n_rejected + state()->wallet.n_rejected, 0);
}

static void t_primary_prefers_the_flagged_wallet_then_the_lowest(ctest_t *test) {
    CHECK(test, outside_money_bench_open());
    CHECK(test, balance(100, BENCH_EUR, 0) && balance(700, BENCH_EUR, 1));
    CHECK(test, balance(800, BENCH_BGN, 0) && balance(300, BENCH_BGN, 0));
    CHECK_EQ_U64(test, outside_money_wallet_primary(state(), BENCH_EUR)->wallet, 700);
    CHECK_EQ_U64(test, outside_money_wallet_primary(state(), BENCH_BGN)->wallet, 300);
    CHECK(test, outside_money_wallet_primary(state(), 840) == NULL);
    CHECK_EQ_U64(test, state()->wallet.n_wallets, 4);
    CHECK_EQ_U64(test, state()->wallet.wallets[0].wallet, 100);
    CHECK_EQ_U64(test, state()->wallet.wallets[3].wallet, 800);
}

static void t_a_balance_set_again_replaces_the_wallet(ctest_t *test) {
    bank_wallet_balance changed = outside_money_bench_balance(700, BENCH_EUR, 1);
    changed.amount_cents = 5;
    CHECK(test, outside_money_bench_open() && balance(700, BENCH_EUR, 1));
    CHECK(test, outside_money_bench_balance_set(&changed));
    CHECK_EQ_U64(test, state()->wallet.n_wallets, 1);
    CHECK_EQ_I64(test, outside_money_wallet_primary(state(), BENCH_EUR)->amount_cents, 5);
}

static void t_the_ninth_wallet_is_rejected(ctest_t *test) {
    CHECK(test, outside_money_bench_open());
    for (uint64_t wallet = 1; wallet <= OUTSIDE_MONEY_WALLETS_CAP; wallet++) CHECK(test, balance(wallet * 10u, BENCH_EUR, 0));
    CHECK(test, balance(5, BENCH_EUR, 1));
    CHECK_EQ_U64(test, state()->wallet.n_rejected, 1);
    CHECK_EQ_U64(test, outside_money_wallet_primary(state(), BENCH_EUR)->wallet, 10);
    CHECK(test, balance(80, BENCH_EUR, 1));
    CHECK_EQ_U64(test, outside_money_wallet_primary(state(), BENCH_EUR)->wallet, 80);
}

static void t_a_malformed_balance_or_txn_only_counts_a_rejection(ctest_t *test) {
    bank_wallet_balance bad = outside_money_bench_balance(700, BENCH_EUR, 2);
    bank_wallet_txn late = outside_money_bench_txn(1, 0);
    bank_wallet_txn long_text = outside_money_bench_txn(2, BENCH_NOW);
    long_text.text_len = BANK_TXN_TEXT_MAX + 1u;
    CHECK(test, outside_money_bench_open());
    outside_money_bench_fold_direct(outside_money_bench_state_to_change(), OUTSIDE_FOREIGN_BANK_WALLET_BALANCE_SET, &bad);
    bad.primary = 0;
    bad.changed_utc = 0;
    outside_money_bench_fold_direct(outside_money_bench_state_to_change(), OUTSIDE_FOREIGN_BANK_WALLET_BALANCE_SET, &bad);
    outside_money_bench_fold_direct(outside_money_bench_state_to_change(), OUTSIDE_FOREIGN_BANK_WALLET_TXN_SET, &late);
    outside_money_bench_fold_direct(outside_money_bench_state_to_change(), OUTSIDE_FOREIGN_BANK_WALLET_TXN_SET, &long_text);
    CHECK_EQ_U64(test, state()->wallet.n_rejected, 4);
    CHECK_EQ_U64(test, state()->wallet.n_wallets, 0);
    CHECK_EQ_I64(test, outside_money_wallet_newest_txn_utc(state()), 0);
}

static void t_a_malformed_sale_or_mark_only_counts_a_rejection(ctest_t *test) {
    bank_cardpay_sale bad[4];
    bank_cardpay_mark marks[2] = {{.up_to_utc = 0}, {.up_to_utc = INT64_MAX}};
    for (unsigned index = 0; index < 4u; index++) bad[index] = outside_money_bench_sale(9, BENCH_NOW);
    bad[0].night = bad[0].night + 1;
    bad[1].tip_cents = bad[1].amount_cents + 1;
    memset(bad[2].sale_id, 0, sizeof bad[2].sale_id);
    bad[3].flags = 4;
    CHECK(test, outside_money_bench_open());
    for (unsigned index = 0; index < 4u; index++) outside_money_bench_fold_direct(outside_money_bench_state_to_change(),
                                                                                 OUTSIDE_FOREIGN_BANK_CARDPAY_SALE_SET, &bad[index]);
    for (unsigned index = 0; index < 2u; index++) outside_money_bench_fold_direct(outside_money_bench_state_to_change(),
                                                                                 OUTSIDE_FOREIGN_BANK_CARDPAY_TAKEN_UP_TO, &marks[index]);
    CHECK_EQ_U64(test, state()->card.n_rejected, 6);
    CHECK_EQ_I64(test, outside_money_card_newest_utc(state()), 0);
    CHECK_EQ_I64(test, outside_money_card_taken_up_to(state()), 0);
}

static void t_a_refund_with_a_tip_below_its_amount_counts(ctest_t *test) {
    bank_cardpay_sale refund = outside_money_bench_sale(4, BENCH_NOW);
    refund.amount_cents = -2500;
    refund.status = BANK_SALE_REFUNDED;
    CHECK(test, outside_money_bench_open() && outside_money_bench_sale_set(&refund));
    CHECK_EQ_I64(test, outside_money_card_newest_utc(state()), BENCH_NOW);
}

static void t_a_sale_on_a_new_night_with_2048_held_is_rejected(ctest_t *test) {
    int32_t first = eutime_night(BENCH_NOW, OUTSIDE_MONEY_UTC_OFFSET_S);
    CHECK(test, outside_money_bench_open());
    image = *state();
    for (uint32_t index = 0; index < OUTSIDE_MONEY_CARD_NIGHTS_CAP; index++) {
        image.card.nights[index] = first - (int32_t)(OUTSIDE_MONEY_CARD_NIGHTS_CAP - 1u - index);
    }
    image.card.n_nights = OUTSIDE_MONEY_CARD_NIGHTS_CAP;
    CHECK_EQ_I64(test, outside_money_bench_preset(&image), EVTEST_OK);
    CHECK(test, sale_at(1, BENCH_NOW + DAY));
    CHECK_EQ_U64(test, state()->card.n_rejected, 1);
    CHECK(test, sale_at(2, BENCH_NOW));
    CHECK_EQ_I64(test, outside_money_card_newest_utc(state()), BENCH_NOW);
}

CTEST_SUITE("outside_money_bank",
    {"newest_marks_as_before", t_newest_marks_as_before},
    {"primary_prefers_the_flagged_wallet_then_the_lowest", t_primary_prefers_the_flagged_wallet_then_the_lowest},
    {"a_balance_set_again_replaces_the_wallet", t_a_balance_set_again_replaces_the_wallet},
    {"the_ninth_wallet_is_rejected", t_the_ninth_wallet_is_rejected},
    {"a_malformed_balance_or_txn_only_counts_a_rejection", t_a_malformed_balance_or_txn_only_counts_a_rejection},
    {"a_malformed_sale_or_mark_only_counts_a_rejection", t_a_malformed_sale_or_mark_only_counts_a_rejection},
    {"a_refund_with_a_tip_below_its_amount_counts", t_a_refund_with_a_tip_below_its_amount_counts},
    {"a_sale_on_a_new_night_with_2048_held_is_rejected", t_a_sale_on_a_new_night_with_2048_held_is_rejected})
