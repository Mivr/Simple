#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/sales/tests/sales_bench.h"

enum { COPY_NIGHTS = 8, FIRST = BENCH_NIGHT - 2, HOUR_S = 3600 };

typedef struct copied_night {
    bool held;
    sales_figures figures;
} copied_night;

static copied_night copy[COPY_NIGHTS];
static sales_figures figures;
static sales_figures again;
static money_sales_shared_sales before;

static void copy_published(void) {
    for (uint32_t index = 0; index < sales_bench_count(); index++) {
        if (!bench_figures_at(index, &figures) || figures.fixed.night < FIRST || figures.fixed.night >= FIRST + COPY_NIGHTS) continue;
        copy[figures.fixed.night - FIRST].held = true;
        copy[figures.fixed.night - FIRST].figures = figures;
    }
}

static bool copy_follows_the_part(void) {
    for (int32_t index = 0; index < COPY_NIGHTS; index++) {
        bool held = money_sales_shared_night_of(bench_part(), FIRST + index) != NULL;
        if (held != copy[index].held) return false;
        if (held && (!sales_night_figures_of(bench_part(), FIRST + index, &figures) ||
                     memcmp(&figures, &copy[index].figures, sizeof figures) != 0)) {
            return false;
        }
    }
    return true;
}

static bool step_put(const money_sales_receipt *receipt) {
    if (sales_bench_put(receipt) != EVTEST_OK) return false;
    copy_published();
    return copy_follows_the_part();
}

static bool step_mark(int64_t up_to_utc) {
    if (sales_bench_mark(up_to_utc) != EVTEST_OK) return false;
    copy_published();
    return copy_follows_the_part();
}

static money_sales_receipt sale_at(uint32_t receipt, int32_t night, uint8_t reg, int64_t hour) {
    money_sales_receipt sale = bench_sale(receipt, night);
    sale.reg = reg;
    sale.complete_utc = bench_start(night) + hour * HOUR_S + 60;
    return sale;
}

static bool receipts_follow(money_sales_receipt *sale, money_sales_receipt *bar, const money_sales_receipt *open) {
    if (!step_put(sale) || !step_put(bar) || !step_put(open)) return false;
    sale->kind = MONEY_RECEIPT_REFUND;
    if (!step_put(sale)) return false;
    bar->night = BENCH_NEXT_NIGHT;
    bar->complete_utc = bench_start(BENCH_NEXT_NIGHT) + 20 * HOUR_S;
    return step_put(bar);
}

static void t_night_figures_follow_each_changed_night(ctest_t *test) {
    money_sales_receipt sale = sale_at(1, BENCH_NIGHT, MONEY_REG_DOOR, 3);
    money_sales_receipt bar = sale_at(2, BENCH_NIGHT, MONEY_REG_BAR, 5);
    money_sales_receipt open = bench_in_state(3, MONEY_RECEIPT_OPEN);
    copied_night *next = &copy[BENCH_NEXT_NIGHT - FIRST];
    CHECK(test, sales_bench_open());
    memset(copy, 0, sizeof copy);
    CHECK_EQ_I64(test, bench_store_totals(BENCH_NEXT_NIGHT, 70000, 28000), EVTEST_OK);
    next->held = sales_night_figures_of(bench_part(), BENCH_NEXT_NIGHT, &next->figures);
    CHECK(test, receipts_follow(&sale, &bar, &open));
    CHECK(test, step_mark(bench_start(BENCH_NIGHT + 1) + 10));
    open.status = MONEY_RECEIPT_VOID;
    CHECK(test, step_put(&open));
    sale.status = MONEY_RECEIPT_OPEN;
    sale.complete_utc = 0;
    CHECK(test, step_put(&sale));
    CHECK(test, step_mark(bench_start(BENCH_NIGHT + 3)));
    CHECK(test, next->figures.fixed.final == 1);
    CHECK_EQ_U64(test, copy[BENCH_NIGHT - FIRST].figures.hours[3].receipts, 0);
}

static void t_the_figures_hold_door_hours_then_bar_hours(ctest_t *test) {
    money_sales_receipt door = sale_at(1, BENCH_NIGHT, MONEY_REG_DOOR, 2);
    money_sales_receipt bar = sale_at(2, BENCH_NIGHT, MONEY_REG_BAR, 5);
    CHECK(test, sales_bench_open());
    CHECK_EQ_I64(test, sales_bench_put(&door), EVTEST_OK);
    CHECK_EQ_I64(test, sales_bench_put(&bar), EVTEST_OK);
    CHECK(test, bench_figures_at(1, &figures));
    CHECK_EQ_I64(test, figures.fixed.night, BENCH_NIGHT);
    CHECK_EQ_U64(test, figures.fixed.source, MONEY_SOURCE_RECEIPTS);
    CHECK_EQ_U64(test, figures.fixed.final, 0);
    CHECK_EQ_U64(test, figures.fixed.hours, MONEY_FIGURE_HOURS);
    CHECK_EQ_U64(test, figures.hours[2].receipts, 1);
    CHECK_EQ_I64(test, figures.hours[2].cents, 4450);
    CHECK_EQ_U64(test, figures.hours[MONEY_SALES_SHARED_HOURS + 5].receipts, 1);
    CHECK_EQ_I64(test, figures.hours[MONEY_SALES_SHARED_HOURS + 5].cents, 4450);
    CHECK_EQ_U64(test, figures.hours[5].receipts + figures.hours[MONEY_SALES_SHARED_HOURS + 2].receipts, 0);
}

static void t_a_receipt_that_changes_no_figure_publishes_nothing_more(ctest_t *test) {
    money_sales_receipt sale = bench_sale(1, BENCH_NIGHT);
    money_sales_receipt open = bench_in_state(2, MONEY_RECEIPT_OPEN);
    money_sales_receipt other = sale_at(3, BENCH_NIGHT, MONEY_REG_OTHER, 4);
    CHECK(test, sales_bench_open());
    CHECK_EQ_I64(test, sales_bench_put(&sale), EVTEST_OK);
    CHECK_EQ_I64(test, sales_bench_put(&open), EVTEST_OK);
    CHECK_EQ_U64(test, sales_bench_count(), 1);
    CHECK_EQ_I64(test, sales_bench_put(&other), EVTEST_OK);
    CHECK_EQ_U64(test, sales_bench_count(), 1);
    open.status = MONEY_RECEIPT_VOID;
    CHECK_EQ_I64(test, sales_bench_put(&open), EVTEST_OK);
    CHECK_EQ_U64(test, sales_bench_count(), 1);
    CHECK_EQ_U64(test, sales_bench_kind(0), MONEY_SALES_RECEIPT_SET);
}

static void t_a_receipt_moved_between_nights_publishes_both_nights(ctest_t *test) {
    money_sales_receipt sale = bench_sale(1, BENCH_NIGHT);
    CHECK(test, sales_bench_open());
    CHECK_EQ_I64(test, sales_bench_put(&sale), EVTEST_OK);
    sale = bench_sale(1, BENCH_NEXT_NIGHT);
    CHECK_EQ_I64(test, sales_bench_put(&sale), EVTEST_OK);
    CHECK_EQ_U64(test, sales_bench_count(), 3);
    CHECK(test, bench_figures_at(1, &figures) && figures.fixed.night == BENCH_NIGHT);
    CHECK(test, bench_figures_follow(1, BENCH_NIGHT));
    CHECK(test, bench_figures_at(2, &figures) && figures.fixed.night == BENCH_NEXT_NIGHT);
    CHECK(test, bench_figures_follow(2, BENCH_NEXT_NIGHT));
}

static void t_figures_of_a_night_without_a_record_follow_the_mark(ctest_t *test) {
    CHECK(test, sales_bench_open());
    CHECK(test, sales_night_figures_of(bench_part(), BENCH_NIGHT, &figures));
    CHECK_EQ_I64(test, figures.fixed.night, BENCH_NIGHT);
    CHECK_EQ_U64(test, figures.fixed.source, MONEY_SOURCE_NONE);
    CHECK_EQ_U64(test, figures.fixed.final, 0);
    CHECK_EQ_U64(test, figures.fixed.hours, MONEY_FIGURE_HOURS);
    CHECK_EQ_I64(test, bench_store_mark(bench_start(BENCH_NIGHT + 1)), EVTEST_OK);
    CHECK(test, sales_night_figures_of(bench_part(), BENCH_NIGHT, &figures));
    CHECK_EQ_U64(test, figures.fixed.final, 1);
    CHECK(test, sales_night_figures_of(bench_part(), BENCH_NIGHT + 1, &figures));
    CHECK_EQ_U64(test, figures.fixed.final, 0);
    for (uint32_t index = 0; index < MONEY_FIGURE_HOURS; index++) CHECK_EQ_U64(test, figures.hours[index].receipts, 0);
}

static void t_figures_of_a_night_outside_the_range_are_refused(ctest_t *test) {
    CHECK(test, sales_bench_open());
    memset(&figures, 0xAB, sizeof figures);
    CHECK(test, !sales_night_figures_of(bench_part(), MONEY_NIGHT_MIN - 1, &figures));
    CHECK_EQ_U64(test, figures.fixed.hours, 0);
    CHECK(test, !sales_night_figures_of(bench_part(), MONEY_NIGHT_MAX + 1, &figures));
    CHECK(test, !sales_night_figures_of(NULL, BENCH_NIGHT, &figures));
    CHECK(test, !sales_night_figures_of(bench_part(), BENCH_NIGHT, NULL));
    CHECK(test, sales_night_figures_of(bench_part(), MONEY_NIGHT_MIN, &figures));
    CHECK(test, sales_night_figures_of(bench_part(), MONEY_NIGHT_MAX, &figures));
}

static void t_a_totals_night_is_final_whatever_the_mark(ctest_t *test) {
    CHECK(test, sales_bench_open());
    CHECK_EQ_I64(test, bench_store_totals(BENCH_NIGHT, 5, 6), EVTEST_OK);
    CHECK(test, sales_night_figures_of(bench_part(), BENCH_NIGHT, &figures));
    CHECK_EQ_U64(test, figures.fixed.source, MONEY_SOURCE_TOTALS);
    CHECK_EQ_U64(test, figures.fixed.final, 1);
}

static void t_figures_of_one_part_and_night_are_the_same_bytes(ctest_t *test) {
    money_sales_receipt sale = sale_at(1, BENCH_NIGHT, MONEY_REG_DOOR, 7);
    CHECK(test, sales_bench_open());
    CHECK_EQ_I64(test, sales_bench_put(&sale), EVTEST_OK);
    memcpy(&before, bench_part(), sizeof before);
    CHECK(test, sales_night_figures_of(&before, BENCH_NIGHT, &figures));
    CHECK(test, sales_night_figures_of(&before, BENCH_NIGHT, &again));
    CHECK_EQ_MEM(test, &figures, sizeof figures, &again, sizeof again);
    CHECK_EQ_MEM(test, &before, sizeof before, bench_part(), sizeof before);
    CHECK(test, bench_figures_follow(1, BENCH_NIGHT));
}

static void t_a_refused_step_publishes_nothing_and_changes_nothing(ctest_t *test) {
    money_sales_receipt sale = bench_sale(1, BENCH_NIGHT);
    CHECK(test, sales_bench_open());
    memcpy(&before, bench_part(), sizeof before);
    sales_bench_refusing(true);
    CHECK_EQ_I64(test, sales_bench_put(&sale), EVTEST_REFUSED);
    CHECK_EQ_MEM(test, bench_part(), sizeof before, &before, sizeof before);
    sales_bench_refusing(false);
    CHECK_EQ_I64(test, sales_bench_put(&sale), EVTEST_OK);
    CHECK_EQ_U64(test, sales_bench_count(), 2);
    CHECK(test, bench_figures_follow(1, BENCH_NIGHT));
}

CTEST_SUITE("sales_figures",
            {"night_figures_follow_each_changed_night", t_night_figures_follow_each_changed_night},
            {"the_figures_hold_door_hours_then_bar_hours", t_the_figures_hold_door_hours_then_bar_hours},
            {"a_receipt_that_changes_no_figure_publishes_nothing_more",
             t_a_receipt_that_changes_no_figure_publishes_nothing_more},
            {"a_receipt_moved_between_nights_publishes_both_nights",
             t_a_receipt_moved_between_nights_publishes_both_nights},
            {"figures_of_a_night_without_a_record_follow_the_mark", t_figures_of_a_night_without_a_record_follow_the_mark},
            {"figures_of_a_night_outside_the_range_are_refused", t_figures_of_a_night_outside_the_range_are_refused},
            {"a_totals_night_is_final_whatever_the_mark", t_a_totals_night_is_final_whatever_the_mark},
            {"figures_of_one_part_and_night_are_the_same_bytes", t_figures_of_one_part_and_night_are_the_same_bytes},
            {"a_refused_step_publishes_nothing_and_changes_nothing",
             t_a_refused_step_publishes_nothing_and_changes_nothing})
