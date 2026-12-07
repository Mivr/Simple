#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_sales_shared/tests/money_sales_shared_bench.h"

enum { NIGHT = BENCH_NIGHT, DOOR = MONEY_SALES_SHARED_LANE_DOOR, BAR = MONEY_SALES_SHARED_LANE_BAR };

static void set_every_column(money_sales_shared_night *night, int64_t value) {
    night->bar_cents = value;
    night->door_cents = value;
    night->other_reg_cents = value;
    night->cash_cents = value;
    night->card_cents = value;
    night->other_pay_cents = value;
    night->tip_cents = value;
    night->open_cents = value;
    for (uint32_t part = 0; part < MONEY_SALES_SHARED_PARTS; part++) {
        night->split[BAR][part] = (money_sales_shared_split){value, value, value, value, value};
        night->split[DOOR][part] = (money_sales_shared_split){value, value, value, value, value};
    }
}

static bool every_column_is(const money_sales_shared_night *night, int64_t value) {
    return night->bar_cents == value && night->cash_cents == value && night->tip_cents == value &&
           night->other_pay_cents == value && night->split[BAR][0].cash_cents == value &&
           night->split[BAR][1].card_cents == value;
}

static void start_with_a_sale_and_a_refund(void) {
    bench_given_receipt given = {.receipt = 13, .night = NIGHT, .status = MONEY_RECEIPT_COMPLETE,
                                 .kind = MONEY_RECEIPT_REFUND, .reg = MONEY_REG_BAR};
    money_sales_receipt sale = sales_shared_bench_sale(11, NIGHT);
    money_sales_receipt refund = bench_receipt(&given);
    sales_shared_bench_open();
    bench_put(&sale);
    bench_put(&refund);
}

static void t_a_sale_on_a_stored_column_past_the_limit_is_saturated(ctest_t *test) {
    money_sales_receipt more = sales_shared_bench_sale(12, NIGHT);
    start_with_a_sale_and_a_refund();
    set_every_column(&bench_sales_to_change()->nights[0], INT64_MAX);
    CHECK_EQ_I64(test, bench_put(&more), EVTEST_OK);
    CHECK(test, every_column_is(&bench_sales()->nights[0], INT64_MAX));
    CHECK_EQ_U64(test, bench_sales()->n_rejected, 0);
}

static void t_a_refund_on_a_stored_column_past_the_limit_is_saturated(ctest_t *test) {
    bench_given_receipt given = {.receipt = 14, .night = NIGHT, .status = MONEY_RECEIPT_COMPLETE,
                                 .kind = MONEY_RECEIPT_REFUND, .reg = MONEY_REG_BAR};
    money_sales_receipt more = bench_receipt(&given);
    start_with_a_sale_and_a_refund();
    set_every_column(&bench_sales_to_change()->nights[0], INT64_MIN);
    CHECK_EQ_I64(test, bench_put(&more), EVTEST_OK);
    CHECK_EQ_I64(test, bench_sales()->nights[0].bar_cents, INT64_MIN);
    CHECK_EQ_I64(test, bench_sales()->nights[0].cash_cents, INT64_MIN);
    CHECK_EQ_I64(test, bench_sales()->nights[0].split[BAR][1].cash_cents, INT64_MIN);
    CHECK_EQ_I64(test, bench_sales()->nights[0].split[BAR][0].cash_cents, INT64_MIN);
}

static void t_a_withdrawal_from_a_stored_column_past_the_limit_is_saturated(ctest_t *test) {
    money_sales_receipt changed = sales_shared_bench_sale(11, NIGHT);
    start_with_a_sale_and_a_refund();
    set_every_column(&bench_sales_to_change()->nights[0], INT64_MIN);
    bench_amounts(&changed, &(bench_cents){0, 0, 0, 0});
    CHECK_EQ_I64(test, bench_put(&changed), EVTEST_OK);
    CHECK_EQ_I64(test, bench_sales()->nights[0].bar_cents, INT64_MIN);
    CHECK_EQ_I64(test, bench_sales()->nights[0].tip_cents, INT64_MIN);
}

static void t_an_open_receipt_on_a_stored_open_total_is_saturated(ctest_t *test) {
    bench_given_receipt given = {.receipt = 15, .night = NIGHT, .status = MONEY_RECEIPT_OPEN, .kind = MONEY_RECEIPT_SALE,
                                 .reg = MONEY_REG_DOOR};
    money_sales_receipt open = bench_receipt(&given);
    start_with_a_sale_and_a_refund();
    bench_sales_to_change()->nights[0].open_cents = INT64_MAX;
    CHECK_EQ_I64(test, bench_put(&open), EVTEST_OK);
    CHECK_EQ_I64(test, bench_sales()->nights[0].open_cents, INT64_MAX);
    CHECK_EQ_U64(test, bench_sales()->nights[0].open, 1);
}

static void t_counters_at_their_limits_saturate_and_floor(ctest_t *test) {
    money_sales_receipt more = sales_shared_bench_sale(12, NIGHT);
    money_sales_receipt changed = sales_shared_bench_sale(11, NIGHT);
    start_with_a_sale_and_a_refund();
    bench_sales_to_change()->nights[0].receipts = UINT32_MAX;
    bench_sales_to_change()->nights[0].refunds = 0;
    bench_sales_to_change()->nights[0].hours[BAR][10].receipts = UINT16_MAX;
    CHECK_EQ_I64(test, bench_put(&more), EVTEST_OK);
    CHECK_EQ_U64(test, bench_sales()->nights[0].receipts, UINT32_MAX);
    bench_amounts(&changed, &(bench_cents){1, 0, 0, 0});
    bench_sales_to_change()->nights[0].hours[BAR][10].receipts = 0;
    CHECK_EQ_I64(test, bench_put(&changed), EVTEST_OK);
    CHECK_EQ_U64(test, bench_sales()->nights[0].hours[BAR][10].receipts, 1);
    bench_put(&((money_sales_receipt){.receipt = 13, .night = NIGHT, .reg = MONEY_REG_BAR, .status = MONEY_RECEIPT_VOID,
                                       .kind = MONEY_RECEIPT_REFUND}));
    CHECK_EQ_U64(test, bench_sales()->nights[0].refunds, 0);
    CHECK_EQ_U64(test, bench_sales()->nights[0].voided, 1);
}

static void t_a_month_over_stored_splits_past_the_limit_is_saturated(ctest_t *test) {
    money_sales_shared_month month;
    start_with_a_sale_and_a_refund();
    bench_totals(NIGHT + 1, 1, 1);
    set_every_column(&bench_sales_to_change()->nights[0], INT64_MAX);
    set_every_column(&bench_sales_to_change()->nights[1], INT64_MAX);
    CHECK(test, money_sales_shared_month_register(bench_sales(), MONEY_REG_BAR, 20788, &month));
    CHECK_EQ_I64(test, month.cash_cents, INT64_MAX);
    CHECK_EQ_I64(test, month.refund_cents, INT64_MAX);
    set_every_column(&bench_sales_to_change()->nights[0], INT64_MIN);
    set_every_column(&bench_sales_to_change()->nights[1], INT64_MIN);
    CHECK(test, money_sales_shared_month_register(bench_sales(), MONEY_REG_BAR, 20788, &month));
    CHECK_EQ_I64(test, month.cash_cents, INT64_MIN);
    CHECK_EQ_I64(test, month.tip_cents, INT64_MIN);
}

static void preset_a_kept_receipt(const money_sales_shared_kept *kept) {
    static money_sales_shared_sales preset;
    money_sales_receipt sale = sales_shared_bench_sale(11, NIGHT);
    sales_shared_bench_open();
    bench_put(&sale);
    memcpy(&preset, bench_sales(), sizeof preset);
    preset.kept[0] = *kept;
    sales_shared_bench_preset(&preset);
}

static void t_a_stored_kept_record_with_an_extreme_time_is_withdrawn_safely(ctest_t *test) {
    static const int64_t times[] = {INT64_MIN, INT64_MAX, 1, INT64_MAX - 1};
    money_sales_receipt again = sales_shared_bench_sale(11, NIGHT);
    for (uint32_t index = 0; index < sizeof times / sizeof times[0]; index++) {
        money_sales_shared_kept kept = {.receipt = 11, .night = NIGHT, .complete_utc = times[index], .cash_cents = 5,
                                        .status = MONEY_RECEIPT_COMPLETE, .reg = MONEY_REG_BAR, .kind = MONEY_RECEIPT_SALE};
        preset_a_kept_receipt(&kept);
        CHECK_EQ_I64(test, bench_put(&again), EVTEST_OK);
        CHECK_EQ_I64(test, bench_sales()->kept[0].complete_utc, again.complete_utc);
    }
}

static void t_a_stored_kept_record_with_extreme_amounts_is_withdrawn_safely(ctest_t *test) {
    money_sales_receipt again = sales_shared_bench_sale(11, NIGHT);
    money_sales_shared_kept amounts = {.receipt = 11, .night = NIGHT, .complete_utc = sales_shared_bench_start(NIGHT) + 7200,
                                       .cash_cents = INT32_MAX, .card_cents = INT32_MAX, .other_cents = INT32_MAX,
                                       .tip_cents = INT32_MIN, .status = MONEY_RECEIPT_COMPLETE, .reg = MONEY_REG_DOOR,
                                       .kind = MONEY_RECEIPT_REFUND};
    money_sales_shared_kept elsewhere = {.receipt = 11, .night = INT32_MIN, .complete_utc = 5,
                                         .status = MONEY_RECEIPT_COMPLETE, .reg = MONEY_REG_BAR, .kind = MONEY_RECEIPT_SALE};
    preset_a_kept_receipt(&amounts);
    CHECK_EQ_I64(test, bench_put(&again), EVTEST_OK);
    CHECK_EQ_U64(test, bench_sales()->n_rejected, 0);
    preset_a_kept_receipt(&elsewhere);
    CHECK_EQ_I64(test, bench_put(&again), EVTEST_OK);
    CHECK_EQ_I64(test, bench_sales()->kept[0].night, NIGHT);
    CHECK_EQ_U64(test, money_sales_shared_night_of(bench_sales(), NIGHT)->receipts, 2);
}

static void t_a_stored_kept_record_of_an_unknown_register_leaves_the_split(ctest_t *test) {
    money_sales_receipt again = sales_shared_bench_sale(11, NIGHT);
    money_sales_shared_kept strange = {.receipt = 11, .night = NIGHT, .complete_utc = sales_shared_bench_start(NIGHT) + 100,
                                       .cash_cents = 7, .status = MONEY_RECEIPT_COMPLETE, .reg = 200, .kind = 77};
    preset_a_kept_receipt(&strange);
    CHECK_EQ_I64(test, bench_put(&again), EVTEST_OK);
    CHECK_EQ_I64(test, bench_sales()->nights[0].other_reg_cents, -7);
    CHECK_EQ_I64(test, bench_sales()->nights[0].split[BAR][0].cash_cents, 2400);
}

CTEST_SUITE("money_sales_shared_stored",
    {"a_sale_on_a_stored_column_past_the_limit_is_saturated", t_a_sale_on_a_stored_column_past_the_limit_is_saturated},
    {"a_refund_on_a_stored_column_past_the_limit_is_saturated",
     t_a_refund_on_a_stored_column_past_the_limit_is_saturated},
    {"a_withdrawal_from_a_stored_column_past_the_limit_is_saturated",
     t_a_withdrawal_from_a_stored_column_past_the_limit_is_saturated},
    {"an_open_receipt_on_a_stored_open_total_is_saturated",
     t_an_open_receipt_on_a_stored_open_total_is_saturated},
    {"counters_at_their_limits_saturate_and_floor", t_counters_at_their_limits_saturate_and_floor},
    {"a_month_over_stored_splits_past_the_limit_is_saturated", t_a_month_over_stored_splits_past_the_limit_is_saturated},
    {"a_stored_kept_record_with_an_extreme_time_is_withdrawn_safely",
     t_a_stored_kept_record_with_an_extreme_time_is_withdrawn_safely},
    {"a_stored_kept_record_with_extreme_amounts_is_withdrawn_safely",
     t_a_stored_kept_record_with_extreme_amounts_is_withdrawn_safely},
    {"a_stored_kept_record_of_an_unknown_register_leaves_the_split",
     t_a_stored_kept_record_of_an_unknown_register_leaves_the_split})
