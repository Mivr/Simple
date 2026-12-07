#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/rows/rows.h"
#include "lib/view/rows/tests/kit.h"

enum { BUILD_BYTES = 70100, LENGTH_MAX = 65535 };

static unsigned char build_storage[BUILD_BYTES];

static rows build_filling(uint32_t capacity) {
    memset(build_storage, KIT_GUARD, sizeof build_storage);
    return (rows){.bytes = build_storage, .capacity = capacity};
}

static rows build_counting(void) {
    return (rows){.bytes = NULL, .capacity = ROWS_TAIL_MAX, .counting = true};
}

static void t_counting_counts_and_writes_nothing(ctest_t *test) {
    rows builder = build_filling(BUILD_BYTES);
    builder.counting = true;
    rows_begin(&builder, 3);
    rows_literal(&builder, "abc");
    rows_cents(&builder, 1, 250);
    CHECK_EQ_U64(test, builder.used, 3 + 6 + 10);
    CHECK_EQ_U64(test, builder.rows, 1);
    CHECK(test, !builder.overflow);
    CHECK_EQ_U64(test, build_storage[0], KIT_GUARD);
}

static void t_a_cell_that_fits_exactly_is_written(ctest_t *test) {
    rows builder = build_filling(3 + 10);
    rows_begin(&builder, 0);
    rows_unsigned(&builder, 0, 1);
    CHECK(test, !builder.overflow);
    CHECK_EQ_U64(test, builder.used, 13);
}

static void t_a_cell_that_does_not_fit_is_not_written_and_overflow_is_sticky(ctest_t *test) {
    rows builder = build_filling(3 + 10 + 2);
    rows_begin(&builder, 0);
    rows_unsigned(&builder, 0, 1);
    rows_literal(&builder, "x");
    CHECK(test, builder.overflow);
    CHECK_EQ_U64(test, builder.used, 13);
    CHECK_EQ_U64(test, build_storage[13], KIT_GUARD);
    rows_literal(&builder, NULL);
    rows_begin(&builder, 1);
    CHECK_EQ_U64(test, builder.used, 13);
    CHECK_EQ_U64(test, builder.rows, 1);
}

static void t_a_literal_of_the_longest_length_is_one_cell(ctest_t *test) {
    rows builder = build_filling(BUILD_BYTES);
    rows_begin(&builder, 0);
    rows_literal(&builder, rows_kit_repeat('q', LENGTH_MAX));
    CHECK(test, !builder.overflow);
    CHECK_EQ_U64(test, builder.used, 3 + 3 + LENGTH_MAX);
    CHECK_EQ_U64(test, build_storage[4], 0xFF);
    CHECK_EQ_U64(test, build_storage[5], 0xFF);
}

static void t_a_literal_longer_than_a_cell_overflows(ctest_t *test) {
    rows builder = build_filling(BUILD_BYTES);
    rows_begin(&builder, 0);
    rows_literal(&builder, rows_kit_repeat('q', LENGTH_MAX + 1));
    CHECK(test, builder.overflow);
    CHECK_EQ_U64(test, builder.used, 3);
}

static void t_a_text_longer_than_a_cell_overflows(ctest_t *test) {
    rows builder = build_filling(BUILD_BYTES);
    rows_begin(&builder, 0);
    rows_text(&builder, 1, (core_str_t){rows_kit_repeat('t', LENGTH_MAX + 1), LENGTH_MAX + 1});
    CHECK(test, builder.overflow);
    CHECK_EQ_U64(test, builder.used, 3);
}

static void t_a_text_with_no_bytes_but_a_length_overflows(ctest_t *test) {
    rows builder = build_counting();
    rows_text(&builder, 1, (core_str_t){NULL, 4});
    CHECK(test, builder.overflow);
    CHECK_EQ_U64(test, builder.used, 3);
}

static void t_a_filling_builder_without_bytes_overflows(ctest_t *test) {
    rows builder = {.bytes = NULL, .capacity = 100};
    rows_begin(&builder, 0);
    CHECK(test, builder.overflow);
    CHECK_EQ_U64(test, builder.used, 0);
    CHECK_EQ_U64(test, builder.rows, 0);
}

static void t_rows_are_counted_and_a_row_past_the_counter_overflows(ctest_t *test) {
    rows builder = {.bytes = NULL, .capacity = UINT32_MAX, .counting = true};
    for (uint32_t row = 0; row < UINT16_MAX; row++) rows_begin(&builder, (uint16_t)row);
    CHECK(test, !builder.overflow);
    CHECK_EQ_U64(test, builder.rows, UINT16_MAX);
    rows_begin(&builder, 0);
    CHECK(test, builder.overflow);
    CHECK_EQ_U64(test, builder.rows, UINT16_MAX);
    CHECK_EQ_U64(test, builder.used, 3u * UINT16_MAX);
}

static void t_a_null_builder_is_ignored(ctest_t *test) {
    rows_begin(NULL, 1);
    rows_literal(NULL, "x");
    rows_text(NULL, 1, (core_str_t){"x", 1});
    rows_unsigned(NULL, 1, 1);
    rows_signed(NULL, 1, -1);
    rows_cents(NULL, 1, -1);
    CHECK(test, true);
}

static void t_the_counting_capacity_is_the_tail_maximum(ctest_t *test) {
    rows builder = build_counting();
    rows_begin(&builder, 0);
    rows_literal(&builder, rows_kit_repeat('m', ROWS_TAIL_MAX - 6));
    CHECK(test, !builder.overflow);
    CHECK_EQ_U64(test, builder.used, ROWS_TAIL_MAX);
    rows_literal(&builder, NULL);
    CHECK(test, builder.overflow);
    CHECK_EQ_U64(test, builder.used, ROWS_TAIL_MAX);
}

CTEST_SUITE("rows_build", {"counting_counts_and_writes_nothing", t_counting_counts_and_writes_nothing},
            {"a_cell_that_fits_exactly_is_written", t_a_cell_that_fits_exactly_is_written},
            {"a_cell_that_does_not_fit_is_not_written_and_overflow_is_sticky",
             t_a_cell_that_does_not_fit_is_not_written_and_overflow_is_sticky},
            {"a_literal_of_the_longest_length_is_one_cell", t_a_literal_of_the_longest_length_is_one_cell},
            {"a_literal_longer_than_a_cell_overflows", t_a_literal_longer_than_a_cell_overflows},
            {"a_text_longer_than_a_cell_overflows", t_a_text_longer_than_a_cell_overflows},
            {"a_text_with_no_bytes_but_a_length_overflows", t_a_text_with_no_bytes_but_a_length_overflows},
            {"a_filling_builder_without_bytes_overflows", t_a_filling_builder_without_bytes_overflows},
            {"rows_are_counted_and_a_row_past_the_counter_overflows",
             t_rows_are_counted_and_a_row_past_the_counter_overflows},
            {"a_null_builder_is_ignored", t_a_null_builder_is_ignored},
            {"the_counting_capacity_is_the_tail_maximum", t_the_counting_capacity_is_the_tail_maximum})
