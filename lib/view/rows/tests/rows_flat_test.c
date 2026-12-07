#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/rows/rows.h"
#include "lib/view/rows/tests/kit.h"

enum {
    FLAT_HEAD = 6,
    FLAT_SHOWN_MAX = ROWS_TEXT_MAX - 1,
    FLAT_CELLS_AT_THE_MAXIMUM = (ROWS_TAIL_MAX - 3 - 5) / 10,
    FLAT_DIGITS = 7000,
    FLAT_BUDGET = 9000,
    FLAT_STORAGE = 64,
    FLAT_EMPTY_ROWS = 21830
};

typedef struct flat_digits {
    uint32_t cells;
    const char *closing;
} flat_digits;

typedef struct flat_lines {
    uint32_t lines;
    uint32_t budget;
} flat_lines;

static char flat_expected[ROWS_TEXT_MAX];
static unsigned char flat_storage[FLAT_STORAGE];
static unsigned char flat_again[ROWS_TAIL_MAX];

static void flat_fill_digits(rows *builder, const void *subject) {
    const flat_digits *digits = subject;
    for (uint32_t cell = 0; cell < digits->cells; cell++) rows_unsigned(builder, 1, cell % 10u);
    if (digits->closing != NULL) rows_literal(builder, digits->closing);
}

static const char *flat_expected_digits(uint32_t cells, const char *closing) {
    size_t closing_length = closing == NULL ? 0 : strlen(closing);
    for (uint32_t cell = 0; cell < cells; cell++) flat_expected[cell] = (char)('0' + cell % 10u);
    if (closing_length > 0) memcpy(flat_expected + cells, closing, closing_length);
    flat_expected[cells + closing_length] = '\0';
    return flat_expected;
}

static void flat_check_head(ctest_t *test, uint32_t shown) {
    const unsigned char head[FLAT_HEAD] = {ROWS_TAG_ROW, 0, 0, ROWS_TAG_LITERAL, (unsigned char)(shown & 0xFFu),
                                           (unsigned char)(shown >> 8u)};
    CHECK_EQ_MEM(test, kit_tail(), FLAT_HEAD, head, FLAT_HEAD);
}

static void t_a_full_text_of_small_cells_is_written_flat(ctest_t *test) {
    flat_digits digits = {.cells = FLAT_SHOWN_MAX};
    const kit_answer *answer = kit_reply(flat_fill_digits, &digits, 0);
    CHECK_EQ_U64(test, answer->fixed.overflow, 0);
    CHECK_EQ_U64(test, answer->prepared, FLAT_SHOWN_MAX + FLAT_HEAD);
    CHECK_EQ_U64(test, answer->fixed.bytes, 32773);
    CHECK_EQ_U64(test, answer->fixed.rows, 1);
    CHECK(test, answer->agreed && answer->guards_kept && answer->rendered == ROWS_RENDERED);
    flat_check_head(test, FLAT_SHOWN_MAX);
    CHECK_EQ_STR(test, answer->text, flat_expected_digits(FLAT_SHOWN_MAX, NULL));
    digits.cells = FLAT_SHOWN_MAX + 1;
    answer = kit_reply(flat_fill_digits, &digits, 0);
    CHECK_EQ_U64(test, answer->fixed.overflow, 1);
    CHECK_EQ_U64(test, answer->prepared, 0);
    CHECK(test, answer->guards_kept);
    digits = (flat_digits){.cells = FLAT_CELLS_AT_THE_MAXIMUM, .closing = "ab"};
    answer = kit_reply(flat_fill_digits, &digits, 0);
    CHECK_EQ_U64(test, answer->prepared, ROWS_TAIL_MAX);
    CHECK_EQ_U64(test, kit_tail()[3], ROWS_TAG_UNSIGNED);
    CHECK(test, answer->agreed && answer->guards_kept);
    CHECK_EQ_STR(test, answer->text, flat_expected_digits(FLAT_CELLS_AT_THE_MAXIMUM, "ab"));
}

static void t_one_byte_past_the_tail_maximum_is_written_flat(ctest_t *test) {
    flat_digits digits = {.cells = FLAT_CELLS_AT_THE_MAXIMUM, .closing = "abc"};
    const kit_answer *answer = kit_reply(flat_fill_digits, &digits, 0);
    CHECK_EQ_U64(test, answer->prepared, FLAT_HEAD + FLAT_CELLS_AT_THE_MAXIMUM + 3);
    CHECK_EQ_U64(test, answer->fixed.rows, 1);
    CHECK(test, answer->agreed && answer->guards_kept);
    flat_check_head(test, FLAT_CELLS_AT_THE_MAXIMUM + 3);
    CHECK_EQ_STR(test, answer->text, flat_expected_digits(FLAT_CELLS_AT_THE_MAXIMUM, "abc"));
}

static void flat_sample(rows *builder) {
    rows_begin(builder, 4);
    rows_literal(builder, "label");
    rows_pad_to(builder, 9);
    rows_text(builder, 1, (core_str_t){"t\x01", 2});
    rows_text_spaced(builder, 2, (core_str_t){"a\tb\nc\x1f\x7f", 7});
    rows_unsigned_right(builder, 3, UINT64_MAX, 40);
    rows_signed_right(builder, 4, INT64_MIN, 62);
    rows_cents_right(builder, 5, INT64_MIN, 85);
    rows_signed(builder, 6, 0);
    rows_cents(builder, 7, -5);
    rows_literal(builder, "\n");
}

static void flat_fill_sample(rows *builder, const void *subject) {
    flat_sample(builder);
    flat_fill_digits(builder, subject);
}

static void t_every_cell_kind_writes_its_rendered_bytes_into_the_flat_literal(ctest_t *test) {
    static const char sample[] = "label    t\x01" "a b c \x7f  18446744073709551615  -9223372036854775808"
                                 "  -92233720368547758.080-0.05\n";
    flat_digits digits = {.cells = FLAT_DIGITS};
    const kit_answer *answer = kit_reply(flat_fill_sample, &digits, 0);
    size_t sample_length = sizeof sample - 1;
    CHECK(test, answer->agreed && answer->guards_kept && answer->rendered == ROWS_RENDERED);
    CHECK_EQ_U64(test, answer->prepared, FLAT_HEAD + sample_length + FLAT_DIGITS);
    CHECK_EQ_MEM(test, answer->text, sample_length, sample, sample_length);
    CHECK_EQ_STR(test, answer->text + sample_length, flat_expected_digits(FLAT_DIGITS, NULL));
    digits.cells = 0;
    CHECK_EQ_STR(test, kit_text_of(flat_fill_sample, &digits), sample);
}

static void flat_fill_lines(rows *builder, const void *subject) {
    const flat_lines *lines = subject;
    uint32_t line = 0;
    for (; line < lines->lines; line++) {
        rows mark = *builder;
        for (uint32_t cell = 0; cell < 9; cell++) rows_unsigned(builder, 1, cell);
        rows_literal(builder, "\n");
        if (rows_shown(builder) <= lines->budget) continue;
        rows_restore(builder, &mark);
        break;
    }
    rows_literal(builder, "more\n");
}

static void t_a_flat_reply_restores_a_line_in_both_passes(ctest_t *test) {
    flat_lines lines = {.lines = 2000, .budget = FLAT_BUDGET};
    const kit_answer *answer = kit_reply(flat_fill_lines, &lines, 0);
    rows_reply reply = {.fill = flat_fill_lines, .subject = &lines};
    CHECK_EQ_U64(test, answer->fixed.overflow, 0);
    CHECK_EQ_U64(test, answer->prepared, FLAT_HEAD + 900 * 10 + 5);
    CHECK(test, answer->guards_kept && answer->rendered == ROWS_RENDERED);
    CHECK_EQ_U64(test, kit_rendered_length(), 900 * 10 + 5);
    CHECK_EQ_MEM(test, answer->text, 10, "012345678\n", 10);
    CHECK_EQ_STR(test, answer->text + 899 * 10, "012345678\nmore\n");
    rows_fill(&reply, flat_again, answer->prepared);
    CHECK_EQ_MEM(test, flat_again, answer->prepared, kit_tail(), answer->prepared);
}

static void t_a_mark_from_before_the_flat_switch_keeps_the_flat_head(ctest_t *test) {
    rows builder = {.bytes = flat_storage, .capacity = FLAT_STORAGE};
    rows cells_mark;
    rows_literal(&builder, "0123456789");
    cells_mark = builder;
    builder = (rows){.bytes = flat_storage, .capacity = FLAT_STORAGE, .used = FLAT_HEAD, .rows = 1, .flat = true};
    rows_literal(&builder, "abc");
    rows_restore(&builder, &cells_mark);
    CHECK_EQ_U64(test, builder.used, FLAT_HEAD + 10);
    CHECK_EQ_U64(test, builder.rows, 1);
    CHECK(test, builder.flat);
    cells_mark = (rows){.bytes = flat_storage, .capacity = FLAT_STORAGE};
    rows_restore(&builder, &cells_mark);
    rows_literal(&builder, "z");
    rows_begin(&builder, 9);
    CHECK_EQ_U64(test, builder.used, FLAT_HEAD + 1);
    CHECK_EQ_U64(test, flat_storage[FLAT_HEAD], 'z');
    CHECK_EQ_U64(test, rows_shown(&builder), 1);
}

static void t_a_mark_past_any_tail_in_a_flat_builder_overflows(ctest_t *test) {
    rows builder = {.bytes = flat_storage, .capacity = FLAT_STORAGE, .used = FLAT_HEAD, .rows = 1, .flat = true};
    rows mark = {.shown = UINT32_MAX - 5};
    rows_restore(&builder, &mark);
    CHECK(test, builder.overflow);
    CHECK_EQ_U64(test, builder.used, FLAT_HEAD);
}

static void flat_fill_empty_rows(rows *builder, const void *subject) {
    (void)subject;
    for (uint32_t row = 0; row < FLAT_EMPTY_ROWS; row++) rows_begin(builder, 1);
}

static void t_empty_rows_past_the_tail_maximum_are_an_empty_flat_text(ctest_t *test) {
    const kit_answer *answer = kit_reply(flat_fill_empty_rows, NULL, 0);
    CHECK_EQ_U64(test, answer->prepared, FLAT_HEAD);
    CHECK_EQ_U64(test, answer->fixed.rows, 1);
    CHECK(test, answer->agreed && answer->guards_kept && answer->rendered == ROWS_RENDERED);
    CHECK_EQ_STR(test, answer->text, "");
}

static void t_a_flat_fill_given_other_bytes_zeroes_the_tail(ctest_t *test) {
    flat_digits digits = {.cells = FLAT_DIGITS};
    rows_reply reply = {.fill = flat_fill_digits, .subject = &digits};
    memset(flat_again, KIT_GUARD, sizeof flat_again);
    rows_fill(&reply, flat_again, FLAT_HEAD + FLAT_DIGITS + 1);
    CHECK_EQ_U64(test, flat_again[0], 0);
    CHECK_EQ_U64(test, flat_again[FLAT_HEAD + FLAT_DIGITS], 0);
    CHECK_EQ_U64(test, flat_again[FLAT_HEAD + FLAT_DIGITS + 1], KIT_GUARD);
    memset(flat_again, KIT_GUARD, sizeof flat_again);
    rows_fill(&reply, flat_again, FLAT_HEAD - 1);
    CHECK_EQ_U64(test, flat_again[0], 0);
    CHECK_EQ_U64(test, flat_again[FLAT_HEAD - 1], KIT_GUARD);
}

CTEST_SUITE("rows_flat", {"a_full_text_of_small_cells_is_written_flat", t_a_full_text_of_small_cells_is_written_flat},
            {"one_byte_past_the_tail_maximum_is_written_flat", t_one_byte_past_the_tail_maximum_is_written_flat},
            {"every_cell_kind_writes_its_rendered_bytes_into_the_flat_literal",
             t_every_cell_kind_writes_its_rendered_bytes_into_the_flat_literal},
            {"a_flat_reply_restores_a_line_in_both_passes", t_a_flat_reply_restores_a_line_in_both_passes},
            {"a_mark_from_before_the_flat_switch_keeps_the_flat_head",
             t_a_mark_from_before_the_flat_switch_keeps_the_flat_head},
            {"a_mark_past_any_tail_in_a_flat_builder_overflows", t_a_mark_past_any_tail_in_a_flat_builder_overflows},
            {"empty_rows_past_the_tail_maximum_are_an_empty_flat_text",
             t_empty_rows_past_the_tail_maximum_are_an_empty_flat_text},
            {"a_flat_fill_given_other_bytes_zeroes_the_tail", t_a_flat_fill_given_other_bytes_zeroes_the_tail})
