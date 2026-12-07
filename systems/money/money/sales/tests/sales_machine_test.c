#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/sales/tests/sales_bench.h"

enum { PAID = 4600, TIP = 150, INCOME = 4450 };

static money_sales_shared_night empty;

static bool put(const money_sales_receipt *receipt) {
    return sales_bench_put(receipt) == EVTEST_OK && sales_bench_count_of(MONEY_SALES_RECEIPT_SET) == 1;
}

static bool put_nothing(const money_sales_receipt *receipt) {
    return sales_bench_put(receipt) == EVTEST_OK && sales_bench_count() == 0;
}

static const money_sales_shared_night *tonight(void) {
    return money_sales_shared_night_of(bench_part(), BENCH_NIGHT);
}

static bool night_is_empty(int32_t night) {
    const money_sales_shared_night *record = money_sales_shared_night_of(bench_part(), night);
    memset(&empty, 0, sizeof empty);
    empty.night = night;
    empty.source = MONEY_SOURCE_RECEIPTS;
    return record != NULL && memcmp(record, &empty, sizeof empty) == 0;
}

static bool counts_only_open(void) {
    const money_sales_shared_night *night = tonight();
    return night->open == 1 && night->open_cents == PAID && night->receipts == 0 && night->voided == 0 &&
           night->bar_cents == 0 && night->cash_cents == 0 && night->tip_cents == 0;
}

static bool counts_only_complete(void) {
    const money_sales_shared_night *night = tonight();
    return night->receipts == 1 && night->bar_cents == INCOME && night->cash_cents == 1200 && night->card_cents == 3400 &&
           night->tip_cents == TIP && night->open == 0 && night->open_cents == 0 && night->voided == 0;
}

static bool counts_only_voided(void) {
    const money_sales_shared_night *night = tonight();
    return night->voided == 1 && night->open == 0 && night->open_cents == 0 && night->receipts == 0 &&
           night->bar_cents == 0 && night->cash_cents == 0 && night->card_cents == 0 && night->tip_cents == 0;
}

static bool moved_into(uint8_t from, uint8_t into) {
    money_sales_receipt first = bench_in_state(11, from);
    money_sales_receipt second = bench_in_state(11, into);
    return sales_bench_open() && put(&first) && put(&second);
}

static void t_unknown_receipt_adds_open_complete_or_voided(ctest_t *test) {
    money_sales_receipt open = bench_in_state(11, MONEY_RECEIPT_OPEN);
    money_sales_receipt sale = bench_in_state(11, MONEY_RECEIPT_COMPLETE);
    money_sales_receipt voided = bench_in_state(11, MONEY_RECEIPT_VOID);
    CHECK(test, sales_bench_open() && put(&open));
    CHECK(test, counts_only_open());
    CHECK(test, sales_bench_open() && put(&sale));
    CHECK(test, counts_only_complete());
    CHECK(test, sales_bench_open() && put(&voided));
    CHECK(test, counts_only_voided());
}

static void t_unknown_receipt_of_a_frozen_night_is_too_old_in_every_status(ctest_t *test) {
    static money_sales_shared_sales frozen;
    for (uint8_t status = MONEY_RECEIPT_OPEN; status <= MONEY_RECEIPT_VOID; status++) {
        money_sales_receipt receipt = bench_in_state(11, status);
        CHECK(test, sales_bench_open());
        memcpy(&frozen, bench_part(), sizeof frozen);
        frozen.frozen_up_to_night = BENCH_NIGHT;
        CHECK(test, sales_bench_preset(&frozen));
        CHECK_EQ_I64(test, sales_bench_put(&receipt), EVTEST_OK);
        CHECK(test, bench_refused_with(MONEY_SALES_SHARED_REJECT_TOO_OLD));
        CHECK_EQ_U64(test, bench_part()->n_kept, 0);
    }
}

static void t_open_stays_open_unless_changed(ctest_t *test) {
    money_sales_receipt open = bench_in_state(11, MONEY_RECEIPT_OPEN);
    bench_cents hundred = {100, 0, 0, 0};
    CHECK(test, sales_bench_open());
    CHECK(test, put(&open));
    CHECK(test, put_nothing(&open));
    sales_bench_amounts(&open, &hundred);
    CHECK(test, put(&open));
    CHECK_EQ_U64(test, tonight()->open, 1);
    CHECK_EQ_I64(test, tonight()->open_cents, 100);
}

static void t_open_becomes_complete_or_void(ctest_t *test) {
    CHECK(test, moved_into(MONEY_RECEIPT_OPEN, MONEY_RECEIPT_COMPLETE));
    CHECK(test, counts_only_complete());
    CHECK(test, moved_into(MONEY_RECEIPT_OPEN, MONEY_RECEIPT_VOID));
    CHECK(test, counts_only_voided());
}

static void t_complete_becomes_open_or_void(ctest_t *test) {
    CHECK(test, moved_into(MONEY_RECEIPT_COMPLETE, MONEY_RECEIPT_OPEN));
    CHECK(test, counts_only_open());
    CHECK(test, moved_into(MONEY_RECEIPT_COMPLETE, MONEY_RECEIPT_VOID));
    CHECK(test, counts_only_voided());
}

static void t_complete_with_changed_amounts_is_replaced(ctest_t *test) {
    money_sales_receipt sale = bench_in_state(11, MONEY_RECEIPT_COMPLETE);
    bench_cents changed = {0, 2000, 500, 300};
    CHECK(test, sales_bench_open());
    CHECK(test, put(&sale));
    sales_bench_amounts(&sale, &changed);
    CHECK(test, put(&sale));
    CHECK_EQ_U64(test, tonight()->receipts, 1);
    CHECK_EQ_I64(test, tonight()->bar_cents, 2200);
    CHECK_EQ_I64(test, tonight()->cash_cents, 0);
    CHECK_EQ_I64(test, tonight()->card_cents, 2000);
    CHECK_EQ_I64(test, tonight()->other_pay_cents, 500);
    CHECK_EQ_I64(test, tonight()->tip_cents, 300);
}

static void t_void_comes_back_as_open_or_complete(ctest_t *test) {
    CHECK(test, moved_into(MONEY_RECEIPT_VOID, MONEY_RECEIPT_OPEN));
    CHECK(test, counts_only_open());
    CHECK(test, moved_into(MONEY_RECEIPT_VOID, MONEY_RECEIPT_COMPLETE));
    CHECK(test, counts_only_complete());
}

static void t_void_again_is_nothing_unless_moved(ctest_t *test) {
    money_sales_receipt voided = bench_in_state(11, MONEY_RECEIPT_VOID);
    CHECK(test, sales_bench_open());
    CHECK(test, put(&voided));
    CHECK(test, put_nothing(&voided));
    voided.reg = MONEY_REG_DOOR;
    CHECK(test, put(&voided));
    CHECK_EQ_U64(test, tonight()->voided, 1);
    voided.night = BENCH_NEXT_NIGHT;
    CHECK(test, put(&voided));
    CHECK(test, night_is_empty(BENCH_NIGHT));
    CHECK_EQ_U64(test, money_sales_shared_night_of(bench_part(), BENCH_NEXT_NIGHT)->voided, 1);
}

static void t_a_night_move_corrects_both_nights(ctest_t *test) {
    money_sales_receipt sale = bench_in_state(11, MONEY_RECEIPT_COMPLETE);
    CHECK(test, sales_bench_open());
    CHECK(test, put(&sale));
    sale = bench_sale(11, BENCH_NEXT_NIGHT);
    CHECK(test, put(&sale));
    CHECK(test, night_is_empty(BENCH_NIGHT));
    CHECK_EQ_U64(test, money_sales_shared_night_of(bench_part(), BENCH_NEXT_NIGHT)->receipts, 1);
    CHECK_EQ_I64(test, money_sales_shared_night_of(bench_part(), BENCH_NEXT_NIGHT)->bar_cents, INCOME);
    CHECK_EQ_U64(test, bench_part()->n_kept, 1);
}

static void t_a_register_change_moves_income_between_columns(ctest_t *test) {
    money_sales_receipt sale = bench_in_state(11, MONEY_RECEIPT_COMPLETE);
    CHECK(test, sales_bench_open());
    CHECK(test, put(&sale));
    sale.reg = MONEY_REG_DOOR;
    CHECK(test, put(&sale));
    CHECK_EQ_I64(test, tonight()->bar_cents, 0);
    CHECK_EQ_I64(test, tonight()->door_cents, INCOME);
    sale.reg = MONEY_REG_OTHER;
    CHECK(test, put(&sale));
    CHECK_EQ_I64(test, tonight()->door_cents, 0);
    CHECK_EQ_I64(test, tonight()->other_reg_cents, INCOME);
    CHECK_EQ_U64(test, tonight()->receipts, 1);
}

static void t_a_refund_counts_apart_and_subtracts(ctest_t *test) {
    money_sales_receipt sale = bench_in_state(11, MONEY_RECEIPT_COMPLETE);
    bench_given given = {.receipt = 12, .night = BENCH_NIGHT, .status = MONEY_RECEIPT_COMPLETE,
                         .kind = MONEY_RECEIPT_REFUND, .reg = MONEY_REG_BAR};
    money_sales_receipt refund = sales_bench_receipt(&given);
    bench_cents amounts = {200, 300, 0, 0};
    CHECK(test, sales_bench_open());
    sales_bench_amounts(&refund, &amounts);
    CHECK(test, put(&sale));
    CHECK(test, put(&refund));
    CHECK_EQ_U64(test, tonight()->receipts, 1);
    CHECK_EQ_U64(test, tonight()->refunds, 1);
    CHECK_EQ_I64(test, tonight()->bar_cents, INCOME - 500);
    CHECK_EQ_I64(test, tonight()->cash_cents, 1000);
    CHECK_EQ_I64(test, tonight()->card_cents, 3100);
    refund.receipt = 13;
    refund.status = MONEY_RECEIPT_OPEN;
    refund.complete_utc = 0;
    CHECK(test, put(&refund));
    CHECK_EQ_I64(test, tonight()->open_cents, -500);
}

static void t_a_kind_change_turns_a_sale_into_a_refund(ctest_t *test) {
    money_sales_receipt sale = bench_in_state(11, MONEY_RECEIPT_COMPLETE);
    CHECK(test, sales_bench_open());
    CHECK(test, put(&sale));
    sale.kind = MONEY_RECEIPT_REFUND;
    CHECK(test, put(&sale));
    CHECK_EQ_U64(test, tonight()->receipts, 0);
    CHECK_EQ_U64(test, tonight()->refunds, 1);
    CHECK_EQ_I64(test, tonight()->bar_cents, -INCOME);
    CHECK_EQ_I64(test, tonight()->tip_cents, -TIP);
}

static void put_mixed_sequence(void) {
    static const bench_cents amounts[] = {{1500, 0, 0, 0}, {0, 800, 220, 40}, {0, 650, 0, 50}, {3000, 4100, 0, 700}};
    static const uint8_t registers[] = {MONEY_REG_DOOR, MONEY_REG_OTHER, MONEY_REG_BAR, MONEY_REG_BAR};
    bench_cents bigger = {3000, 4500, 0, 900};
    money_sales_receipt receipts[4];
    for (uint32_t index = 0; index < 4; index++) {
        bench_given given = {.receipt = 21 + index, .night = BENCH_NIGHT, .status = MONEY_RECEIPT_COMPLETE,
                             .kind = index == 2 ? MONEY_RECEIPT_REFUND : MONEY_RECEIPT_SALE, .reg = registers[index]};
        receipts[index] = sales_bench_receipt(&given);
        sales_bench_amounts(&receipts[index], &amounts[index]);
        (void)sales_bench_put(&receipts[index]);
    }
    sales_bench_amounts(&receipts[3], &bigger);
    (void)sales_bench_put(&receipts[3]);
    receipts[0].reg = MONEY_REG_BAR;
    (void)sales_bench_put(&receipts[0]);
}

static void t_tips_are_in_payments_and_not_in_income(ctest_t *test) {
    CHECK(test, sales_bench_open());
    put_mixed_sequence();
    CHECK(test, bench_income_balances(tonight()));
    CHECK_EQ_I64(test, tonight()->tip_cents, 40 - 50 + 900);
    CHECK_EQ_I64(test, tonight()->bar_cents, 1500 - 600 + 6600);
    CHECK_EQ_I64(test, tonight()->door_cents, 0);
    CHECK_EQ_I64(test, tonight()->other_reg_cents, 980);
    CHECK_EQ_I64(test, tonight()->cash_cents, 4500);
    CHECK_EQ_I64(test, tonight()->card_cents, 800 - 650 + 4500);
    CHECK_EQ_I64(test, tonight()->other_pay_cents, 220);
}

CTEST_SUITE("sales_machine",
            {"unknown_receipt_adds_open_complete_or_voided", t_unknown_receipt_adds_open_complete_or_voided},
            {"unknown_receipt_of_a_frozen_night_is_too_old_in_every_status",
             t_unknown_receipt_of_a_frozen_night_is_too_old_in_every_status},
            {"open_stays_open_unless_changed", t_open_stays_open_unless_changed},
            {"open_becomes_complete_or_void", t_open_becomes_complete_or_void},
            {"complete_becomes_open_or_void", t_complete_becomes_open_or_void},
            {"complete_with_changed_amounts_is_replaced", t_complete_with_changed_amounts_is_replaced},
            {"void_comes_back_as_open_or_complete", t_void_comes_back_as_open_or_complete},
            {"void_again_is_nothing_unless_moved", t_void_again_is_nothing_unless_moved},
            {"a_night_move_corrects_both_nights", t_a_night_move_corrects_both_nights},
            {"a_register_change_moves_income_between_columns", t_a_register_change_moves_income_between_columns},
            {"a_refund_counts_apart_and_subtracts", t_a_refund_counts_apart_and_subtracts},
            {"a_kind_change_turns_a_sale_into_a_refund", t_a_kind_change_turns_a_sale_into_a_refund},
            {"tips_are_in_payments_and_not_in_income", t_tips_are_in_payments_and_not_in_income})
