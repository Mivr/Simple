#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_sales_shared/tests/money_sales_shared_bench.h"

enum {
    NIGHT = BENCH_NIGHT,
    LAST_NOVEMBER_NIGHT = 20787,
    DECEMBER_FIRST = 20788,
    MID_DECEMBER_NIGHT = 20802,
    LAST_DECEMBER_NIGHT = 20818,
    JANUARY_FIRST = 20819,
    NOVEMBER_FIRST = 20758,
    LONG_NIGHT = 20750,
    SHORT_NIGHT = 20540,
    HOUR_S = 3600,
    MIDNIGHT_AFTER_S = 43200,
    LAST_HOUR = 23,
    DOOR = MONEY_SALES_SHARED_LANE_DOOR,
    BAR = MONEY_SALES_SHARED_LANE_BAR,
    START_DAY = MONEY_SALES_SHARED_PART_START_DAY,
    AFTER_MIDNIGHT = MONEY_SALES_SHARED_PART_AFTER_MIDNIGHT
};

static money_sales_hour hours[MONEY_SALES_SHARED_HOURS];

static void put(const money_sales_receipt *receipt) {
    (void)bench_put(receipt);
}

typedef struct cash_sale {
    uint32_t receipt;
    int32_t night;
    uint8_t reg;
    int64_t after_start_s;
    int32_t cash;
} cash_sale;

static void put_cash(const cash_sale *sale) {
    money_sales_receipt fact = sales_shared_bench_sale_at(sale->receipt, sale->night, sale->reg, sale->after_start_s);
    bench_amounts(&fact, &(bench_cents){sale->cash, 0, 0, 0});
    put(&fact);
}

static const money_sales_shared_split *split_of(int32_t night, uint32_t lane, uint32_t part) {
    const money_sales_shared_night *record = money_sales_shared_night_of(bench_sales(), night);
    return record == NULL ? NULL : &record->split[lane][part];
}

static const money_sales_hour *hour_of(int32_t night, uint32_t lane, uint32_t hour) {
    const money_sales_shared_night *record = money_sales_shared_night_of(bench_sales(), night);
    return record == NULL ? NULL : &record->hours[lane][hour];
}

static bool split_is_zero(const money_sales_shared_split *split) {
    static const money_sales_shared_split zero;
    return split != NULL && memcmp(split, &zero, sizeof zero) == 0;
}

static bool hours_are_zero(const money_sales_shared_night *record) {
    static const money_sales_hour zero[MONEY_SALES_SHARED_HOURS];
    bool zeroed = record != NULL;
    for (uint32_t lane = 0; zeroed && lane < MONEY_SALES_SHARED_LANES; lane++) zeroed = memcmp(record->hours[lane], zero, sizeof zero) == 0;
    return zeroed;
}

static void t_receipts_at_23_59_59_and_at_midnight_fall_in_two_parts(ctest_t *test) {
    money_sales_receipt before = sales_shared_bench_sale_at(1, NIGHT, MONEY_REG_BAR, MIDNIGHT_AFTER_S - 1);
    money_sales_receipt after = sales_shared_bench_sale_at(2, NIGHT, MONEY_REG_BAR, MIDNIGHT_AFTER_S);
    CHECK(test, sales_shared_bench_open());
    bench_amounts(&after, &(bench_cents){700, 2500, 300, 200});
    put(&before);
    put(&after);
    CHECK_EQ_I64(test, split_of(NIGHT, BAR, START_DAY)->cash_cents, 1200);
    CHECK_EQ_I64(test, split_of(NIGHT, BAR, START_DAY)->card_cents, 3400);
    CHECK_EQ_I64(test, split_of(NIGHT, BAR, START_DAY)->tip_cents, 150);
    CHECK_EQ_I64(test, split_of(NIGHT, BAR, AFTER_MIDNIGHT)->cash_cents, 700);
    CHECK_EQ_I64(test, split_of(NIGHT, BAR, AFTER_MIDNIGHT)->card_cents, 2500);
    CHECK_EQ_I64(test, split_of(NIGHT, BAR, AFTER_MIDNIGHT)->other_cents, 300);
    CHECK_EQ_I64(test, split_of(NIGHT, BAR, AFTER_MIDNIGHT)->tip_cents, 200);
    CHECK_EQ_I64(test, split_of(NIGHT, BAR, AFTER_MIDNIGHT)->refund_cents, 0);
    CHECK(test, split_is_zero(split_of(NIGHT, DOOR, START_DAY)));
    CHECK(test, split_is_zero(split_of(NIGHT, DOOR, AFTER_MIDNIGHT)));
    CHECK_EQ_U64(test, hour_of(NIGHT, BAR, 11)->receipts, 1);
    CHECK_EQ_I64(test, hour_of(NIGHT, BAR, 11)->cents, 1200 + 3400 - 150);
    CHECK_EQ_U64(test, hour_of(NIGHT, BAR, 12)->receipts, 1);
    CHECK_EQ_I64(test, hour_of(NIGHT, BAR, 12)->cents, 700 + 2500 + 300 - 200);
}

static void t_a_correction_across_midnight_moves_its_part_and_hour(ctest_t *test) {
    money_sales_receipt receipt = sales_shared_bench_sale_at(5, NIGHT, MONEY_REG_DOOR, MIDNIGHT_AFTER_S - 1);
    CHECK(test, sales_shared_bench_open());
    put(&receipt);
    receipt.complete_utc = sales_shared_bench_start(NIGHT) + MIDNIGHT_AFTER_S + 2 * HOUR_S;
    bench_amounts(&receipt, &(bench_cents){900, 0, 0, 0});
    put(&receipt);
    CHECK(test, split_is_zero(split_of(NIGHT, DOOR, START_DAY)));
    CHECK_EQ_I64(test, split_of(NIGHT, DOOR, AFTER_MIDNIGHT)->cash_cents, 900);
    CHECK_EQ_I64(test, split_of(NIGHT, DOOR, AFTER_MIDNIGHT)->card_cents, 0);
    CHECK_EQ_U64(test, hour_of(NIGHT, DOOR, 11)->receipts, 0);
    CHECK_EQ_I64(test, hour_of(NIGHT, DOOR, 11)->cents, 0);
    CHECK_EQ_U64(test, hour_of(NIGHT, DOOR, 14)->receipts, 1);
    CHECK_EQ_I64(test, hour_of(NIGHT, DOOR, 14)->cents, 900);
    CHECK_EQ_I64(test, money_sales_shared_night_of(bench_sales(), NIGHT)->door_cents, 900);
}

static void t_a_receipt_fact_with_a_new_time_alone_moves_its_part(ctest_t *test) {
    money_sales_receipt receipt = sales_shared_bench_sale_at(6, NIGHT, MONEY_REG_BAR, MIDNIGHT_AFTER_S + HOUR_S);
    CHECK(test, sales_shared_bench_open());
    put(&receipt);
    receipt.complete_utc = sales_shared_bench_start(NIGHT) + 2 * HOUR_S;
    put(&receipt);
    CHECK(test, split_is_zero(split_of(NIGHT, BAR, AFTER_MIDNIGHT)));
    CHECK_EQ_I64(test, split_of(NIGHT, BAR, START_DAY)->cash_cents, 1200);
    CHECK_EQ_U64(test, hour_of(NIGHT, BAR, 13)->receipts, 0);
    CHECK_EQ_U64(test, hour_of(NIGHT, BAR, 2)->receipts, 1);
    CHECK_EQ_U64(test, money_sales_shared_night_of(bench_sales(), NIGHT)->receipts, 1);
}

static void t_refunds_subtract_and_add_their_totals(ctest_t *test) {
    money_sales_receipt refund = sales_shared_bench_sale_at(9, NIGHT, MONEY_REG_DOOR, MIDNIGHT_AFTER_S + HOUR_S);
    CHECK(test, sales_shared_bench_open());
    put_cash(&(cash_sale){8, NIGHT, MONEY_REG_DOOR, MIDNIGHT_AFTER_S + 60, 5000});
    refund.kind = MONEY_RECEIPT_REFUND;
    bench_amounts(&refund, &(bench_cents){1000, 500, 0, 100});
    put(&refund);
    CHECK_EQ_I64(test, split_of(NIGHT, DOOR, AFTER_MIDNIGHT)->cash_cents, 4000);
    CHECK_EQ_I64(test, split_of(NIGHT, DOOR, AFTER_MIDNIGHT)->card_cents, -500);
    CHECK_EQ_I64(test, split_of(NIGHT, DOOR, AFTER_MIDNIGHT)->tip_cents, -100);
    CHECK_EQ_I64(test, split_of(NIGHT, DOOR, AFTER_MIDNIGHT)->refund_cents, 1500);
    CHECK_EQ_U64(test, hour_of(NIGHT, DOOR, 12)->receipts, 1);
    CHECK_EQ_I64(test, hour_of(NIGHT, DOOR, 12)->cents, 5000);
    CHECK_EQ_U64(test, hour_of(NIGHT, DOOR, 13)->receipts, 0);
    CHECK_EQ_I64(test, hour_of(NIGHT, DOOR, 13)->cents, -1400);
    refund.status = MONEY_RECEIPT_VOID;
    put(&refund);
    CHECK_EQ_I64(test, split_of(NIGHT, DOOR, AFTER_MIDNIGHT)->refund_cents, 0);
    CHECK_EQ_I64(test, hour_of(NIGHT, DOOR, 13)->cents, 0);
}

static void t_open_void_and_other_register_receipts_add_nothing(ctest_t *test) {
    bench_given_receipt open_given = {.receipt = 11, .night = NIGHT, .status = MONEY_RECEIPT_OPEN,
                                      .kind = MONEY_RECEIPT_SALE, .reg = MONEY_REG_BAR};
    bench_given_receipt void_given = {.receipt = 12, .night = NIGHT, .status = MONEY_RECEIPT_VOID,
                                      .kind = MONEY_RECEIPT_SALE, .reg = MONEY_REG_DOOR};
    money_sales_receipt open = bench_receipt(&open_given);
    money_sales_receipt voided = bench_receipt(&void_given);
    money_sales_receipt other = sales_shared_bench_sale_at(13, NIGHT, MONEY_REG_OTHER, HOUR_S);
    CHECK(test, sales_shared_bench_open());
    put(&open);
    put(&voided);
    put(&other);
    CHECK_EQ_I64(test, money_sales_shared_night_of(bench_sales(), NIGHT)->other_reg_cents, 1200 + 3400 - 150);
    CHECK_EQ_U64(test, money_sales_shared_night_of(bench_sales(), NIGHT)->open, 1);
    CHECK(test, split_is_zero(split_of(NIGHT, BAR, START_DAY)));
    CHECK(test, split_is_zero(split_of(NIGHT, DOOR, START_DAY)));
    CHECK(test, hours_are_zero(money_sales_shared_night_of(bench_sales(), NIGHT)));
    open = sales_shared_bench_sale_at(11, NIGHT, MONEY_REG_BAR, 3 * HOUR_S);
    put(&open);
    CHECK_EQ_U64(test, hour_of(NIGHT, BAR, 3)->receipts, 1);
    open.status = MONEY_RECEIPT_VOID;
    put(&open);
    CHECK(test, hours_are_zero(money_sales_shared_night_of(bench_sales(), NIGHT)));
    CHECK(test, split_is_zero(split_of(NIGHT, BAR, START_DAY)));
}

static void put_the_december_nights(void) {
    put_cash(&(cash_sale){21, LAST_NOVEMBER_NIGHT, MONEY_REG_BAR, 10 * HOUR_S, 100});
    put_cash(&(cash_sale){22, LAST_NOVEMBER_NIGHT, MONEY_REG_BAR, 13 * HOUR_S, 200});
    put_cash(&(cash_sale){23, MID_DECEMBER_NIGHT, MONEY_REG_BAR, 10 * HOUR_S, 1000});
    put_cash(&(cash_sale){24, MID_DECEMBER_NIGHT, MONEY_REG_BAR, 13 * HOUR_S, 2000});
    put_cash(&(cash_sale){25, LAST_DECEMBER_NIGHT, MONEY_REG_BAR, 10 * HOUR_S, 400});
    put_cash(&(cash_sale){26, LAST_DECEMBER_NIGHT, MONEY_REG_BAR, 13 * HOUR_S, 800});
    put_cash(&(cash_sale){27, MID_DECEMBER_NIGHT, MONEY_REG_DOOR, 14 * HOUR_S, 50});
}

static void t_a_month_takes_the_part_after_midnight_of_the_night_before_it(ctest_t *test) {
    money_sales_shared_month month;
    CHECK(test, sales_shared_bench_open());
    put_the_december_nights();
    CHECK(test, money_sales_shared_month_register(bench_sales(), MONEY_REG_BAR, DECEMBER_FIRST, &month));
    CHECK_EQ_I64(test, month.cash_cents, 200 + 1000 + 2000 + 400);
    CHECK_EQ_I64(test, month.card_cents, 0);
    CHECK_EQ_U64(test, month.nights, 3);
    CHECK(test, money_sales_shared_month_register(bench_sales(), MONEY_REG_BAR, NOVEMBER_FIRST, &month));
    CHECK_EQ_I64(test, month.cash_cents, 100);
    CHECK_EQ_U64(test, month.nights, 1);
    CHECK(test, money_sales_shared_month_register(bench_sales(), MONEY_REG_BAR, JANUARY_FIRST, &month));
    CHECK_EQ_I64(test, month.cash_cents, 800);
    CHECK_EQ_U64(test, month.nights, 1);
    CHECK(test, money_sales_shared_month_register(bench_sales(), MONEY_REG_DOOR, DECEMBER_FIRST, &month));
    CHECK_EQ_I64(test, month.cash_cents, 50);
}

static void t_a_month_sums_tips_and_refunds(ctest_t *test) {
    money_sales_receipt refund = sales_shared_bench_sale_at(31, NIGHT, MONEY_REG_BAR, HOUR_S);
    money_sales_shared_month month;
    CHECK(test, sales_shared_bench_open());
    put(&refund);
    refund.receipt = 32;
    refund.kind = MONEY_RECEIPT_REFUND;
    bench_amounts(&refund, &(bench_cents){300, 0, 0, 0});
    put(&refund);
    CHECK(test, money_sales_shared_month_register(bench_sales(), MONEY_REG_BAR, DECEMBER_FIRST, &month));
    CHECK_EQ_I64(test, month.cash_cents, 1200 - 300);
    CHECK_EQ_I64(test, month.card_cents, 3400);
    CHECK_EQ_I64(test, month.other_cents, 0);
    CHECK_EQ_I64(test, month.tip_cents, 150);
    CHECK_EQ_I64(test, month.refund_cents, 300);
    CHECK_EQ_U64(test, month.nights, 1);
    CHECK_EQ_U64(test, month.reserved, 0);
}

static void t_a_month_without_nights_is_zero(ctest_t *test) {
    money_sales_shared_month month;
    CHECK(test, sales_shared_bench_open());
    memset(&month, 0x5A, sizeof month);
    CHECK(test, money_sales_shared_month_register(bench_sales(), MONEY_REG_DOOR, DECEMBER_FIRST, &month));
    CHECK_EQ_I64(test, month.cash_cents, 0);
    CHECK_EQ_I64(test, month.refund_cents, 0);
    CHECK_EQ_U64(test, month.nights, 0);
}

static void t_a_month_refuses_bad_input(ctest_t *test) {
    money_sales_shared_month month;
    CHECK(test, sales_shared_bench_open());
    put_the_december_nights();
    CHECK(test, !money_sales_shared_month_register(NULL, MONEY_REG_BAR, DECEMBER_FIRST, &month));
    CHECK(test, !money_sales_shared_month_register(bench_sales(), MONEY_REG_BAR, DECEMBER_FIRST, NULL));
    CHECK(test, !money_sales_shared_month_register(bench_sales(), MONEY_REG_OTHER, DECEMBER_FIRST, &month));
    CHECK(test, !money_sales_shared_month_register(bench_sales(), 0, DECEMBER_FIRST, &month));
    CHECK(test, !money_sales_shared_month_register(bench_sales(), MONEY_REG_BAR, DECEMBER_FIRST + 1, &month));
    CHECK(test, !money_sales_shared_month_register(bench_sales(), MONEY_REG_BAR, 0, &month));
    CHECK(test, !money_sales_shared_month_register(bench_sales(), MONEY_REG_BAR, INT32_MIN, &month));
    CHECK(test, !money_sales_shared_month_register(bench_sales(), MONEY_REG_BAR, INT32_MAX, &month));
    CHECK_EQ_I64(test, month.cash_cents, 0);
    CHECK_EQ_U64(test, month.nights, 0);
}

static void t_hours_clamp_at_the_last_bucket_on_the_long_night(ctest_t *test) {
    CHECK(test, sales_shared_bench_open());
    put_cash(&(cash_sale){41, LONG_NIGHT, MONEY_REG_BAR, 0, 10});
    put_cash(&(cash_sale){42, LONG_NIGHT, MONEY_REG_BAR, 23 * HOUR_S + 10, 20});
    put_cash(&(cash_sale){43, LONG_NIGHT, MONEY_REG_BAR, 24 * HOUR_S + 1800, 40});
    put_cash(&(cash_sale){44, SHORT_NIGHT, MONEY_REG_DOOR, 22 * HOUR_S + 100, 80});
    CHECK_EQ_U64(test, money_sales_shared_night_of(bench_sales(), LONG_NIGHT)->receipts, 3);
    CHECK(test, money_sales_shared_night_hours(bench_sales(), LONG_NIGHT, MONEY_REG_BAR, hours));
    CHECK_EQ_U64(test, hours[0].receipts, 1);
    CHECK_EQ_I64(test, hours[0].cents, 10);
    CHECK_EQ_U64(test, hours[LAST_HOUR].receipts, 2);
    CHECK_EQ_I64(test, hours[LAST_HOUR].cents, 60);
    CHECK(test, money_sales_shared_night_hours(bench_sales(), SHORT_NIGHT, MONEY_REG_DOOR, hours));
    CHECK_EQ_U64(test, hours[22].receipts, 1);
    CHECK_EQ_U64(test, hours[LAST_HOUR].receipts, 0);
}

static void t_night_hours_are_zero_for_a_night_without_record(ctest_t *test) {
    CHECK(test, sales_shared_bench_open());
    put_cash(&(cash_sale){51, NIGHT, MONEY_REG_DOOR, 5 * HOUR_S, 600});
    memset(hours, 0x5A, sizeof hours);
    CHECK(test, money_sales_shared_night_hours(bench_sales(), NIGHT + 1, MONEY_REG_DOOR, hours));
    CHECK_EQ_U64(test, hours[0].receipts, 0);
    CHECK_EQ_I64(test, hours[LAST_HOUR].cents, 0);
    CHECK(test, money_sales_shared_night_hours(bench_sales(), NIGHT, MONEY_REG_BAR, hours));
    CHECK_EQ_U64(test, hours[5].receipts, 0);
    CHECK(test, money_sales_shared_night_hours(bench_sales(), NIGHT, MONEY_REG_DOOR, hours));
    CHECK_EQ_U64(test, hours[5].receipts, 1);
    CHECK_EQ_I64(test, hours[5].cents, 600);
    CHECK_EQ_U64(test, hours[5].reserved, 0);
}

static void t_night_hours_refuse_bad_input(ctest_t *test) {
    CHECK(test, sales_shared_bench_open());
    put_cash(&(cash_sale){52, NIGHT, MONEY_REG_DOOR, 5 * HOUR_S, 600});
    memset(hours, 0, sizeof hours);
    CHECK(test, !money_sales_shared_night_hours(NULL, NIGHT, MONEY_REG_DOOR, hours));
    CHECK(test, !money_sales_shared_night_hours(bench_sales(), NIGHT, MONEY_REG_DOOR, NULL));
    CHECK(test, !money_sales_shared_night_hours(bench_sales(), NIGHT, MONEY_REG_OTHER, hours));
    CHECK(test, !money_sales_shared_night_hours(bench_sales(), NIGHT, 0, hours));
    CHECK(test, !money_sales_shared_night_hours(bench_sales(), MONEY_NIGHT_MIN - 1, MONEY_REG_DOOR, hours));
    CHECK(test, !money_sales_shared_night_hours(bench_sales(), MONEY_NIGHT_MAX + 1, MONEY_REG_DOOR, hours));
    CHECK(test, !money_sales_shared_night_hours(bench_sales(), INT32_MIN, MONEY_REG_DOOR, hours));
    CHECK_EQ_U64(test, hours[5].receipts, 0);
}

static void t_hour_receipts_saturate_and_cents_wrap_back_exactly(ctest_t *test) {
    money_sales_shared_night *record;
    CHECK(test, sales_shared_bench_open());
    put_cash(&(cash_sale){61, NIGHT, MONEY_REG_BAR, HOUR_S, 1000});
    record = &bench_sales_to_change()->nights[0];
    record->hours[BAR][1].receipts = UINT16_MAX - 1u;
    record->hours[BAR][1].cents = INT32_MAX - 10;
    put_cash(&(cash_sale){62, NIGHT, MONEY_REG_BAR, HOUR_S, 1000});
    put_cash(&(cash_sale){63, NIGHT, MONEY_REG_BAR, HOUR_S, 1000});
    CHECK_EQ_U64(test, record->hours[BAR][1].receipts, UINT16_MAX);
    put_cash(&(cash_sale){63, NIGHT, MONEY_REG_BAR, 2 * HOUR_S, 1500});
    put_cash(&(cash_sale){62, NIGHT, MONEY_REG_BAR, 2 * HOUR_S, 1500});
    CHECK_EQ_U64(test, record->hours[BAR][1].receipts, UINT16_MAX - 2u);
    CHECK_EQ_I64(test, record->hours[BAR][1].cents, INT32_MAX - 10);
    CHECK_EQ_U64(test, record->hours[BAR][2].receipts, 2);
    CHECK_EQ_I64(test, record->hours[BAR][2].cents, 3000);
}

static void t_a_totals_night_has_no_split(ctest_t *test) {
    CHECK(test, sales_shared_bench_open());
    CHECK_EQ_I64(test, bench_totals(NIGHT, 90000, 30000), EVTEST_OK);
    CHECK(test, split_is_zero(split_of(NIGHT, BAR, START_DAY)));
    CHECK(test, hours_are_zero(money_sales_shared_night_of(bench_sales(), NIGHT)));
    put_cash(&(cash_sale){71, NIGHT, MONEY_REG_BAR, HOUR_S, 250});
    CHECK_EQ_I64(test, split_of(NIGHT, BAR, START_DAY)->cash_cents, 250);
    CHECK_EQ_I64(test, money_sales_shared_night_of(bench_sales(), NIGHT)->bar_cents, 250);
}

CTEST_SUITE("money_sales_shared_split",
    {"receipts_at_23_59_59_and_at_midnight_fall_in_two_parts",
     t_receipts_at_23_59_59_and_at_midnight_fall_in_two_parts},
    {"a_correction_across_midnight_moves_its_part_and_hour", t_a_correction_across_midnight_moves_its_part_and_hour},
    {"a_receipt_fact_with_a_new_time_alone_moves_its_part", t_a_receipt_fact_with_a_new_time_alone_moves_its_part},
    {"refunds_subtract_and_add_their_totals", t_refunds_subtract_and_add_their_totals},
    {"open_void_and_other_register_receipts_add_nothing", t_open_void_and_other_register_receipts_add_nothing},
    {"a_month_takes_the_part_after_midnight_of_the_night_before_it",
     t_a_month_takes_the_part_after_midnight_of_the_night_before_it},
    {"a_month_sums_tips_and_refunds", t_a_month_sums_tips_and_refunds},
    {"a_month_without_nights_is_zero", t_a_month_without_nights_is_zero},
    {"a_month_refuses_bad_input", t_a_month_refuses_bad_input},
    {"hours_clamp_at_the_last_bucket_on_the_long_night", t_hours_clamp_at_the_last_bucket_on_the_long_night},
    {"night_hours_are_zero_for_a_night_without_record", t_night_hours_are_zero_for_a_night_without_record},
    {"night_hours_refuse_bad_input", t_night_hours_refuse_bad_input},
    {"hour_receipts_saturate_and_cents_wrap_back_exactly", t_hour_receipts_saturate_and_cents_wrap_back_exactly},
    {"a_totals_night_has_no_split", t_a_totals_night_has_no_split})
