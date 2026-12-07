#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/sales/tests/sales_bench.h"
#include "systems/money/money/sales/tests/sales_direct.h"

enum { HOUR_S = 3600, LAST_SECOND_HOUR = 23 };

static money_sales_shared_sales image;
static money_sales_shared_sales live;
static sales_figures figures;
static direct_sink sink;

static money_sales_shared_night *add_night(int32_t night, uint8_t source) {
    money_sales_shared_night *record = &image.nights[image.n_nights++];
    record->night = night;
    record->source = source;
    return record;
}

static void start_image(void) {
    memset(&image, 0, sizeof image);
}

static money_sales_receipt door_sale_at(uint32_t receipt, int32_t hour) {
    money_sales_receipt sale = bench_sale(receipt, BENCH_NIGHT);
    sale.reg = MONEY_REG_DOOR;
    sale.complete_utc = bench_start(BENCH_NIGHT) + hour * HOUR_S + 30;
    return sale;
}

static void t_stored_fold_outside_the_array_changes_nothing_in_a_full_state(ctest_t *test) {
    money_sales_receipt outside = bench_sale(77, INT32_MAX);
    money_sales_receipt held = bench_sale(78, BENCH_NIGHT);
    CHECK(test, sales_bench_open());
    CHECK(test, bench_fill_nights(BENCH_NIGHT, MONEY_SALES_SHARED_NIGHTS_CAP));
    CHECK_EQ_I64(test, bench_store_receipt(&outside), EVTEST_OK);
    CHECK_EQ_I64(test, bench_store_totals(INT32_MIN, 1, 1), EVTEST_OK);
    CHECK_EQ_U64(test, bench_part()->n_rejected, 2);
    CHECK_EQ_U64(test, bench_part()->n_nights, MONEY_SALES_SHARED_NIGHTS_CAP);
    outside.night = BENCH_NIGHT - 1;
    outside.complete_utc = bench_start(BENCH_NIGHT - 1) + 60;
    CHECK_EQ_I64(test, sales_bench_put(&outside), EVTEST_OK);
    CHECK(test, bench_refused_with(MONEY_SALES_REJECT_FULL));
    CHECK_EQ_I64(test, sales_bench_put(&held), EVTEST_OK);
    CHECK_EQ_U64(test, sales_bench_count(), 3);
    CHECK(test, bench_figures_follow(2, BENCH_NIGHT));
}

static void t_a_put_on_a_stored_count_past_the_array_is_refused_full(ctest_t *test) {
    money_sales_receipt fresh = bench_sale(5, BENCH_NIGHT + 600);
    money_sales_receipt held = bench_sale(6, BENCH_NIGHT);
    start_image();
    for (int32_t index = 0; index < MONEY_SALES_SHARED_NIGHTS_CAP; index++) (void)add_night(BENCH_NIGHT - 500 + index, 1);
    image.n_nights = UINT32_MAX;
    CHECK(test, sales_bench_open() && sales_bench_preset(&image));
    CHECK_EQ_I64(test, sales_bench_put(&fresh), EVTEST_OK);
    CHECK(test, bench_refused_with(MONEY_SALES_REJECT_FULL));
    CHECK_EQ_I64(test, sales_bench_put(&held), EVTEST_OK);
    CHECK_EQ_U64(test, sales_bench_kind(0), MONEY_SALES_RECEIPT_SET);
    direct_mark(bench_part(), bench_start(MONEY_NIGHT_MAX), &sink);
    CHECK(test, direct_outputs_valid(&sink));
    CHECK_EQ_U64(test, direct_count_of(&sink, MONEY_SALES_NIGHT_FIGURES), SALES_FIGURES_PER_MARK);
}

static void t_a_mark_on_a_stored_mark_past_the_limit_is_compared_safely(ctest_t *test) {
    int64_t mark = bench_start(BENCH_NIGHT) + 1000;
    start_image();
    image.taken_up_to_utc = INT64_MIN;
    direct_mark(&image, mark, &sink);
    CHECK_EQ_U64(test, sink.commits, 1);
    image.taken_up_to_utc = mark - SALES_TAKEN_STEP_S + 1;
    direct_mark(&image, mark, &sink);
    CHECK_EQ_U64(test, sink.commits, 0);
    image.taken_up_to_utc = -1;
    direct_mark(&image, mark, &sink);
    CHECK_EQ_U64(test, sink.commits, 1);
    image.taken_up_to_utc = INT64_MIN + 1;
    direct_mark(&image, 1, &sink);
    CHECK_EQ_U64(test, sink.commits, 1);
    image.taken_up_to_utc = INT64_MAX;
    direct_mark(&image, mark, &sink);
    CHECK_EQ_U64(test, sink.commits, 0);
    CHECK(test, direct_outputs_valid(&sink));
}

static void t_a_sale_on_a_stored_hour_past_the_limit_wraps_as_the_fold(ctest_t *test) {
    money_sales_receipt sale = door_sale_at(1, 4);
    money_sales_shared_night *night;
    start_image();
    night = add_night(BENCH_NIGHT, MONEY_SOURCE_RECEIPTS);
    night->hours[MONEY_SALES_SHARED_LANE_DOOR][4] = (money_sales_hour){.receipts = UINT16_MAX, .cents = INT32_MAX};
    night->hours[MONEY_SALES_SHARED_LANE_BAR][4] = (money_sales_hour){.receipts = 3, .reserved = 9, .cents = INT32_MIN};
    CHECK(test, sales_bench_open() && sales_bench_preset(&image));
    CHECK_EQ_I64(test, sales_bench_put(&sale), EVTEST_OK);
    CHECK(test, bench_figures_at(1, &figures));
    CHECK_EQ_U64(test, figures.hours[4].receipts, UINT16_MAX);
    CHECK_EQ_I64(test, figures.hours[4].cents, (int32_t)((uint32_t)INT32_MAX + 4450u));
    CHECK_EQ_U64(test, figures.hours[MONEY_SALES_SHARED_HOURS + 4].reserved, 0);
    CHECK_EQ_I64(test, figures.hours[MONEY_SALES_SHARED_HOURS + 4].cents, INT32_MIN);
    CHECK(test, bench_figures_follow(1, BENCH_NIGHT));
}

static void t_a_withdrawal_of_a_stored_kept_record_at_the_limits_is_checked(ctest_t *test) {
    money_sales_receipt sale = door_sale_at(9, LAST_SECOND_HOUR);
    money_sales_shared_kept *kept = &image.kept[0];
    start_image();
    (void)add_night(BENCH_NIGHT, MONEY_SOURCE_RECEIPTS);
    *kept = (money_sales_shared_kept){.receipt = 9, .night = BENCH_NIGHT, .complete_utc = INT64_MAX, .cash_cents = INT32_MAX,
                                      .card_cents = INT32_MAX, .other_cents = INT32_MAX, .tip_cents = INT32_MIN,
                                      .reg = MONEY_REG_DOOR, .status = MONEY_RECEIPT_COMPLETE, .kind = 7};
    image.n_kept = 1;
    CHECK(test, sales_bench_open() && sales_bench_preset(&image));
    CHECK_EQ_I64(test, sales_bench_put(&sale), EVTEST_OK);
    CHECK_EQ_U64(test, sales_bench_count(), 2);
    CHECK(test, bench_figures_follow(1, BENCH_NIGHT));
    CHECK(test, bench_figures_at(1, &figures));
    CHECK_EQ_U64(test, figures.hours[LAST_SECOND_HOUR].receipts, 1);
}

static void t_a_stored_complete_record_without_a_time_withdraws_nothing(ctest_t *test) {
    money_sales_receipt sale = door_sale_at(9, 3);
    money_sales_shared_night *night;
    start_image();
    night = add_night(BENCH_NIGHT, MONEY_SOURCE_RECEIPTS);
    night->hours[MONEY_SALES_SHARED_LANE_DOOR][0] = (money_sales_hour){.receipts = 1, .cents = 5000};
    image.kept[0] = (money_sales_shared_kept){.receipt = 9, .night = BENCH_NIGHT, .cash_cents = 5000, .reg = MONEY_REG_DOOR,
                                              .status = MONEY_RECEIPT_COMPLETE, .kind = MONEY_RECEIPT_SALE};
    image.n_kept = 1;
    CHECK(test, sales_bench_open() && sales_bench_preset(&image));
    CHECK_EQ_I64(test, sales_bench_put(&sale), EVTEST_OK);
    CHECK(test, bench_figures_follow(1, BENCH_NIGHT));
    CHECK(test, bench_figures_at(1, &figures));
    CHECK_EQ_U64(test, figures.hours[0].receipts, 1);
    CHECK_EQ_I64(test, figures.hours[0].cents, 5000);
    CHECK_EQ_U64(test, figures.hours[3].receipts, 1);
}

static void t_stored_totals_past_the_range_are_dropped_within_it(ctest_t *test) {
    money_sales_receipt sale = bench_sale(1, BENCH_NIGHT);
    money_sales_shared_night *night;
    money_sales_night_totals dropped;
    start_image();
    night = add_night(BENCH_NIGHT, MONEY_SOURCE_TOTALS);
    night->bar_cents = INT64_MAX;
    night->door_cents = INT64_MIN;
    CHECK(test, sales_bench_open() && sales_bench_preset(&image));
    CHECK_EQ_I64(test, sales_bench_put(&sale), EVTEST_OK);
    CHECK(test, sales_bench_output(0, &dropped, sizeof dropped));
    CHECK_EQ_I64(test, dropped.bar_cents, MONEY_NIGHT_MAX_CENTS);
    CHECK_EQ_I64(test, dropped.door_cents, 0);
    CHECK(test, bench_figures_follow(2, BENCH_NIGHT));
}

static void t_a_stored_source_outside_the_range_is_published_as_none(ctest_t *test) {
    money_sales_shared_night *night;
    start_image();
    night = add_night(BENCH_NIGHT, 9);
    night->hours[MONEY_SALES_SHARED_LANE_DOOR][0].reserved = UINT16_MAX;
    image.taken_up_to_utc = bench_start(BENCH_NIGHT + 1) - 1;
    CHECK(test, sales_night_figures_of(&image, BENCH_NIGHT, &figures));
    CHECK_EQ_U64(test, figures.fixed.source, MONEY_SOURCE_NONE);
    CHECK_EQ_U64(test, figures.hours[0].reserved, 0);
    CHECK(test, sales_bench_open() && sales_bench_preset(&image));
    CHECK_EQ_I64(test, sales_bench_mark(bench_start(BENCH_NIGHT + 1)), EVTEST_OK);
    CHECK_EQ_U64(test, sales_bench_count(), 2);
    CHECK(test, bench_figures_at(1, &figures) && figures.fixed.final == 1 && figures.fixed.source == 0);
}

static void t_a_stored_frozen_night_at_the_limits_is_compared_safely(ctest_t *test) {
    money_sales_receipt sale = bench_sale(1, MONEY_NIGHT_MAX);
    start_image();
    image.frozen_up_to_night = INT32_MAX;
    direct_put(&image, &sale, &sink);
    CHECK(test, sink.commits == 1 && sink.bytes[0][offsetof(money_sales_rejected, reason)] == 5);
    image.frozen_up_to_night = INT32_MIN;
    sale.night = MONEY_NIGHT_MIN;
    sale.complete_utc = bench_start(MONEY_NIGHT_MIN) + 10;
    direct_put(&image, &sale, &sink);
    CHECK(test, direct_outputs_valid(&sink));
    CHECK_EQ_U64(test, direct_count_of(&sink, MONEY_SALES_RECEIPT_SET), 1);
}

static void t_stored_nights_out_of_order_are_walked_once_each(ctest_t *test) {
    start_image();
    (void)add_night(BENCH_NIGHT + 2, MONEY_SOURCE_RECEIPTS);
    (void)add_night(BENCH_NIGHT, MONEY_SOURCE_RECEIPTS);
    (void)add_night(BENCH_NIGHT + 2, MONEY_SOURCE_RECEIPTS);
    (void)add_night(INT32_MIN, MONEY_SOURCE_RECEIPTS);
    (void)add_night(BENCH_NIGHT + 3, MONEY_SOURCE_RECEIPTS);
    direct_mark(&image, bench_start(BENCH_NIGHT + 10), &sink);
    CHECK(test, direct_outputs_valid(&sink));
    CHECK_EQ_U64(test, direct_count_of(&sink, MONEY_SALES_NIGHT_FIGURES), 2);
}

static void t_a_kept_record_of_a_night_out_of_range_is_withdrawn_from_none(ctest_t *test) {
    money_sales_receipt sale = bench_sale(4, BENCH_NIGHT);
    start_image();
    image.kept[7] = (money_sales_shared_kept){.receipt = 4, .night = INT32_MIN, .complete_utc = INT64_MIN,
                                              .reg = MONEY_REG_BAR, .status = MONEY_RECEIPT_COMPLETE, .kind = 1};
    direct_put(&image, &sale, &sink);
    CHECK(test, direct_outputs_valid(&sink));
    CHECK_EQ_U64(test, sink.commits, 2);
    CHECK_EQ_U64(test, direct_count_of(&sink, MONEY_SALES_NIGHT_FIGURES), 1);
}

static void t_refold_gives_the_same_state(ctest_t *test) {
    money_sales_receipt sale = bench_sale(1, BENCH_NIGHT);
    money_sales_receipt moved = bench_sale(1, BENCH_NEXT_NIGHT);
    CHECK(test, sales_bench_open());
    CHECK_EQ_I64(test, bench_store_totals(BENCH_NEXT_NIGHT, 9, 9), EVTEST_OK);
    CHECK_EQ_I64(test, sales_bench_put(&sale), EVTEST_OK);
    CHECK_EQ_I64(test, sales_bench_mark(bench_start(BENCH_NIGHT + 1)), EVTEST_OK);
    CHECK_EQ_I64(test, sales_bench_put(&moved), EVTEST_OK);
    memcpy(&live, bench_part(), sizeof live);
    CHECK_EQ_I64(test, evtest_kit_refold(sales_bench_kit()), EVTEST_OK);
    CHECK_EQ_MEM(test, bench_part(), sizeof live, &live, sizeof live);
}

static void t_the_head_time_decides_nothing(ctest_t *test) {
    money_sales_receipt sale = bench_sale(1, BENCH_NIGHT);
    CHECK(test, sales_bench_open());
    CHECK_EQ_I64(test, sales_bench_put_at(&sale, INT64_MIN), EVTEST_OK);
    CHECK_EQ_U64(test, sales_bench_count(), 2);
    sale.receipt = 2;
    CHECK_EQ_I64(test, sales_bench_put_at(&sale, 0), EVTEST_OK);
    CHECK_EQ_U64(test, sales_bench_count(), 2);
    CHECK(test, bench_figures_follow(1, BENCH_NIGHT));
}

CTEST_SUITE("sales_stored",
            {"stored_fold_outside_the_array_changes_nothing_in_a_full_state",
             t_stored_fold_outside_the_array_changes_nothing_in_a_full_state},
            {"a_put_on_a_stored_count_past_the_array_is_refused_full",
             t_a_put_on_a_stored_count_past_the_array_is_refused_full},
            {"a_mark_on_a_stored_mark_past_the_limit_is_compared_safely",
             t_a_mark_on_a_stored_mark_past_the_limit_is_compared_safely},
            {"a_sale_on_a_stored_hour_past_the_limit_wraps_as_the_fold",
             t_a_sale_on_a_stored_hour_past_the_limit_wraps_as_the_fold},
            {"a_withdrawal_of_a_stored_kept_record_at_the_limits_is_checked",
             t_a_withdrawal_of_a_stored_kept_record_at_the_limits_is_checked},
            {"a_stored_complete_record_without_a_time_withdraws_nothing",
             t_a_stored_complete_record_without_a_time_withdraws_nothing},
            {"stored_totals_past_the_range_are_dropped_within_it", t_stored_totals_past_the_range_are_dropped_within_it},
            {"a_stored_source_outside_the_range_is_published_as_none",
             t_a_stored_source_outside_the_range_is_published_as_none},
            {"a_stored_frozen_night_at_the_limits_is_compared_safely",
             t_a_stored_frozen_night_at_the_limits_is_compared_safely},
            {"stored_nights_out_of_order_are_walked_once_each", t_stored_nights_out_of_order_are_walked_once_each},
            {"a_kept_record_of_a_night_out_of_range_is_withdrawn_from_none",
             t_a_kept_record_of_a_night_out_of_range_is_withdrawn_from_none},
            {"refold_gives_the_same_state", t_refold_gives_the_same_state},
            {"the_head_time_decides_nothing", t_the_head_time_decides_nothing})
