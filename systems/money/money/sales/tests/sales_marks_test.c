#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/sales/tests/sales_bench.h"
#include "systems/money/money/sales/tests/sales_direct.h"

enum { MANY_NIGHTS = 100, FIRST_MANY = 20000 };

static sales_figures figures;
static money_sales_shared_sales image;
static direct_sink sink;

static bool put_one_per_night(int32_t first, uint32_t count) {
    memset(&image, 0, sizeof image);
    for (uint32_t index = 0; index < count; index++) {
        money_sales_receipt sale = bench_sale(index + 1u, first + (int32_t)index);
        direct_fold(&image, MONEY_SALES_RECEIPT_SET, &sale, sizeof sale);
    }
    return sales_bench_preset(&image);
}

static int32_t night_at(uint32_t index) {
    return bench_figures_at(index, &figures) ? figures.fixed.night : 0;
}

static void t_a_mark_past_a_night_end_publishes_the_night_final(ctest_t *test) {
    money_sales_receipt sale = bench_sale(1, BENCH_NIGHT);
    CHECK(test, sales_bench_open());
    CHECK_EQ_I64(test, sales_bench_put(&sale), EVTEST_OK);
    CHECK_EQ_I64(test, sales_bench_mark(bench_start(BENCH_NIGHT + 1)), EVTEST_OK);
    CHECK_EQ_U64(test, sales_bench_count(), 2);
    CHECK_EQ_U64(test, sales_bench_kind(0), MONEY_SALES_TAKEN_UP_TO);
    CHECK(test, bench_figures_at(1, &figures));
    CHECK_EQ_I64(test, figures.fixed.night, BENCH_NIGHT);
    CHECK_EQ_U64(test, figures.fixed.final, 1);
    CHECK(test, bench_figures_follow(1, BENCH_NIGHT));
}

static void t_a_mark_within_a_night_publishes_only_the_mark(ctest_t *test) {
    money_sales_receipt sale = bench_sale(1, BENCH_NIGHT);
    CHECK(test, sales_bench_open());
    CHECK_EQ_I64(test, sales_bench_put(&sale), EVTEST_OK);
    CHECK_EQ_I64(test, sales_bench_mark(bench_start(BENCH_NIGHT + 1) - 1), EVTEST_OK);
    CHECK_EQ_U64(test, sales_bench_count(), 1);
    CHECK_EQ_I64(test, sales_bench_mark(bench_start(BENCH_NIGHT + 1)), EVTEST_OK);
    CHECK_EQ_U64(test, sales_bench_count(), 2);
    CHECK_EQ_I64(test, sales_bench_mark(bench_start(BENCH_NIGHT + 2) - 1), EVTEST_OK);
    CHECK_EQ_U64(test, sales_bench_count(), 1);
}

static void t_a_mark_over_several_nights_publishes_each_in_order(ctest_t *test) {
    CHECK(test, sales_bench_open());
    CHECK(test, put_one_per_night(BENCH_NIGHT, 4));
    CHECK_EQ_I64(test, bench_store_totals(BENCH_NIGHT + 5, 1, 2), EVTEST_OK);
    CHECK_EQ_I64(test, sales_bench_mark(bench_start(BENCH_NIGHT + 3)), EVTEST_OK);
    CHECK_EQ_U64(test, sales_bench_count(), 4);
    CHECK_EQ_I64(test, night_at(1), BENCH_NIGHT);
    CHECK_EQ_I64(test, night_at(2), BENCH_NIGHT + 1);
    CHECK_EQ_I64(test, night_at(3), BENCH_NIGHT + 2);
    CHECK(test, bench_figures_follow(3, BENCH_NIGHT + 2));
    CHECK_EQ_I64(test, sales_bench_mark(bench_start(BENCH_NIGHT + 7)), EVTEST_OK);
    CHECK_EQ_U64(test, sales_bench_count(), 2);
    CHECK_EQ_I64(test, night_at(1), BENCH_NIGHT + 3);
}

static void t_a_mark_over_more_than_64_nights_publishes_the_latest_64(ctest_t *test) {
    CHECK(test, sales_bench_open());
    CHECK(test, put_one_per_night(FIRST_MANY, MANY_NIGHTS));
    CHECK_EQ_I64(test, sales_bench_mark(bench_start(FIRST_MANY + MANY_NIGHTS)), EVTEST_OK);
    CHECK_EQ_U64(test, sales_bench_count(), 1 + SALES_FIGURES_PER_MARK);
    CHECK_EQ_I64(test, night_at(1), FIRST_MANY + MANY_NIGHTS - SALES_FIGURES_PER_MARK);
    CHECK_EQ_I64(test, night_at(SALES_FIGURES_PER_MARK), FIRST_MANY + MANY_NIGHTS - 1);
    CHECK(test, bench_figures_follow(SALES_FIGURES_PER_MARK, FIRST_MANY + MANY_NIGHTS - 1));
    CHECK_EQ_U64(test, sales_bench_count_of(MONEY_SALES_NIGHT_FIGURES), SALES_FIGURES_PER_MARK);
}

static void t_a_mark_over_exactly_64_nights_publishes_them_all(ctest_t *test) {
    CHECK(test, sales_bench_open());
    CHECK(test, put_one_per_night(FIRST_MANY, SALES_FIGURES_PER_MARK));
    CHECK_EQ_I64(test, sales_bench_mark(bench_start(FIRST_MANY + MANY_NIGHTS)), EVTEST_OK);
    CHECK_EQ_U64(test, sales_bench_count_of(MONEY_SALES_NIGHT_FIGURES), SALES_FIGURES_PER_MARK);
    CHECK_EQ_I64(test, night_at(1), FIRST_MANY);
}

static void t_a_full_table_of_nights_turned_final_stays_within_the_bound(ctest_t *test) {
    CHECK(test, sales_bench_open());
    CHECK(test, put_one_per_night(FIRST_MANY, MONEY_SALES_SHARED_NIGHTS_CAP));
    direct_mark(bench_part(), bench_start(MONEY_NIGHT_MAX), &sink);
    CHECK(test, direct_outputs_valid(&sink));
    CHECK_EQ_U64(test, direct_count_of(&sink, MONEY_SALES_NIGHT_FIGURES), SALES_FIGURES_PER_MARK);
    CHECK_EQ_I64(test, sales_bench_mark(bench_start(MONEY_NIGHT_MAX)), EVTEST_OK);
    CHECK_EQ_U64(test, sales_bench_count(), 1 + SALES_FIGURES_PER_MARK);
}

static void t_a_receipt_after_the_mark_is_published_final(ctest_t *test) {
    money_sales_receipt sale = bench_sale(1, BENCH_NIGHT);
    CHECK(test, sales_bench_open());
    CHECK_EQ_I64(test, bench_store_mark(bench_start(BENCH_NIGHT + 2)), EVTEST_OK);
    CHECK_EQ_I64(test, sales_bench_put(&sale), EVTEST_OK);
    CHECK(test, bench_figures_at(1, &figures));
    CHECK_EQ_U64(test, figures.fixed.final, 1);
    CHECK(test, bench_figures_follow(1, BENCH_NIGHT));
}

static void t_a_late_receipt_on_a_totals_night_publishes_it_not_final(ctest_t *test) {
    money_sales_receipt sale = bench_sale(1, BENCH_NIGHT);
    CHECK(test, sales_bench_open());
    CHECK_EQ_I64(test, bench_store_totals(BENCH_NIGHT, 1000, 2000), EVTEST_OK);
    CHECK_EQ_I64(test, sales_bench_put(&sale), EVTEST_OK);
    CHECK(test, bench_figures_at(2, &figures));
    CHECK_EQ_U64(test, figures.fixed.source, MONEY_SOURCE_RECEIPTS);
    CHECK_EQ_U64(test, figures.fixed.final, 0);
    CHECK_EQ_I64(test, sales_bench_mark(bench_start(BENCH_NIGHT + 1)), EVTEST_OK);
    CHECK(test, bench_figures_at(1, &figures) && figures.fixed.final == 1);
}

CTEST_SUITE("sales_marks",
            {"a_mark_past_a_night_end_publishes_the_night_final", t_a_mark_past_a_night_end_publishes_the_night_final},
            {"a_mark_within_a_night_publishes_only_the_mark", t_a_mark_within_a_night_publishes_only_the_mark},
            {"a_mark_over_several_nights_publishes_each_in_order", t_a_mark_over_several_nights_publishes_each_in_order},
            {"a_mark_over_more_than_64_nights_publishes_the_latest_64",
             t_a_mark_over_more_than_64_nights_publishes_the_latest_64},
            {"a_mark_over_exactly_64_nights_publishes_them_all", t_a_mark_over_exactly_64_nights_publishes_them_all},
            {"a_full_table_of_nights_turned_final_stays_within_the_bound",
             t_a_full_table_of_nights_turned_final_stays_within_the_bound},
            {"a_receipt_after_the_mark_is_published_final", t_a_receipt_after_the_mark_is_published_final},
            {"a_late_receipt_on_a_totals_night_publishes_it_not_final",
             t_a_late_receipt_on_a_totals_night_publishes_it_not_final})
