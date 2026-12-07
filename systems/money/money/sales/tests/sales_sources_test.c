#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/sales/tests/sales_bench.h"

static bool marked(int64_t up_to_utc, uint32_t count) {
    return sales_bench_mark(up_to_utc) == EVTEST_OK && sales_bench_count() == count;
}

static void t_totals_then_receipt_drops_the_totals_first(ctest_t *test) {
    money_sales_receipt sale = bench_sale(11, BENCH_NIGHT);
    money_sales_night_totals dropped;
    CHECK(test, sales_bench_open());
    CHECK_EQ_I64(test, bench_store_totals(BENCH_NIGHT, 70000, 28000), EVTEST_OK);
    CHECK_EQ_I64(test, sales_bench_put(&sale), EVTEST_OK);
    CHECK_EQ_U64(test, sales_bench_count(), 3);
    CHECK_EQ_U64(test, sales_bench_kind(0), MONEY_SALES_NIGHT_TOTALS_DROPPED);
    CHECK_EQ_U64(test, sales_bench_kind(1), MONEY_SALES_RECEIPT_SET);
    CHECK(test, bench_figures_follow(2, BENCH_NIGHT));
    CHECK(test, sales_bench_output(0, &dropped, sizeof dropped));
    CHECK_EQ_I64(test, dropped.night, BENCH_NIGHT);
    CHECK_EQ_I64(test, dropped.bar_cents, 70000);
    CHECK_EQ_I64(test, dropped.door_cents, 28000);
    CHECK_EQ_U64(test, bench_part()->nights[0].source, MONEY_SOURCE_RECEIPTS);
    CHECK_EQ_U64(test, bench_part()->nights[0].totals_dropped, 1);
    CHECK_EQ_I64(test, bench_part()->nights[0].bar_cents, 4450);
    CHECK_EQ_I64(test, bench_part()->nights[0].door_cents, 0);
}

static void t_an_open_receipt_also_drops_the_totals(ctest_t *test) {
    money_sales_receipt open = bench_in_state(11, MONEY_RECEIPT_OPEN);
    CHECK(test, sales_bench_open());
    CHECK_EQ_I64(test, bench_store_totals(BENCH_NIGHT, 70000, 28000), EVTEST_OK);
    CHECK_EQ_I64(test, sales_bench_put(&open), EVTEST_OK);
    CHECK_EQ_U64(test, sales_bench_count_of(MONEY_SALES_NIGHT_TOTALS_DROPPED), 1);
    CHECK_EQ_U64(test, sales_bench_count_of(MONEY_SALES_RECEIPT_SET), 1);
    CHECK_EQ_U64(test, bench_part()->nights[0].source, MONEY_SOURCE_RECEIPTS);
    CHECK_EQ_I64(test, bench_part()->nights[0].bar_cents + bench_part()->nights[0].door_cents, 0);
}

static void t_receipt_then_totals_is_refused_has_receipts(ctest_t *test) {
    money_sales_receipt sale = bench_sale(11, BENCH_NIGHT);
    CHECK(test, sales_bench_open());
    CHECK_EQ_I64(test, sales_bench_put(&sale), EVTEST_OK);
    CHECK_EQ_I64(test, bench_store_totals(BENCH_NIGHT, 70000, 28000), EVTEST_OK);
    CHECK_EQ_U64(test, bench_part()->n_rejected, 1);
    CHECK_EQ_I64(test, bench_part()->nights[0].bar_cents, 4450);
    CHECK_EQ_U64(test, bench_part()->nights[0].totals_dropped, 0);
}

static void t_night_totals_for_new_night_in_full_table_is_refused_full(ctest_t *test) {
    CHECK(test, sales_bench_open());
    CHECK(test, bench_fill_nights(BENCH_NIGHT, MONEY_SALES_SHARED_NIGHTS_CAP));
    CHECK_EQ_I64(test, bench_store_totals(BENCH_NIGHT + MONEY_SALES_SHARED_NIGHTS_CAP, 1, 1), EVTEST_OK);
    CHECK_EQ_U64(test, bench_part()->n_rejected, 1);
    CHECK_EQ_I64(test, bench_store_totals(BENCH_NIGHT, 1, 1), EVTEST_OK);
    CHECK_EQ_U64(test, bench_part()->n_rejected, 1);
    CHECK_EQ_I64(test, bench_part()->nights[0].bar_cents, 1);
}

static void t_first_mark_is_a_fact(ctest_t *test) {
    money_sales_mark mark;
    CHECK(test, sales_bench_open());
    CHECK(test, marked(bench_start(BENCH_NIGHT) + 3600, 1));
    CHECK_EQ_U64(test, sales_bench_kind(0), MONEY_SALES_TAKEN_UP_TO);
    CHECK(test, sales_bench_output(0, &mark, sizeof mark));
    CHECK_EQ_I64(test, mark.up_to_utc, bench_start(BENCH_NIGHT) + 3600);
    CHECK_EQ_I64(test, bench_part()->taken_up_to_utc, bench_start(BENCH_NIGHT) + 3600);
}

static void t_mark_step_under_600_s_in_one_night_emits_nothing(ctest_t *test) {
    int64_t first = bench_start(BENCH_NIGHT) + 3600;
    CHECK(test, sales_bench_open());
    CHECK(test, marked(first, 1));
    CHECK(test, marked(first + SALES_TAKEN_STEP_S - 1, 0));
    CHECK_EQ_I64(test, bench_part()->taken_up_to_utc, first);
}

static void t_mark_step_of_600_s_is_a_fact(ctest_t *test) {
    int64_t first = bench_start(BENCH_NIGHT) + 3600;
    CHECK(test, sales_bench_open());
    CHECK(test, marked(first, 1));
    CHECK(test, marked(first + SALES_TAKEN_STEP_S, 1));
    CHECK_EQ_I64(test, bench_part()->taken_up_to_utc, first + SALES_TAKEN_STEP_S);
}

static void t_mark_crossing_a_night_end_under_600_s_is_a_fact(ctest_t *test) {
    int64_t end = bench_start(BENCH_NIGHT + 1);
    CHECK(test, sales_bench_open());
    CHECK(test, marked(end - 100, 1));
    CHECK(test, marked(end, 1));
    CHECK_EQ_I64(test, bench_part()->taken_up_to_utc, end);
}

static void t_earlier_or_equal_mark_emits_nothing(ctest_t *test) {
    int64_t first = bench_start(BENCH_NIGHT) + 3600;
    CHECK(test, sales_bench_open());
    CHECK(test, marked(first, 1));
    CHECK(test, marked(first, 0));
    CHECK(test, marked(first - 7200, 0));
}

static void t_bad_time_refuses_marks_outside_the_valid_range(ctest_t *test) {
    int64_t last_end = bench_start(MONEY_NIGHT_MAX + 1);
    money_sales_rejected rejected;
    CHECK(test, sales_bench_open());
    CHECK(test, marked(0, 1) && bench_refused_with(SALES_REJECT_BAD_TIME));
    CHECK(test, marked(-5, 1) && bench_refused_with(SALES_REJECT_BAD_TIME));
    CHECK(test, marked(last_end, 1) && bench_refused_with(SALES_REJECT_BAD_TIME));
    rejected = bench_rejected_at(0);
    CHECK_EQ_U64(test, rejected.receipt, 0);
    CHECK_EQ_I64(test, rejected.night, 0);
    CHECK_EQ_U64(test, rejected.command, MONEY_SALES_COMMAND_TAKEN_UP_TO);
    CHECK(test, marked(last_end - 1, 1));
    CHECK_EQ_U64(test, sales_bench_kind(0), MONEY_SALES_TAKEN_UP_TO);
    CHECK_EQ_U64(test, bench_part()->n_rejected, 3);
}

CTEST_SUITE("sales_sources",
            {"totals_then_receipt_drops_the_totals_first", t_totals_then_receipt_drops_the_totals_first},
            {"an_open_receipt_also_drops_the_totals", t_an_open_receipt_also_drops_the_totals},
            {"receipt_then_totals_is_refused_has_receipts", t_receipt_then_totals_is_refused_has_receipts},
            {"night_totals_for_new_night_in_full_table_is_refused_full",
             t_night_totals_for_new_night_in_full_table_is_refused_full},
            {"first_mark_is_a_fact", t_first_mark_is_a_fact},
            {"mark_step_under_600_s_in_one_night_emits_nothing", t_mark_step_under_600_s_in_one_night_emits_nothing},
            {"mark_step_of_600_s_is_a_fact", t_mark_step_of_600_s_is_a_fact},
            {"mark_crossing_a_night_end_under_600_s_is_a_fact", t_mark_crossing_a_night_end_under_600_s_is_a_fact},
            {"earlier_or_equal_mark_emits_nothing", t_earlier_or_equal_mark_emits_nothing},
            {"bad_time_refuses_marks_outside_the_valid_range", t_bad_time_refuses_marks_outside_the_valid_range})
