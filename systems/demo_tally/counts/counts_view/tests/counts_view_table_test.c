#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/demo_tally/counts/counts_view/tests/counts_view_bench.h"

typedef struct table_row {
    uint8_t outcome;
    uint32_t counter;
    int64_t total;
    int32_t amount;
    const char *tail;
    const char *text;
    bool is_error;
} table_row;

static const table_row table_rows[] = {
    {COUNTS_OUTCOME_ADDED, 3, 12, 5, "", "Counter 3 is now 12 (changed by 5).\n", false},
    {COUNTS_OUTCOME_ADDED, 3, -8, -20, "", "Counter 3 is now -8 (changed by -20).\n", false},
    {COUNTS_OUTCOME_SHOWN, 3, -8, 0, "", "Counter 3 is -8.\n", false},
    {COUNTS_OUTCOME_SHOWN, 64, 0, 0, "", "Counter 64 is 0.\n", false},
    {COUNTS_OUTCOME_FULL, 5, 4500, 1000, "", "Refused: counter 5 is 4500; adding 1000 would leave -5000 to 5000.\n", true},
    {COUNTS_OUTCOME_BAD_ARGUMENTS, 0, 0, 0, "counter is required", "counter is required", true},
    {COUNTS_OUTCOME_BAD_ARGUMENTS, 0, 0, 0, "amount is required", "amount is required", true},
    {COUNTS_OUTCOME_BAD_ARGUMENTS, 0, 0, 0, "counter must be an integer from 1 to 64",
     "counter must be an integer from 1 to 64", true},
    {COUNTS_OUTCOME_BAD_ARGUMENTS, 0, 0, 0, "amount must be an integer from -1000 to 1000",
     "amount must be an integer from -1000 to 1000", true},
    {COUNTS_OUTCOME_BAD_ARGUMENTS, 0, 0, 0, "unknown argument; the arguments are counter and amount",
     "unknown argument; the arguments are counter and amount", true},
    {COUNTS_OUTCOME_BAD_ARGUMENTS, 0, 0, 0, "unknown argument; the argument is counter",
     "unknown argument; the argument is counter", true},
    {COUNTS_OUTCOME_BROKEN, 0, 0, 0, "", "Refused: the counter could not be read or changed.\n", true},
};

static bool row_renders(const table_row *row) {
    counts_answered answered = counts_view_bench_answered(row->outcome, row->counter, row->total, row->amount);
    view_bench_reply reply = {.conn = answered.call.ticket.conn, .is_error = row->is_error, .text = row->text};
    if (counts_view_bench_deliver(&answered, row->tail, false) != EVTEST_OK) return false;
    return counts_view_bench_only_reply(&reply);
}

static void t_every_row_of_5_6s_table_renders_its_text(ctest_t *test) {
    CHECK(test, counts_view_bench_open());
    for (uint32_t index = 0; index < sizeof table_rows / sizeof table_rows[0]; index++) CHECK(test, row_renders(&table_rows[index]));
}

static void t_the_extremes_of_a_number_render_with_a_minus_sign_only(ctest_t *test) {
    table_row full = {COUNTS_OUTCOME_FULL, 64, -5000, -1000, "", "Refused: counter 64 is -5000; adding -1000 would leave -5000 to 5000.\n", true};
    table_row added = {COUNTS_OUTCOME_ADDED, 1, 5000, 1000, "", "Counter 1 is now 5000 (changed by 1000).\n", false};
    CHECK(test, counts_view_bench_open());
    CHECK(test, row_renders(&full));
    CHECK(test, row_renders(&added));
}

static void t_values_beyond_the_ranges_of_a_stored_record_render_as_they_are(ctest_t *test) {
    counts_answered answered = counts_view_bench_answered(COUNTS_OUTCOME_ADDED, UINT32_MAX, INT64_MIN, INT32_MIN);
    view_bench_reply reply = {.conn = answered.call.ticket.conn, .is_error = false,
                              .text = "Counter 4294967295 is now -9223372036854775808 (changed by -2147483648).\n"};
    CHECK(test, counts_view_bench_open());
    CHECK_EQ_I64(test, counts_view_bench_deliver(&answered, "", true), EVTEST_OK);
    CHECK(test, counts_view_bench_only_reply(&reply));
}

CTEST_SUITE("counts_view_table",
            {"every_row_of_5_6s_table_renders_its_text", t_every_row_of_5_6s_table_renders_its_text},
            {"the_extremes_of_a_number_render_with_a_minus_sign_only", t_the_extremes_of_a_number_render_with_a_minus_sign_only},
            {"values_beyond_the_ranges_of_a_stored_record_render_as_they_are", t_values_beyond_the_ranges_of_a_stored_record_render_as_they_are})
