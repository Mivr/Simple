#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/rows/rows.h"
#include "lib/view/rows/tests/kit.h"

enum { ALIGN_BYTES = 70100, ALIGN_KEY = 3, ALIGN_PAD_MAX = 65535, ALIGN_BUDGET = 60 };

typedef struct align_case {
    uint8_t kind;
    uint64_t raw;
    uint32_t end;
} align_case;

typedef struct align_lines {
    uint32_t lines;
    uint32_t budget;
} align_lines;

enum { ALIGN_UNSIGNED = 0, ALIGN_SIGNED, ALIGN_CENTS };

static unsigned char align_storage[ALIGN_BYTES];

static rows align_counting(void) {
    return (rows){.bytes = NULL, .capacity = UINT32_MAX, .counting = true};
}

static void align_right(rows *builder, const align_case *entry) {
    if (entry->kind == ALIGN_UNSIGNED) rows_unsigned_right(builder, ALIGN_KEY, entry->raw, entry->end);
    if (entry->kind == ALIGN_SIGNED) rows_signed_right(builder, ALIGN_KEY, (int64_t)entry->raw, entry->end);
    if (entry->kind == ALIGN_CENTS) rows_cents_right(builder, ALIGN_KEY, (int64_t)entry->raw, entry->end);
}

static void align_fill_case(rows *builder, const void *subject) {
    rows_literal(builder, "|");
    align_right(builder, subject);
    rows_literal(builder, "|");
}

static const char *align_text_of(uint8_t kind, uint64_t raw, uint32_t end) {
    align_case entry = {kind, raw, end};
    return kit_text_of(align_fill_case, &entry);
}

static void t_pad_and_right_align_at_and_past_the_column(ctest_t *test) {
    CHECK_EQ_STR(test, align_text_of(ALIGN_UNSIGNED, 42, 5), "|  42|");
    CHECK_EQ_STR(test, align_text_of(ALIGN_UNSIGNED, 42, 3), "|42|");
    CHECK_EQ_STR(test, align_text_of(ALIGN_UNSIGNED, 42, 2), "|42|");
    CHECK_EQ_STR(test, align_text_of(ALIGN_UNSIGNED, 42, 0), "|42|");
    CHECK_EQ_STR(test, align_text_of(ALIGN_SIGNED, (uint64_t)-7, 4), "| -7|");
    CHECK_EQ_STR(test, align_text_of(ALIGN_CENTS, (uint64_t)-12345, 10), "|  -123.45|");
    CHECK_EQ_STR(test, align_text_of(ALIGN_CENTS, (uint64_t)-12345, 8), "|-123.45|");
    CHECK_EQ_STR(test, align_text_of(ALIGN_CENTS, (uint64_t)-12345, 7), "|-123.45|");
}

static void t_the_largest_and_smallest_numbers_align_and_never_pad_when_wider(ctest_t *test) {
    CHECK_EQ_STR(test, align_text_of(ALIGN_UNSIGNED, 0, 3), "| 0|");
    CHECK_EQ_STR(test, align_text_of(ALIGN_UNSIGNED, UINT64_MAX, 22), "| 18446744073709551615|");
    CHECK_EQ_STR(test, align_text_of(ALIGN_UNSIGNED, UINT64_MAX, 1), "|18446744073709551615|");
    CHECK_EQ_STR(test, align_text_of(ALIGN_SIGNED, (uint64_t)INT64_MIN, 21), "|-9223372036854775808|");
    CHECK_EQ_STR(test, align_text_of(ALIGN_SIGNED, (uint64_t)INT64_MIN, 22), "| -9223372036854775808|");
    CHECK_EQ_STR(test, align_text_of(ALIGN_SIGNED, (uint64_t)INT64_MAX, 21), "| 9223372036854775807|");
    CHECK_EQ_STR(test, align_text_of(ALIGN_SIGNED, 0, 3), "| 0|");
    CHECK_EQ_STR(test, align_text_of(ALIGN_CENTS, (uint64_t)INT64_MIN, 23), "| -92233720368547758.08|");
    CHECK_EQ_STR(test, align_text_of(ALIGN_CENTS, (uint64_t)INT64_MIN, 2), "|-92233720368547758.08|");
    CHECK_EQ_STR(test, align_text_of(ALIGN_CENTS, (uint64_t)INT64_MAX, 23), "|  92233720368547758.07|");
    CHECK_EQ_STR(test, align_text_of(ALIGN_CENTS, 0, 6), "| 0.00|");
}

static void t_pad_to_writes_one_literal_of_spaces_and_none_past_the_column(ctest_t *test) {
    static const unsigned char expected[] = {ROWS_TAG_ROW, 0, 0, ROWS_TAG_LITERAL, 2, 0, 'a', 'b', ROWS_TAG_LITERAL, 3, 0, ' ', ' ', ' '};
    rows builder = {.bytes = align_storage, .capacity = ALIGN_BYTES};
    rows_literal(&builder, "ab");
    rows_pad_to(&builder, 5);
    rows_pad_to(&builder, 5);
    rows_pad_to(&builder, 2);
    CHECK_EQ_MEM(test, align_storage, builder.used, expected, sizeof expected);
    CHECK_EQ_U64(test, rows_column(&builder), 5);
    CHECK_EQ_U64(test, rows_shown(&builder), 5);
}

static void t_pad_to_before_any_row_opens_a_row_and_at_zero_writes_nothing(ctest_t *test) {
    rows builder = align_counting();
    rows_pad_to(&builder, 0);
    CHECK_EQ_U64(test, builder.used, 0);
    CHECK_EQ_U64(test, builder.rows, 0);
    rows_pad_to(&builder, 1);
    CHECK_EQ_U64(test, builder.used, 3 + 3 + 1);
    CHECK_EQ_U64(test, builder.rows, 1);
}

static void t_a_pad_of_the_longest_literal_fits_and_one_more_overflows(ctest_t *test) {
    rows builder = align_counting();
    rows_pad_to(&builder, ALIGN_PAD_MAX);
    CHECK(test, !builder.overflow);
    CHECK_EQ_U64(test, builder.used, 3 + 3 + ALIGN_PAD_MAX);
    builder = align_counting();
    rows_literal(&builder, "x");
    rows_pad_to(&builder, ALIGN_PAD_MAX + 2);
    CHECK(test, builder.overflow);
    CHECK_EQ_U64(test, builder.used, 3 + 4);
    CHECK_EQ_U64(test, rows_column(&builder), 1);
}

static void t_a_pad_to_a_far_column_writes_spaces_in_the_tail(ctest_t *test) {
    rows builder = {.bytes = align_storage, .capacity = ALIGN_BYTES};
    rows_pad_to(&builder, ALIGN_PAD_MAX);
    CHECK_EQ_U64(test, align_storage[6], ' ');
    CHECK_EQ_U64(test, align_storage[5 + ALIGN_PAD_MAX], ' ');
    CHECK_EQ_U64(test, rows_column(&builder), ALIGN_PAD_MAX);
}

static void t_shown_and_column_follow_every_cell_kind(ctest_t *test) {
    rows builder = align_counting();
    rows_literal(&builder, "head\nab");
    CHECK_EQ_U64(test, rows_shown(&builder), 7);
    CHECK_EQ_U64(test, rows_column(&builder), 2);
    rows_text(&builder, 1, (core_str_t){"x\nyz\n", 5});
    CHECK_EQ_U64(test, rows_column(&builder), 0);
    rows_text_spaced(&builder, 1, (core_str_t){"p\nq", 3});
    CHECK_EQ_U64(test, rows_column(&builder), 3);
    rows_unsigned(&builder, 1, 1000);
    rows_signed(&builder, 1, -12);
    rows_cents(&builder, 1, -5);
    CHECK_EQ_U64(test, rows_column(&builder), 3 + 4 + 3 + 5);
    CHECK_EQ_U64(test, rows_shown(&builder), 7 + 5 + 3 + 4 + 3 + 5);
    rows_begin(&builder, 2);
    CHECK_EQ_U64(test, rows_column(&builder), 15);
}

static void t_a_null_builder_or_mark_is_ignored(ctest_t *test) {
    rows builder = align_counting();
    rows_literal(&builder, "abc");
    rows_pad_to(NULL, 4);
    rows_unsigned_right(NULL, 1, 1, 4);
    rows_signed_right(NULL, 1, -1, 4);
    rows_cents_right(NULL, 1, -1, 9);
    rows_text_spaced(NULL, 1, (core_str_t){"a", 1});
    rows_restore(NULL, &builder);
    rows_restore(&builder, NULL);
    CHECK_EQ_U64(test, rows_shown(NULL), 0);
    CHECK_EQ_U64(test, rows_column(NULL), 0);
    CHECK_EQ_U64(test, rows_shown(&builder), 3);
}

static void align_fill_lines(rows *builder, const void *subject) {
    const align_lines *lines = subject;
    uint32_t line = 0;
    for (; line < lines->lines; line++) {
        rows mark = *builder;
        rows_begin(builder, 1);
        rows_literal(builder, "line ");
        rows_unsigned_right(builder, 2, line, 12);
        rows_literal(builder, "\n");
        if (rows_shown(builder) <= lines->budget) continue;
        rows_restore(builder, &mark);
        break;
    }
    rows_literal(builder, line < lines->lines ? "more\n" : "end\n");
}

static void t_restore_undoes_a_line_in_both_passes(ctest_t *test) {
    align_lines lines = {.lines = 9, .budget = ALIGN_BUDGET};
    const kit_answer *answer = kit_reply(align_fill_lines, &lines, 0);
    CHECK(test, answer->agreed && answer->guards_kept);
    CHECK_EQ_STR(test, answer->text, "line       0\nline       1\nline       2\nline       3\nmore\n");
    CHECK_EQ_U64(test, answer->fixed.rows, 4);
    CHECK_EQ_U64(test, answer->prepared, 4 * (3 + 8 + 9 + 10 + 4) + 8);
    lines.budget = 1000;
    CHECK_EQ_STR(test, kit_text_of(align_fill_lines, &lines),
                 "line       0\nline       1\nline       2\nline       3\nline       4\nline       5\n"
                 "line       6\nline       7\nline       8\nend\n");
}

static void t_restore_brings_back_used_shown_column_rows_and_overflow_only(ctest_t *test) {
    rows builder = {.bytes = align_storage, .capacity = 20};
    rows mark;
    rows_literal(&builder, "ab");
    mark = builder;
    rows_begin(&builder, 1);
    rows_literal(&builder, "a very long literal\n");
    CHECK(test, builder.overflow);
    builder.counting = true;
    rows_restore(&builder, &mark);
    CHECK(test, !builder.overflow);
    CHECK_EQ_U64(test, builder.used, 8);
    CHECK_EQ_U64(test, builder.rows, 1);
    CHECK_EQ_U64(test, rows_shown(&builder), 2);
    CHECK_EQ_U64(test, rows_column(&builder), 2);
    CHECK(test, builder.bytes == align_storage && builder.capacity == 20 && builder.counting && !builder.flat);
}

static void t_a_cell_that_does_not_fit_still_counts_its_width(ctest_t *test) {
    rows builder = {.bytes = align_storage, .capacity = 10};
    rows_literal(&builder, "abc");
    rows_literal(&builder, "def\ngh");
    rows_unsigned(&builder, 1, 123);
    CHECK(test, builder.overflow);
    CHECK_EQ_U64(test, builder.used, 9);
    CHECK_EQ_U64(test, rows_shown(&builder), 12);
    CHECK_EQ_U64(test, rows_column(&builder), 5);
}

static void t_a_cell_that_is_refused_counts_nothing(ctest_t *test) {
    rows builder = align_counting();
    rows_text(&builder, 1, (core_str_t){NULL, 4});
    rows_text_spaced(&builder, 1, (core_str_t){NULL, 4});
    CHECK(test, builder.overflow);
    CHECK_EQ_U64(test, rows_shown(&builder), 0);
    CHECK_EQ_U64(test, rows_column(&builder), 0);
}

CTEST_SUITE("rows_align", {"pad_and_right_align_at_and_past_the_column", t_pad_and_right_align_at_and_past_the_column},
            {"the_largest_and_smallest_numbers_align_and_never_pad_when_wider",
             t_the_largest_and_smallest_numbers_align_and_never_pad_when_wider},
            {"pad_to_writes_one_literal_of_spaces_and_none_past_the_column",
             t_pad_to_writes_one_literal_of_spaces_and_none_past_the_column},
            {"pad_to_before_any_row_opens_a_row_and_at_zero_writes_nothing",
             t_pad_to_before_any_row_opens_a_row_and_at_zero_writes_nothing},
            {"a_pad_of_the_longest_literal_fits_and_one_more_overflows",
             t_a_pad_of_the_longest_literal_fits_and_one_more_overflows},
            {"a_pad_to_a_far_column_writes_spaces_in_the_tail", t_a_pad_to_a_far_column_writes_spaces_in_the_tail},
            {"shown_and_column_follow_every_cell_kind", t_shown_and_column_follow_every_cell_kind},
            {"a_null_builder_or_mark_is_ignored", t_a_null_builder_or_mark_is_ignored},
            {"restore_undoes_a_line_in_both_passes", t_restore_undoes_a_line_in_both_passes},
            {"restore_brings_back_used_shown_column_rows_and_overflow_only",
             t_restore_brings_back_used_shown_column_rows_and_overflow_only},
            {"a_cell_that_does_not_fit_still_counts_its_width", t_a_cell_that_does_not_fit_still_counts_its_width},
            {"a_cell_that_is_refused_counts_nothing", t_a_cell_that_is_refused_counts_nothing})
