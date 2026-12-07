#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/declare/tests/declare_bench.h"

enum { TOOLS = 3 };

static declare_progress extreme;
static declare_progress before;

static void t_a_stored_verdict_with_extreme_values_marks_only_its_row(ctest_t *test) {
    endpoints_verdict verdict;
    declare_row row;
    CHECK(test, bench_begin(BENCH_SMALL));
    CHECK(test, bench_sent_row(0, &row, NULL));
    memset(&verdict, 0, sizeof verdict);
    memset(verdict.hash, 0xFF, sizeof verdict.hash);
    verdict.verdict = UINT8_MAX;
    verdict.generation = UINT32_MAX;
    verdict.address = row.address;
    verdict.row_kind = DECLARE_TOOL;
    verdict.row = 0;
    memcpy(&before, bench_progress(), sizeof before);
    CHECK_EQ_I64(test, declare_bench_fold_stored(BENCH_VERDICT, &verdict, sizeof verdict), EVTEST_OK);
    CHECK(test, bench_same_progress(&before));
    memcpy(verdict.hash, row.hash, DECLARE_HASH_BYTES);
    CHECK_EQ_I64(test, declare_bench_fold_stored(BENCH_VERDICT, &verdict, sizeof verdict), EVTEST_OK);
    CHECK_EQ_U64(test, bench_wait(DECLARE_TOOL, 0)->seen, 1);
    CHECK_EQ_U64(test, bench_wait(DECLARE_TOOL, 0)->accepted, 0);
}

static void t_a_stored_row_with_extreme_fields_marks_nothing(ctest_t *test) {
    declare_row row;
    CHECK(test, bench_begin(BENCH_SMALL));
    memcpy(&before, bench_progress(), sizeof before);
    memset(&row, 0, sizeof row);
    memset(row.hash, 0xFF, sizeof row.hash);
    row.address = (call_address){UINT16_MAX, UINT16_MAX};
    row.row_kind = UINT8_MAX;
    row.row = UINT16_MAX;
    CHECK_EQ_I64(test, bench_routed_row(&row), EVTEST_OK);
    row.address = bench_own();
    CHECK_EQ_I64(test, bench_routed_row(&row), EVTEST_OK);
    CHECK(test, bench_same_progress(&before));
}

static void t_a_stored_row_at_the_last_index_of_a_table_is_marked_sent(ctest_t *test) {
    declare_row row;
    memset(&row, 0, sizeof row);
    row.address = bench_own();
    row.row_kind = DECLARE_ACTION;
    row.row = DECLARE_ROW_MAX;
    CHECK(test, declare_bench_open(BENCH_SMALL, bench_own()));
    CHECK_EQ_I64(test, bench_routed_row(&row), EVTEST_OK);
    CHECK_EQ_U64(test, bench_wait(DECLARE_ACTION, DECLARE_ROW_MAX)->sent, 1);
    CHECK_EQ_U64(test, bench_wait(DECLARE_ACTION, DECLARE_ROW_MAX - 1)->sent, 0);
}

static void t_a_state_at_its_extremes_is_stepped_without_a_fault(ctest_t *test) {
    CHECK(test, bench_begin(BENCH_SMALL));
    memcpy(&extreme, bench_progress(), sizeof extreme);
    for (uint32_t place = 0; place < DECLARE_PLACES; place++) {
        memset(&extreme.rows[place], 0xFF, sizeof extreme.rows[place]);
        extreme.rows[place].left_s = place % 2u == 0u ? UINT32_MAX : 0u;
    }
    CHECK_EQ_I64(test, evtest_kit_preset(declare_bench_kit(), "declare.progress", &extreme, sizeof extreme), EVTEST_OK);
    CHECK_EQ_I64(test, declare_bench_tick(UINT32_MAX, bench_time() + BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_I64(test, declare_bench_tick(UINT32_MAX, bench_time() + BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_I64(test, declare_bench_start(2), EVTEST_OK);
    CHECK_EQ_I64(test, declare_bench_tick(0, bench_time() + BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_I64(test, declare_bench_refused(UINT64_MAX, UINT8_MAX), EVTEST_OK);
}

static void t_a_count_at_the_top_of_its_type_counts_down_without_wrapping(ctest_t *test) {
    CHECK(test, bench_begin(BENCH_SMALL));
    memcpy(&extreme, bench_progress(), sizeof extreme);
    extreme.rows[0].left_s = UINT32_MAX;
    extreme.rows[0].fresh = 0;
    CHECK_EQ_I64(test, evtest_kit_preset(declare_bench_kit(), "declare.progress", &extreme, sizeof extreme), EVTEST_OK);
    CHECK_EQ_I64(test, declare_bench_tick(0, bench_time() + BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, bench_wait(DECLARE_TOOL, 0)->left_s, UINT32_MAX - 1u);
    CHECK_EQ_I64(test, declare_bench_tick(UINT32_MAX, bench_time() + BENCH_SECOND), EVTEST_OK);
    CHECK(test, bench_row_matches(0, DECLARE_TOOL, 0));
    CHECK_EQ_U64(test, bench_wait(DECLARE_TOOL, 0)->left_s, 60);
}

CTEST_SUITE("declare_stored",
            {"a_stored_verdict_with_extreme_values_marks_only_its_row", t_a_stored_verdict_with_extreme_values_marks_only_its_row},
            {"a_stored_row_with_extreme_fields_marks_nothing", t_a_stored_row_with_extreme_fields_marks_nothing},
            {"a_stored_row_at_the_last_index_of_a_table_is_marked_sent", t_a_stored_row_at_the_last_index_of_a_table_is_marked_sent},
            {"a_state_at_its_extremes_is_stepped_without_a_fault", t_a_state_at_its_extremes_is_stepped_without_a_fault},
            {"a_count_at_the_top_of_its_type_counts_down_without_wrapping",
             t_a_count_at_the_top_of_its_type_counts_down_without_wrapping})
