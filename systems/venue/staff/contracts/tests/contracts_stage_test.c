#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/contracts/tests/contracts_bench.h"

enum { ROWS = 5, SHIFT_MINUTES = 480 };

static staff_schedule_row rows[ROWS];
static staff_schedule_row many[CONTRACTS_BATCH_ROWS + 1];

static int32_t november(void) {
    return contracts_bench_month("2026-11");
}

static int32_t december(void) {
    return contracts_bench_month("2026-12");
}

static void make_rows(const char *first_night, uint16_t count) {
    for (uint16_t index = 0; index < count && index < ROWS; index++) {
        int64_t start = bench_at(first_night, 22, 0) + (int64_t)index * BENCH_DAY;
        uint32_t person = index % 2 == 0 ? BENCH_BEN : BENCH_CAI;
        rows[index] = contracts_bench_row(start, SHIFT_MINUTES, person, (bench_place){BENCH_BAR, 1});
    }
}

static bool stage(int32_t month_day, uint16_t index, uint16_t count) {
    staff_planned planned = {.month_day = month_day, .index = index, .row_count = count};
    return bench_fold_planned(&planned, &rows[index]);
}

static void t_rows_staged_in_order_build_the_month(ctest_t *test) {
    CHECK(test, bench_scene());
    make_rows("2026-11-06", 3);
    CHECK(test, stage(november(), 0, 2));
    CHECK(test, stage(november(), 2, 1));
    CHECK_EQ_U64(test, contracts_bench_book()->n_staged, 3);
    CHECK_EQ_I64(test, contracts_bench_book()->staging_month, november());
    CHECK_EQ_MEM(test, contracts_bench_book()->staging, 3 * sizeof rows[0], rows, 3 * sizeof rows[0]);
    CHECK_EQ_U64(test, contracts_bench_book()->n_rejected, 0);
}

static void t_a_planned_fact_that_does_not_continue_is_counted(ctest_t *test) {
    CHECK(test, bench_scene());
    make_rows("2026-11-06", 4);
    CHECK(test, stage(november(), 0, 2));
    CHECK(test, stage(november(), 3, 1));
    CHECK_EQ_U64(test, contracts_bench_book()->n_rejected, 1);
    CHECK(test, stage(december(), 2, 2));
    CHECK_EQ_U64(test, contracts_bench_book()->n_rejected, 2);
    CHECK_EQ_U64(test, contracts_bench_book()->n_staged, 2);
    CHECK(test, stage(november(), 0, 2));
    CHECK_EQ_U64(test, contracts_bench_book()->n_rejected, 2);
    CHECK(test, stage(november(), 2, 2));
    CHECK_EQ_U64(test, contracts_bench_book()->n_staged, 4);
    CHECK(test, stage(november(), 2, 2));
    CHECK_EQ_U64(test, contracts_bench_book()->n_staged, 4);
    CHECK_EQ_U64(test, contracts_bench_book()->n_rejected, 2);
}

static void t_index_zero_restarts_the_staging(ctest_t *test) {
    CHECK(test, bench_scene());
    make_rows("2026-11-06", 4);
    CHECK(test, stage(november(), 0, 2));
    CHECK(test, stage(november(), 2, 2));
    CHECK(test, stage(december(), 0, 1));
    CHECK_EQ_U64(test, contracts_bench_book()->n_staged, 1);
    CHECK_EQ_I64(test, contracts_bench_book()->staging_month, december());
    CHECK_EQ_U64(test, contracts_bench_book()->staging[1].person, 0);
    CHECK_EQ_I64(test, contracts_bench_book()->staging[3].start_utc, 0);
}

static bool fold_planned_raw(const staff_planned *planned, const staff_schedule_row *tail, uint32_t tail_bytes) {
    static unsigned char payload[512];
    memset(payload, 0, sizeof payload);
    memcpy(payload, planned, sizeof *planned);
    memcpy(payload + sizeof *planned, tail, tail_bytes);
    return bench_fold_into(bench_book_to_change(), STAFF_CONTRACTS_PLANNED_SET, payload,
                           (uint32_t)sizeof *planned + tail_bytes);
}

static void t_a_planned_fact_outside_its_limits_is_counted(ctest_t *test) {
    staff_planned planned = {.month_day = november(), .index = 0, .row_count = 2};
    staff_schedule_row bad[2];
    CHECK(test, bench_scene());
    make_rows("2026-11-06", 2);
    CHECK(test, fold_planned_raw(&planned, rows, sizeof rows[0]));
    planned.row_count = 0;
    CHECK(test, fold_planned_raw(&planned, rows, 0));
    planned.row_count = CONTRACTS_BATCH_ROWS + 1;
    for (unsigned index = 0; index <= CONTRACTS_BATCH_ROWS; index++) many[index] = rows[0];
    CHECK(test, fold_planned_raw(&planned, many, sizeof many));
    planned.row_count = 2;
    planned.month_day = november() + 1;
    CHECK(test, fold_planned_raw(&planned, rows, 2 * sizeof rows[0]));
    planned.month_day = november();
    planned.index = CONTRACTS_STAGING_CAP - 1;
    CHECK(test, fold_planned_raw(&planned, rows, 2 * sizeof rows[0]));
    planned.index = 0;
    memcpy(bad, rows, sizeof bad);
    bad[1].end_utc = bad[1].start_utc;
    CHECK(test, fold_planned_raw(&planned, bad, sizeof bad));
    memcpy(bad, rows, sizeof bad);
    bad[0].start_utc = -5;
    CHECK(test, fold_planned_raw(&planned, bad, sizeof bad));
    CHECK_EQ_U64(test, contracts_bench_book()->n_rejected, 7);
    CHECK_EQ_U64(test, contracts_bench_book()->n_staged, 0);
}

CTEST_SUITE("contracts_stage",
    {"rows_staged_in_order_build_the_month", t_rows_staged_in_order_build_the_month},
    {"a_planned_fact_that_does_not_continue_is_counted", t_a_planned_fact_that_does_not_continue_is_counted},
    {"index_zero_restarts_the_staging", t_index_zero_restarts_the_staging},
    {"a_planned_fact_outside_its_limits_is_counted", t_a_planned_fact_outside_its_limits_is_counted})
